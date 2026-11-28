#include "render_pipeline.h"

#include <android/log.h>
#include <algorithm>
#include <cmath>
#include <cstddef>

#include <EGL/egl.h>
#include <GLES2/gl2.h>

#define SAVE_GL_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SAVE-GL", __VA_ARGS__)
#define SAVE_GL_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SAVE-GL", __VA_ARGS__)

namespace
{
    constexpr GLuint kPosition = 0;
    constexpr GLuint kTexCoord = 1;
    constexpr GLsizei kStride = sizeof(GLfloat) * 4;

    const GLfloat kQuad[] = {
        -1.f,-1.f,0.f,0.f, 1.f,-1.f,1.f,0.f,
        -1.f, 1.f,0.f,1.f, 1.f, 1.f,1.f,1.f
    };

    const char* kVertex = R"(
        attribute vec2 aPosition;
        attribute vec2 aTexCoord;
        varying vec2 vUV;
        void main() {
            vUV = aTexCoord;
            gl_Position = vec4(aPosition, 0.0, 1.0);
        }
    )";

    // SAVE's own GLSL ES 1.00 visual pipeline.
    // It is intentionally a screen-space look-development pass, not a claim
    // of geometry-aware GI, SSAO or shadow mapping.
    const char* kFragment = R"(
        precision mediump float;
        varying vec2 vUV;
        uniform sampler2D uScene;
        uniform vec2 uTexel;
        uniform float uAtmosphere;
        uniform float uBloom;
        uniform float uSunlight;
        uniform float uColorGrade;
        uniform float uQuality;

        float luma(vec3 c) { return dot(c, vec3(0.2126,0.7152,0.0722)); }
        vec3 linearize(vec3 c) { return pow(max(c,vec3(0.0)),vec3(2.2)); }
        vec3 encodeDisplay(vec3 c) { return pow(max(c,vec3(0.0)),vec3(1.0/2.2)); }

        vec3 filmic(vec3 x) {
            // ACES-inspired fitted curve for GLES2 / mobile precision.
            return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0);
        }

        void main() {
            vec3 scene = linearize(texture2D(uScene,vUV).rgb);

            // Highlight extraction and compact 5/9-tap glow, selected by quality.
            vec2 px = uTexel * (uQuality < 0.5 ? 2.0 : 3.0);
            vec3 glow = vec3(0.0);
            float samples = 0.0;
            for (int y=-1; y<=1; ++y) {
                for (int x=-1; x<=1; ++x) {
                    if (uQuality < 0.5 && abs(x)+abs(y)>1) continue;
                    vec2 offset = vec2(float(x),float(y))*px;
                    vec3 tap = linearize(texture2D(uScene,clamp(vUV+offset,0.001,0.999)).rgb);
                    glow += max(tap-vec3(0.72),vec3(0.0));
                    samples += 1.0;
                }
            }
            glow /= max(samples,1.0);

            // Atmosphere-inspired color separation: cool distant-looking
            // upper image tones and warmer lower-image response. This is
            // screen-space styling, not depth-based volumetric fog.
            float horizon = smoothstep(0.12,0.92,vUV.y);
            vec3 skyTint = vec3(0.46,0.62,0.78);
            vec3 groundTint = vec3(0.88,0.72,0.52);
            vec3 atmosphericTint = mix(groundTint,skyTint,horizon);
            float atmosphericMix = uAtmosphere * (0.035 + 0.055*horizon);
            vec3 color = mix(scene,scene*atmosphericTint*1.65,atmosphericMix);

            // Directional sunlight impression from highlight roll-off.
            float highlights = smoothstep(0.42,1.10,luma(color));
            color += color * highlights * (uSunlight*0.12);
            color += glow * uBloom * (uQuality < 0.5 ? 0.55 : 0.85);

            // Slightly cooler shadows / warm highlights, followed by filmic tonemap.
            float lum = luma(color);
            vec3 shadowTint = vec3(0.78,0.86,1.0);
            vec3 highlightTint = vec3(1.04,0.98,0.88);
            vec3 splitTone = mix(shadowTint,highlightTint,smoothstep(0.08,0.85,lum));
            color = mix(color,color*splitTone,uColorGrade*0.22);
            color = filmic(color*1.12);

            // Mild atmospheric contrast roll-off at the top edge.
            float upperFade = smoothstep(0.55,1.0,vUV.y)*uAtmosphere*0.045;
            color = mix(color,atmosphericTint,upperFade);
            gl_FragColor = vec4(encodeDisplay(color),1.0);
        }
    )";

    struct AttributeState {
        GLint enabled=0,size=4,type=GL_FLOAT,normalized=0,stride=0,buffer=0;
        GLvoid* pointer=nullptr;
    };
    struct GLState {
        GLint program=0,arrayBuffer=0,activeTexture=GL_TEXTURE0,texture0=0,viewport[4]={0,0,0,0};
        GLboolean blend=0,depth=0,cull=0,scissor=0,stencil=0,depthMask=GL_TRUE;
        GLboolean colorMask[4]={GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE};
        AttributeState attrib[2];
    };

    SAVE_RenderPipelineSettings g_settings;
    EGLContext g_context=EGL_NO_CONTEXT;
    GLuint g_program=0,g_texture=0,g_vbo=0;
    GLint g_scene=-1,g_texel=-1,g_atmosphere=-1,g_bloom=-1,g_sunlight=-1,g_grade=-1,g_quality=-1;
    GLsizei g_width=0,g_height=0;
    bool g_failed=false,g_logged=false;

    float safeValue(float v,float fallback,float lo,float hi) {
        if (!std::isfinite(v)) return fallback;
        return std::max(lo,std::min(v,hi));
    }

    GLuint compile(GLenum type,const char* src) {
        GLuint shader=glCreateShader(type);
        if (!shader) return 0;
        glShaderSource(shader,1,&src,nullptr);
        glCompileShader(shader);
        GLint ok=GL_FALSE; glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if (ok!=GL_TRUE) {
            char log[1024]={}; glGetShaderInfoLog(shader,sizeof(log)-1,nullptr,log);
            SAVE_GL_LOGE("Shader compile failed: %s",log);
            glDeleteShader(shader); return 0;
        }
        return shader;
    }

    bool initialize() {
        EGLContext current=eglGetCurrentContext();
        if (current==EGL_NO_CONTEXT) return false;
        if (current!=g_context) {
            g_context=current; g_program=0; g_texture=0; g_vbo=0;
            g_width=g_height=0; g_failed=false; g_logged=false;
        }
        if (g_program&&g_texture&&g_vbo) return true;
        if (g_failed) return false;

        GLuint vs=compile(GL_VERTEX_SHADER,kVertex);
        GLuint fs=compile(GL_FRAGMENT_SHADER,kFragment);
        if (!vs||!fs) { if(vs)glDeleteShader(vs); if(fs)glDeleteShader(fs); g_failed=true; return false; }
        GLuint p=glCreateProgram();
        glAttachShader(p,vs); glAttachShader(p,fs);
        glBindAttribLocation(p,kPosition,"aPosition");
        glBindAttribLocation(p,kTexCoord,"aTexCoord");
        glLinkProgram(p); glDeleteShader(vs); glDeleteShader(fs);
        GLint linked=GL_FALSE; glGetProgramiv(p,GL_LINK_STATUS,&linked);
        if(linked!=GL_TRUE) {
            char log[1024]={}; glGetProgramInfoLog(p,sizeof(log)-1,nullptr,log);
            SAVE_GL_LOGE("Shader link failed: %s",log); glDeleteProgram(p); g_failed=true; return false;
        }
        g_program=p;
        g_scene=glGetUniformLocation(p,"uScene");
        g_texel=glGetUniformLocation(p,"uTexel");
        g_atmosphere=glGetUniformLocation(p,"uAtmosphere");
        g_bloom=glGetUniformLocation(p,"uBloom");
        g_sunlight=glGetUniformLocation(p,"uSunlight");
        g_grade=glGetUniformLocation(p,"uColorGrade");
        g_quality=glGetUniformLocation(p,"uQuality");
        glGenTextures(1,&g_texture); glGenBuffers(1,&g_vbo);
        if(!g_texture||!g_vbo) { g_failed=true; return false; }
        glBindBuffer(GL_ARRAY_BUFFER,g_vbo);
        glBufferData(GL_ARRAY_BUFFER,sizeof(kQuad),kQuad,GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        glBindTexture(GL_TEXTURE_2D,g_texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D,0);
        return true;
    }

    void saveAttrib(GLuint index,AttributeState& a) {
        glGetVertexAttribiv(index,GL_VERTEX_ATTRIB_ARRAY_ENABLED,&a.enabled);
        glGetVertexAttribiv(index,GL_VERTEX_ATTRIB_ARRAY_SIZE,&a.size);
        glGetVertexAttribiv(index,GL_VERTEX_ATTRIB_ARRAY_TYPE,&a.type);
        glGetVertexAttribiv(index,GL_VERTEX_ATTRIB_ARRAY_NORMALIZED,&a.normalized);
        glGetVertexAttribiv(index,GL_VERTEX_ATTRIB_ARRAY_STRIDE,&a.stride);
        glGetVertexAttribiv(index,GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING,&a.buffer);
        glGetVertexAttribPointerv(index,GL_VERTEX_ATTRIB_ARRAY_POINTER,&a.pointer);
    }
    void capture(GLState& s) {
        glGetIntegerv(GL_CURRENT_PROGRAM,&s.program);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&s.arrayBuffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&s.activeTexture);
        glActiveTexture(GL_TEXTURE0); glGetIntegerv(GL_TEXTURE_BINDING_2D,&s.texture0);
        glGetIntegerv(GL_VIEWPORT,s.viewport);
        glGetBooleanv(GL_DEPTH_WRITEMASK,&s.depthMask);
        glGetBooleanv(GL_COLOR_WRITEMASK,s.colorMask);
        s.blend=glIsEnabled(GL_BLEND); s.depth=glIsEnabled(GL_DEPTH_TEST);
        s.cull=glIsEnabled(GL_CULL_FACE); s.scissor=glIsEnabled(GL_SCISSOR_TEST);
        s.stencil=glIsEnabled(GL_STENCIL_TEST);
        saveAttrib(kPosition,s.attrib[0]); saveAttrib(kTexCoord,s.attrib[1]);
    }
    void capability(GLenum c,GLboolean on) { if(on)glEnable(c);else glDisable(c); }
    void restore(const GLState& s) {
        const GLuint ids[2]={kPosition,kTexCoord};
        for(int i=0;i<2;i++) {
            const auto& a=s.attrib[i]; glBindBuffer(GL_ARRAY_BUFFER,a.buffer);
            glVertexAttribPointer(ids[i],a.size,a.type,a.normalized?GL_TRUE:GL_FALSE,a.stride,a.pointer);
            if(a.enabled)glEnableVertexAttribArray(ids[i]);else glDisableVertexAttribArray(ids[i]);
        }
        glBindBuffer(GL_ARRAY_BUFFER,s.arrayBuffer); glUseProgram(s.program);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,s.texture0);
        glActiveTexture(s.activeTexture);
        glViewport(s.viewport[0],s.viewport[1],s.viewport[2],s.viewport[3]);
        glDepthMask(s.depthMask); glColorMask(s.colorMask[0],s.colorMask[1],s.colorMask[2],s.colorMask[3]);
        capability(GL_BLEND,s.blend); capability(GL_DEPTH_TEST,s.depth);
        capability(GL_CULL_FACE,s.cull); capability(GL_SCISSOR_TEST,s.scissor);
        capability(GL_STENCIL_TEST,s.stencil);
    }
}

