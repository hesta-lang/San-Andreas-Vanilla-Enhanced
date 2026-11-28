# San Andreas Vanilla Enhanced (SAVE)

SAVE is an independent AML graphics mod for **GTA San Andreas Android 2.00 (ARMv7)**. Its renderer keeps RenderWare in control and adds a custom GLSL ES 1.00 screen-space pipeline.

## 0.3.0-alpha — Complementary-inspired direction

This version removes the previous TimeCycle multipliers, native shadow-camera cap, native cloud injection, and the former exposure/contrast-only preset. The visual direction is now a custom atmospheric shader inspired by the broad visual goals of Complementary Shaders: richer atmosphere, controlled highlights, cinematic tone response, and a stronger separation between shadows and highlights.

Current shader stages:
- Scene capture from the active RenderWare framebuffer.
- Highlight extraction with a compact 5-tap or 9-tap sampling pattern.
- Soft highlight glow.
- Screen-space atmospheric tint and horizon response.
- Sunlight-inspired highlight lift.
- Cool-shadow / warm-highlight split toning.
- ACES-inspired filmic tone mapping.
- Final display encoding.

## Configuration

| Key | Default | Purpose |
|---|---:|---|
| `ShaderEnabled` | `true` | Enable the shader |
| `ShaderQuality` | `1` | 0 low / 1 balanced / 2 high |
| `Atmosphere` | `0.65` | Atmospheric color response |
| `Bloom` | `0.45` | Highlight glow |
| `Sunlight` | `0.55` | Highlight lift |
| `ColorGrade` | `0.70` | Cool shadows / warm highlights |

For the Mali-G51 start with quality 0 or 1. Quality 2 increases sampling and should only be tested after measuring frame pacing.

## Important technical limits

This alpha is a screen-space visual shader. Its atmospheric gradient is not depth-aware volumetric fog; its sunlight control is not a physically calculated directional light; and its bloom is a compact screen sampling approximation.

It does **not** yet provide geometry-aware dynamic shadows, SSAO, global illumination, PBR materials, normal-mapped surfaces, or true screen-space reflections. Those effects need RenderWare integration that exposes scene depth, normals, material properties, and/or shadow-map render targets. A full Complementary-style feature set cannot be honestly reproduced by a color-only framebuffer shader.

The shader is registered before GTA's 2D drawing event so the HUD is rendered after the effect. It captures the current scene using GLES2 and bypasses the pass if framebuffer capture reports an error. This still requires on-device validation on the target game build and Mali-G51.

## Build

- GTA SA Android 2.00
- AML
- ARMv7 / `armeabi-v7a`
- Android NDK 27.2 / C++17
- OpenGL ES 2.0 / GLSL ES 1.00
- RenderWare remains the game's scene renderer

A successful GitHub Actions build confirms compilation only, not runtime compatibility or performance.
