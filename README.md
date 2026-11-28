# San Andreas Vanilla Enhanced (SAVE)

Independent graphics enhancement for **Grand Theft Auto: San Andreas Android 2.00 (32-bit ARMv7)** through Android Mod Loader (AML).

SAVE preserves the game's original RenderWare renderer. It does not require Proper Shaders, SA_DOX, or SAShaderL.

## Current checkpoint — 0.1.6-alpha

- AML plugin entry point using the AML Plugin SDK.
- Targets GTA SA Android 2.00 / ARMv7.
- Ambient lighting: +10% to native world and object ambient channels.
- Solar / directional lighting: +8% through the Android TimeCycle `m_fIllumination` scalar, leaving the original sun direction and weather/time-cycle calculations intact.
- Dynamic shadows: reuses GTA's native `CRealTimeShadow` / `CShadowCamera` path. The maximum shadow-camera resolution is configurable as 64×64 (lower cost) or 128×128 (more detail); requests below the selected cap remain unchanged.
- Volumetric clouds: calls GTA's existing `CClouds::VolumetricCloudsRender` after the regular cloud pass, with a default 420m maximum working radius.
- Config options:
  - `DynamicShadowResolution=128`: use 128 for more detail, or 64 for lower GPU cost. Intermediate values are snapped to the nearest supported size.
  - `NativeVolumetricClouds=true`: enables the additional native cloud pass. Set it to `false` to disable it if it costs too much FPS.
  - `VolumetricCloudDistance=420.0`: sets the distance limit in game world units. SAVE clamps this value to 220–420 and never exceeds the game's own far-clip distance.

The cloud distance limit is enforced by hooking the native `CClouds::VolumetricCloudsGetMaxDistance` function. This matters because the volumetric renderer recalculates its maximum distance internally on each pass; merely writing `m_fVolumetricCloudMaxDistance` before the render call would be overwritten.

- SkyGFX Mobile detection after all AML mods have loaded, using the installed mobile plugin GUID `net.rusjj.skygfxmobile`.
- When SkyGFX Mobile is detected, SAVE skips its own TimeCycle lighting hook and its additional volumetric-cloud pass. SkyGFX remains responsible for its PS2 look and clouds. The independent shadow-resolution cap remains active.
- Identifies itself only for the GTA SA package `com.rockstargames.gtasa`.

### Shadow implementation scope

This is a low-resolution cap on the game's existing real-time shadow cameras, **not** a new shadow-map renderer. It does not inject additional shadow casters or replace RenderWare. Requests above 128 pixels per side are reduced to 128; smaller requests are preserved. The visual result and performance impact still require on-device testing.

### Cloud implementation scope

SAVE reuses the volume-cloud renderer and cloud textures already present in the Android game. It does not ship new cloud textures or a replacement cloud shader. The 420m radius is a conservative distance cap; the game's native cloud density and weather logic still control the cloud distribution. Disable `NativeVolumetricClouds` in the SAVE config if FPS drops or the clouds render incorrectly.

## SkyGFX Mobile compatibility and PS2 style

SAVE checks for the AML mod GUID:

```
net.rusjj.skygfxmobile
```

When this plugin is loaded, SAVE leaves the TimeCycle and volumetric cloud rendering to SkyGFX Mobile. SAVE does not bundle, modify, or redistribute SkyGFX Mobile.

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

A green workflow confirms that the ARMv7 shared library compiles and the expected artifact is produced. It does **not** prove that the shadows or clouds look correct or that FPS improves on the target phone.

On-device checks required before this alpha can be considered validated:

1. AML loads SAVE without plugin errors on GTA SA 2.00.
2. With SkyGFX Mobile installed, SAVE logs that SkyGFX Mobile was detected using GUID `net.rusjj.skygfxmobile`; its TimeCycle and extra volumetric-cloud hooks are skipped.
3. Without SkyGFX Mobile, ambient and solar changes follow day/night and weather transitions without overexposure.
4. Check the log for `Dynamic shadow camera resolution capped: ... -> 64` or `... -> 128`, depending on the config.
5. Check that clouds appear outdoors and do not render indoors or during loading screens. Verify that changing `VolumetricCloudDistance` changes the visible distance and never exceeds the value.
6. Compare FPS, cloud draw cost and stability on the Mali-G51 device.
7. Try `NativeVolumetricClouds=false` if the cloud pass causes a performance or visual problem.
8. Check compatibility with other mods that hook `CShadowCamera::Create`, `CClouds::Render`, or `CTimeCycle::Update`.

Do not treat this alpha as a validated release until both build and runtime checks pass.

## Credits and licenses

- AML Plugin SDK and AML: AndroidModLoader.
- SkyGFX Mobile is a separate third-party mod; see its original project and license before use.
- SAVE source code: project-owned.