namespace SAVE_RenderPipeline {
    void SetSettings(const SAVE_RenderPipelineSettings& settings) { g_settings=settings; }

    void DrawWorldBeforeHud() {
        if(!g_settings.enabled||!initialize()) return;
        GLState state; capture(state);
        GLsizei w=state.viewport[2],h=state.viewport[3];
        if(w<=0||h<=0||w>4096||h>4096) { restore(state); return; }

        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,g_texture);
        if(w!=g_width||h!=g_height) {
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
            g_width=w; g_height=h;
        }
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,state.viewport[0],state.viewport[1],w,h);
        GLenum error=glGetError();
        if(error!=GL_NO_ERROR) {
            if(!g_logged) { SAVE_GL_LOGE("Framebuffer copy failed: 0x%04x; pass bypassed",error); g_logged=true; }
            restore(state); return;
        }

        glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST); glDisable(GL_STENCIL_TEST); glDepthMask(GL_FALSE);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glUseProgram(g_program); glUniform1i(g_scene,0);
        glUniform2f(g_texel,1.f/w,1.f/h);
        glUniform1f(g_atmosphere,safeValue(g_settings.atmosphere,.65f,0.f,1.f));
        glUniform1f(g_bloom,safeValue(g_settings.bloom,.45f,0.f,1.f));
        glUniform1f(g_sunlight,safeValue(g_settings.sunlight,.55f,0.f,1.f));
        glUniform1f(g_grade,safeValue(g_settings.colorGrade,.70f,0.f,1.f));
        glUniform1f(g_quality,static_cast<float>(std::max(0,std::min(2,g_settings.quality))));
        glBindBuffer(GL_ARRAY_BUFFER,g_vbo);
        glEnableVertexAttribArray(kPosition); glEnableVertexAttribArray(kTexCoord);
        glVertexAttribPointer(kPosition,2,GL_FLOAT,GL_FALSE,kStride,reinterpret_cast<const GLvoid*>(0));
        glVertexAttribPointer(kTexCoord,2,GL_FLOAT,GL_FALSE,kStride,reinterpret_cast<const GLvoid*>(sizeof(GLfloat)*2));
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        restore(state);
        if(!g_logged) { SAVE_GL_LOGI("SAVE atmospheric GLSL pipeline active"); g_logged=true; }
    }

    void Shutdown() {
        if(g_context!=EGL_NO_CONTEXT&&eglGetCurrentContext()==g_context) {
            if(g_program)glDeleteProgram(g_program);
            if(g_texture)glDeleteTextures(1,&g_texture);
            if(g_vbo)glDeleteBuffers(1,&g_vbo);
        }
        g_context=EGL_NO_CONTEXT; g_program=g_texture=g_vbo=0;
        g_width=g_height=0; g_failed=false; g_logged=false;
    }
}
