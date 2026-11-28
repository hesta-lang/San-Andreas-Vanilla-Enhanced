# San Andreas Vanilla Enhanced (SAVE)

Independent graphics enhancement for **Grand Theft Auto: San Andreas Android 2.00 (32-bit ARMv7)** through Android Mod Loader (AML).

SAVE preserves the game's original RenderWare renderer. It does not require Proper Shaders, SA_DOX, or SAShaderL.

## Current checkpoint — 0.1.2-alpha

- AML plugin entry point using the AML Plugin SDK.
- Targets GTA SA Android 2.00 / ARMv7.
- Ambient lighting: +10% to the native world and object ambient channels.
- Solar / directional lighting: +8% through the Android TimeCycle `m_fIllumination` scalar, leaving the original sun direction and weather/time-cycle calculations intact.
- Dynamic shadows: reuses GTA's native `CRealTimeShadow` / `CShadowCamera` path and caps shadow-camera creation requests at 128×128. Requests at or below 128 remain unchanged.
- SkyGFX Mobile detection after all AML mods have loaded.
- When SkyGFX Mobile is detected, SAVE skips its own TimeCycle lighting hook so its PS2-style lighting, shading and colour pipeline are not double-adjusted. The native shadow-resolution cap remains active.
- Identifies itself only for the GTA SA package `com.rockstargames.gtasa`.

### Shadow implementation scope

This is a low-resolution cap on the game's existing real-time shadow cameras, **not** a new shadow-map renderer. It does not inject additional shadow casters or replace RenderWare. Shadows requested above 128 pixels per side are reduced to 128; smaller requests are preserved. The visual result and performance impact still require on-device testing.

### Not implemented in this checkpoint

- SAVE-owned volumetric / procedural cloud rendering.
- Custom GLSL renderer or full-screen post-processing pipeline.
- A new cascaded shadow-map system.

## SkyGFX Mobile compatibility and PS2 style

SAVE checks for the AML mod GUID:

```
net.tofw.rusjj.gtasa.skygfx
```

When SkyGFX Mobile is loaded, SAVE abstains from changing TimeCycle lighting values. SkyGFX Mobile remains responsible for its PS2 rendering path. SAVE does not bundle, modify, or redistribute SkyGFX Mobile.

For the PS2 look in the mobile port, use these SkyGFX settings:

- `PS2_Shading=true`
- `PS2_Sun=true`
- `Colorfilter=ps2`

Install a GTA SA Android-compatible SkyGFX Mobile build separately through AML. The PC SkyGFX plugin is not a substitute for the mobile port.

## Build target

- GTA San Andreas Android 2.00
- `armeabi-v7a`
- Android Mod Loader
- Android NDK / C++17
- Original RenderWare renderer

GitHub Actions builds `build/libs/armeabi-v7a/libSAVE.so` and uploads the `SAVE-Android-ARMv7-alpha` artifact.

## Validation gates

A green workflow confirms that the ARMv7 shared library compiles and the expected artifact is produced. It does **not** prove that the shadows look correct or that FPS improves on the target phone.

On-device checks required before this alpha can be considered validated:

1. AML loads SAVE without plugin errors on GTA SA 2.00.
2. With SkyGFX Mobile installed, SAVE logs that its TimeCycle hook is skipped and the PS2 colour/shading style remains intact.
3. Without SkyGFX Mobile, ambient and solar changes follow day/night and weather transitions without overexposure.
4. Check the log for `Dynamic shadow camera resolution capped: ... -> 128`.
5. Compare dynamic shadow detail, FPS and stability on the Mali-G51 device.
6. Check compatibility with other mods that hook `CShadowCamera::Create` or `CTimeCycle::Update`.

Do not treat this alpha as a validated release until both build and runtime checks pass.

## Credits and licenses

- AML Plugin SDK and AML: AndroidModLoader.
- SkyGFX Mobile is a separate third-party mod; see its original project and license before use.
- SAVE source code: project-owned.
