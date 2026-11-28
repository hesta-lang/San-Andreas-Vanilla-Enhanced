#include "render_pipeline.h"

#include <android/log.h>
#include <algorithm>
#include <cmath>
#include <cstddef>

#include <EGL/egl.h>
#include <GLES2/gl2.h>

#define SAVE_GL_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SAVE-GL", __VA_ARGS__)
#define SAVE_GL_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SAVE-GL", __VA_ARGS__)

namespace
{
    constexpr GLint kPositionAttribute = 0;
    constexpr GLint kTexCoordAttribute = 1;
    constexpr GLsizei kVertexStride = sizeof(GLfloat) * 4;

    const GLfloat kFullscreenQuad[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
         1.0f,  1.0f, 1.0f, 1.0f
    };

    const char* kVertexShader = R"(
        attribute vec2 aPosition;
        attribute vec2 aTexCoord;
        varying vec2 vTexCoord;

        void main()
        {
            vTexCoord = aTexCoord;
            gl_Position = vec4(aPosition, 0.0, 1.0);
        }
    )";

    // GLSL ES 1.00: compatible with the GLES2 context used by the Android 2.00 target.
    // The pass is deliberately color-only: it does not pretend to have scene depth,
    // world normals, or physically based material data.
    const char* kFragmentShader = R"(
        precision mediump float;

        varying vec2 vTexCoord;
        uniform sampler2D uScene;
        uniform vec2 uTexel;
        uniform float uExposure;
        uniform float uBloomStrength;
        uniform float uContrast;
        uniform float uSaturation;
        uniform float uVignette;
        uniform float uWarmth;

        float Luminance(vec3 c)
        {
            return dot(c, vec3(0.2126, 0.7152, 0.0722));
        }

        vec3 ToLinear(vec3 c)
        {
            return pow(max(c, vec3(0.0)), vec3(2.2));
        }

        vec3 ToDisplay(vec3 c)
        {
            return pow(max(c, vec3(0.0)), vec3(1.0 / 2.2));
        }

        void main()
        {
            vec4 source = texture2D(uScene, vTexCoord);
            vec3 base = ToLinear(source.rgb);

            // Four low-cost samples create a soft highlight glow without extra FBOs.
            vec3 glowN = ToLinear(texture2D(uScene, vTexCoord + vec2(0.0, -uTexel.y * 1.6)).rgb);
            vec3 glowS = ToLinear(texture2D(uScene, vTexCoord + vec2(0.0,  uTexel.y * 1.6)).rgb);
            vec3 glowE = ToLinear(texture2D(uScene, vTexCoord + vec2( uTexel.x * 1.6, 0.0)).rgb);
            vec3 glowW = ToLinear(texture2D(uScene, vTexCoord + vec2(-uTexel.x * 1.6, 0.0)).rgb);

            vec3 glow = (glowN + glowS + glowE + glowW) * 0.25;
            float highlightMask = smoothstep(0.62, 1.08, Luminance(glow));
            glow = max(glow - vec3(0.58), vec3(0.0)) * highlightMask;

            vec3 graded = base * uExposure;
            graded += glow * uBloomStrength;

            float luma = Luminance(graded);
            graded = mix(vec3(luma), graded, uSaturation);
            graded = (graded - vec3(0.5)) * uContrast + vec3(0.5);

            // Warm highlights; keep the effect restrained so weather and time-of-day
            // colors supplied by GTA remain visible.
            float highlight = smoothstep(0.28, 0.90, Luminance(base));
            graded.r += uWarmth * highlight;
            graded.g += uWarmth * highlight * 0.18;
            graded.b -= uWarmth * highlight * 0.72;

            vec2 centered = vTexCoord * 2.0 - 1.0;
            float radius = dot(centered, centered);
            float edgeFade = 1.0 - uVignette * smoothstep(0.30, 1.45, radius);
            graded *= edgeFade;

            gl_FragColor = vec4(clamp(ToDisplay(graded), 0.0, 1.0), source.a);
        }
    )";

    struct SavedAttribute
    {
        GLint enabled = GL_FALSE;
        GLint size = 4;
        GLint type = GL_FLOAT;
        GLint normalized = GL_FALSE;
        GLint stride = 0;
        GLint buffer = 0;
        GLvoid* pointer = nullptr;
    };

    struct SavedGlState
    {
        GLint program = 0;
        GLint arrayBuffer = 0;
        GLint activeTexture = GL_TEXTURE0;
        GLint texture0 = 0;
        GLint viewport[4] = {0, 0, 0, 0};
        GLboolean blend = GL_FALSE;
        GLboolean depth = GL_FALSE;
        GLboolean cull = GL_FALSE;
        GLboolean scissor = GL_FALSE;
        GLboolean stencil = GL_FALSE;
        GLboolean depthMask = GL_TRUE;
        GLboolean colorMask[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
        SavedAttribute attributes[2];
    };

    SAVE_RenderPipelineSettings g_settings;
    EGLContext g_context = EGL_NO_CONTEXT;
    GLuint g_program = 0;
    GLuint g_sceneTexture = 0;
    GLuint g_quadBuffer = 0;
    GLint g_sceneUniform = -1;
    GLint g_texelUniform = -1;
    GLint g_exposureUniform = -1;
    GLint g_bloomUniform = -1;
    GLint g_contrastUniform = -1;
    GLint g_saturationUniform = -1;
    GLint g_vignetteUniform = -1;
    GLint g_warmthUniform = -1;
    GLsizei g_textureWidth = 0;
    GLsizei g_textureHeight = 0;
    bool g_attemptedForContext = false;
    bool g_loggedReady = false;
    bool g_loggedSkipped = false;
    bool g_loggedInvalidViewport = false;
    bool g_loggedCopyFailure = false;

    float FiniteClamp(float value, float fallback, float minimum, float maximum)
    {
        if (!std::isfinite(value))
            return fallback;
        return std::max(minimum, std::min(value, maximum));
    }

    GLuint CompileShader(GLenum type, const char* source)
    {
        const GLuint shader = glCreateShader(type);
        if (!shader)
            return 0;

        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint compiled = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (compiled != GL_TRUE)
        {
            char log[1024] = {};
            GLsizei length = 0;
            glGetShaderInfoLog(shader, sizeof(log) - 1, &length, log);
            SAVE_GL_LOGE("GLSL shader compilation failed: %s", log);
            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }

    bool EnsureResources()
    {
        const EGLContext currentContext = eglGetCurrentContext();
        if (currentContext == EGL_NO_CONTEXT)
            return false;

        if (currentContext != g_context)
        {
            // Old GL names belong to the old context and must not be reused.
            g_context = currentContext;
            g_program = 0;
            g_sceneTexture = 0;
            g_quadBuffer = 0;
            g_textureWidth = 0;
            g_textureHeight = 0;
            g_attemptedForContext = false;
            g_loggedReady = false;
            g_loggedInvalidViewport = false;
            g_loggedCopyFailure = false;
        }

        if (g_program && g_sceneTexture && g_quadBuffer)
            return true;

        if (g_attemptedForContext)
            return false;

        g_attemptedForContext = true;

        const GLuint vertex = CompileShader(GL_VERTEX_SHADER, kVertexShader);
        if (!vertex)
            return false;

        const GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, kFragmentShader);
        if (!fragment)
        {
            glDeleteShader(vertex);
            return false;
        }

        const GLuint program = glCreateProgram();
        if (!program)
        {
            glDeleteShader(vertex);
            glDeleteShader(fragment);
            return false;
        }

        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glBindAttribLocation(program, kPositionAttribute, "aPosition");
        glBindAttribLocation(program, kTexCoordAttribute, "aTexCoord");
        glLinkProgram(program);

        glDeleteShader(vertex);
        glDeleteShader(fragment);

        GLint linked = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (linked != GL_TRUE)
        {
            char log[1024] = {};
            GLsizei length = 0;
            glGetProgramInfoLog(program, sizeof(log) - 1, &length, log);
            SAVE_GL_LOGE("GLSL program link failed: %s", log);
            glDeleteProgram(program);
            return false;
        }

        g_program = program;
        g_sceneUniform = glGetUniformLocation(g_program, "uScene");
        g_texelUniform = glGetUniformLocation(g_program, "uTexel");
        g_exposureUniform = glGetUniformLocation(g_program, "uExposure");
        g_bloomUniform = glGetUniformLocation(g_program, "uBloomStrength");
        g_contrastUniform = glGetUniformLocation(g_program, "uContrast");
        g_saturationUniform = glGetUniformLocation(g_program, "uSaturation");
        g_vignetteUniform = glGetUniformLocation(g_program, "uVignette");
        g_warmthUniform = glGetUniformLocation(g_program, "uWarmth");

        if (g_sceneUniform < 0 || g_texelUniform < 0 ||
            g_exposureUniform < 0 || g_bloomUniform < 0 ||
            g_contrastUniform < 0 || g_saturationUniform < 0 ||
            g_vignetteUniform < 0 || g_warmthUniform < 0)
        {
            SAVE_GL_LOGE("GLSL program is missing one or more required uniforms");
            glDeleteProgram(g_program);
            g_program = 0;
            return false;
        }

        glGenTextures(1, &g_sceneTexture);
        glGenBuffers(1, &g_quadBuffer);
        if (!g_sceneTexture || !g_quadBuffer)
        {
            SAVE_GL_LOGE("Unable to allocate SAVE post-processing resources");
            return false;
        }

        glBindBuffer(GL_ARRAY_BUFFER, g_quadBuffer);
        glBufferData(GL_ARRAY_BUFFER, sizeof(kFullscreenQuad), kFullscreenQuad, GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glBindTexture(GL_TEXTURE_2D, g_sceneTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);

        SAVE_GL_LOGI("Modern Realistic GLES2 pipeline initialized");
        g_loggedReady = true;
        return true;
    }

    void SaveAttribute(GLuint index, SavedAttribute& state)
    {
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &state.enabled);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_SIZE, &state.size);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_TYPE, &state.type);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &state.normalized);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &state.stride);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &state.buffer);
        glGetVertexAttribPointerv(index, GL_VERTEX_ATTRIB_ARRAY_POINTER, &state.pointer);
    }

    void CaptureState(SavedGlState& state)
    {
        glGetIntegerv(GL_CURRENT_PROGRAM, &state.program);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &state.arrayBuffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &state.activeTexture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &state.texture0);
        glGetIntegerv(GL_VIEWPORT, state.viewport);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &state.depthMask);
        glGetBooleanv(GL_COLOR_WRITEMASK, state.colorMask);

        state.blend = glIsEnabled(GL_BLEND);
        state.depth = glIsEnabled(GL_DEPTH_TEST);
        state.cull = glIsEnabled(GL_CULL_FACE);
        state.scissor = glIsEnabled(GL_SCISSOR_TEST);
        state.stencil = glIsEnabled(GL_STENCIL_TEST);

        SaveAttribute(kPositionAttribute, state.attributes[0]);
        SaveAttribute(kTexCoordAttribute, state.attributes[1]);
    }

    void RestoreCapability(GLenum capability, GLboolean enabled)
    {
        if (enabled)
            glEnable(capability);
        else
            glDisable(capability);
    }

    void RestoreState(const SavedGlState& state)
    {
        const GLuint indices[2] = {kPositionAttribute, kTexCoordAttribute};
        for (GLuint i = 0; i < 2; ++i)
        {
            const SavedAttribute& attribute = state.attributes[i];
            glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(attribute.buffer));
            glVertexAttribPointer(
                indices[i],
                attribute.size,
                static_cast<GLenum>(attribute.type),
                attribute.normalized ? GL_TRUE : GL_FALSE,
                attribute.stride,
                attribute.pointer
            );

            if (attribute.enabled)
                glEnableVertexAttribArray(indices[i]);
            else
                glDisableVertexAttribArray(indices[i]);
        }

        glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(state.arrayBuffer));
        glUseProgram(static_cast<GLuint>(state.program));

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(state.texture0));
        glActiveTexture(static_cast<GLenum>(state.activeTexture));

        glViewport(state.viewport[0], state.viewport[1],
                   state.viewport[2], state.viewport[3]);
        glDepthMask(state.depthMask);
        glColorMask(state.colorMask[0], state.colorMask[1],
                    state.colorMask[2], state.colorMask[3]);

        RestoreCapability(GL_BLEND, state.blend);
        RestoreCapability(GL_DEPTH_TEST, state.depth);
        RestoreCapability(GL_CULL_FACE, state.cull);
        RestoreCapability(GL_SCISSOR_TEST, state.scissor);
        RestoreCapability(GL_STENCIL_TEST, state.stencil);
    }

    void DrawPass(const SavedGlState& state)
    {
        const GLsizei width = state.viewport[2];
        const GLsizei height = state.viewport[3];

        if (width <= 0 || height <= 0 || width > 4096 || height > 4096)
        {
            if (!g_loggedInvalidViewport)
            {
                SAVE_GL_LOGE("Skipping post-process pass: invalid viewport %dx%d", width, height);
                g_loggedInvalidViewport = true;
            }
            return;
        }

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_sceneTexture);

        if (g_textureWidth != width || g_textureHeight != height)
        {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
                         GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            g_textureWidth = width;
            g_textureHeight = height;
        }

        // Copy the completed 3D scene into a texture before drawing the grade.
        // This uses the active RenderWare framebuffer; no EGL swap hook is needed.
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                            state.viewport[0], state.viewport[1],
                            width, height);

        // If the active RenderWare target cannot be copied (for example, an
        // unsupported multisampled target), leave the original scene untouched.
        const GLenum copyError = glGetError();
        if (copyError != GL_NO_ERROR)
        {
            if (!g_loggedCopyFailure)
            {
                SAVE_GL_LOGE("Scene capture failed (GLES error 0x%04x); bypassing this frame",
                             static_cast<unsigned int>(copyError));
                g_loggedCopyFailure = true;
            }
            return;
        }

        glViewport(state.viewport[0], state.viewport[1], width, height);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_STENCIL_TEST);
        glDepthMask(GL_FALSE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

        glUseProgram(g_program);
        glUniform1i(g_sceneUniform, 0);
        glUniform2f(g_texelUniform, 1.0f / static_cast<float>(width),
                    1.0f / static_cast<float>(height));
        glUniform1f(g_exposureUniform,
                    FiniteClamp(g_settings.exposure, 1.10f, 0.50f, 1.80f));
        glUniform1f(g_bloomUniform,
                    FiniteClamp(g_settings.bloomStrength, 0.18f, 0.0f, 0.60f));
        glUniform1f(g_contrastUniform,
                    FiniteClamp(g_settings.contrast, 1.08f, 0.70f, 1.40f));
        glUniform1f(g_saturationUniform,
                    FiniteClamp(g_settings.saturation, 1.10f, 0.50f, 1.50f));
        glUniform1f(g_vignetteUniform,
                    FiniteClamp(g_settings.vignette, 0.10f, 0.0f, 0.35f));
        glUniform1f(g_warmthUniform,
                    FiniteClamp(g_settings.warmth, 0.035f, -0.10f, 0.12f));

        glBindBuffer(GL_ARRAY_BUFFER, g_quadBuffer);
        glEnableVertexAttribArray(kPositionAttribute);
        glEnableVertexAttribArray(kTexCoordAttribute);
        glVertexAttribPointer(kPositionAttribute, 2, GL_FLOAT, GL_FALSE,
                              kVertexStride, reinterpret_cast<const GLvoid*>(0));
        glVertexAttribPointer(kTexCoordAttribute, 2, GL_FLOAT, GL_FALSE,
                              kVertexStride, reinterpret_cast<const GLvoid*>(sizeof(GLfloat) * 2));

        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
}

