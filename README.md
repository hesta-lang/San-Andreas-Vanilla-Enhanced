# San Andreas Vanilla Enhanced (SAVE)

SAVE is an independent graphics enhancement for **Grand Theft Auto: San Andreas Android 2.00 (32-bit ARMv7)** using Android Mod Loader (AML).

The project keeps RenderWare as the game's scene renderer and adds a separate OpenGL ES post-processing pass. It does not depend on Proper Shaders, SA_DOX, SAShaderL, or SkyGFX.

## Modern Realistic — 0.2.0-alpha

The default profile is intended to move the image away from the stock GTA SA color presentation:

- Custom GLSL ES 1.00 fragment shader running on the game's GLES2 context.
- Full-screen scene capture and post-processing immediately before the 2D drawing stage, so GTA draws the HUD after the effect.
- Linear-space exposure and contrast adjustment.
- Saturation and restrained warm highlight grading.
- Four-tap highlight bloom with no extra render target.
- Adjustable vignette.
- Native TimeCycle ambient and illumination adjustments when SkyGFX Mobile is not present.
- Optional native cloud pass and a 64×64 / 128×128 cap for the game's existing shadow cameras.

This is a real shader-based image pass, not a small TimeCycle multiplier. It changes the rendered scene's color response and highlight treatment while leaving HUD drawing to the game.

## Configuration

SAVE creates its AML configuration file with these defaults:

| Key | Default | Purpose |
| --- | ---: | --- |
| `ModernPipeline` | `true` | Enable the custom GLES2 post-process |
| `PreserveSkyGFXOutput` | `true` | If SkyGFX Mobile is detected, skip SAVE's color pass |
| `Exposure` | `1.10` | Overall exposure |
| `BloomStrength` | `0.18` | Bright-area glow |
| `Contrast` | `1.08` | Contrast |
| `Saturation` | `1.10` | Color intensity |
| `Vignette` | `0.10` | Edge darkening |
| `Warmth` | `0.035` | Warm highlight tint |
| `DynamicShadowResolution` | `128` | Cap native shadow-camera size to 128; values below 96 select 64 |
| `NativeVolumetricClouds` | `true` | Run the game's native volumetric cloud pass when SkyGFX is absent |
| `VolumetricCloudDistance` | `420.0` | Native cloud distance cap, clamped to 220–420 |

For a lighter profile on the Mali-G51, try `BloomStrength=0.10`, `Vignette=0.06`, and `Exposure=1.05`. To compare with the unprocessed scene, set `ModernPipeline=false`.

## SkyGFX Mobile compatibility

SAVE detects the Android plugin GUID `net.rusjj.skygfxmobile` after AML loads all mods.

- With the default `PreserveSkyGFXOutput=true`, SAVE does not apply its color grading over SkyGFX's PS2 color output.
- Set `PreserveSkyGFXOutput=false` to deliberately stack SAVE's modern grade on top of SkyGFX.
- SAVE skips its own TimeCycle and additional cloud hooks while SkyGFX Mobile is present.
- SAVE does not bundle, modify, or redistribute SkyGFX Mobile.

## Technical limits of this alpha

This release introduces a color-only post-process. It does **not** yet implement screen-space ambient occlusion, depth-aware fog, screen-space reflections, physically based materials, global illumination, or a new dynamic shadow-map renderer. The shadow control only limits the resolution of the game's existing shadow-camera path. The cloud effect reuses the game's native volumetric-cloud renderer and textures.

A shader can strongly change color and highlight appearance, but it cannot create correct per-pixel lighting, occlusion, or reflections without reliable scene depth, normals, and a compatible render-target path. Those systems require separate stages and on-device validation; they are not claimed in this build.

The pass runs before GTA's 2D drawing event and restores the GL program, texture, buffer, viewport, vertex attribute, and relevant enable/mask state after drawing. If the GLSL program cannot initialize for the current GL context, the pass is skipped and the original scene remains available.

## Build target

- GTA SA Android 2.00
- `armeabi-v7a`
- Android Mod Loader
- Android NDK 27.2 / C++17
- GLES2 shader profile
- Original RenderWare scene renderer

GitHub Actions builds `build/libs/armeabi-v7a/libSAVE.so` and uploads the artifact `SAVE-Android-ARMv7-alpha`.

## Validation required

A green Actions run only proves that the ARMv7 library builds and the artifact is produced. It does not prove that the post-process displays correctly or performs well on the phone.

On-device validation is still required for:
1. Correct scene capture and no black frame on GTA SA 2.00.
2. HUD, radar, menus, pause screen, and touch controls remain legible and unmodified.
3. No GL state leakage into RenderWare after the pass.
4. No shader compile or context recreation errors in the SAVE log.
5. Day/night and weather remain recognizable with the modern grade.
6. FPS and frame pacing on Mali-G51, comparing enabled and disabled.
7. SkyGFX output is preserved with the compatibility option enabled.

Do not call this alpha validated until it passes both build and runtime testing.

## Credits and licenses

- AML Plugin SDK and AML mod headers: AndroidModLoader.
- SAVE source code: project-owned.