namespace SAVE_RenderPipeline
{
    void SetSettings(const SAVE_RenderPipelineSettings& settings)
    {
        g_settings = settings;
    }

    void DrawWorldBeforeHud()
    {
        if (!g_settings.enabled)
            return;

        if (g_settings.skyGfxLoaded && g_settings.preserveSkyGfxOutput)
        {
            if (!g_loggedSkipped)
            {
                SAVE_GL_LOGI("SkyGFX Mobile compatibility profile: custom color pass bypassed");
                g_loggedSkipped = true;
            }
            return;
        }

        SavedGlState state;
        CaptureState(state);

        if (!EnsureResources())
        {
            RestoreState(state);
            return;
        }

        DrawPass(state);
        RestoreState(state);
    }

    void Shutdown()
    {
        if (eglGetCurrentContext() == g_context && g_context != EGL_NO_CONTEXT)
        {
            if (g_program)
                glDeleteProgram(g_program);
            if (g_sceneTexture)
                glDeleteTextures(1, &g_sceneTexture);
            if (g_quadBuffer)
                glDeleteBuffers(1, &g_quadBuffer);
        }

        g_context = EGL_NO_CONTEXT;
        g_program = 0;
        g_sceneTexture = 0;
        g_quadBuffer = 0;
        g_textureWidth = 0;
        g_textureHeight = 0;
        g_attemptedForContext = false;
        g_loggedReady = false;
        g_loggedSkipped = false;
    }
}
