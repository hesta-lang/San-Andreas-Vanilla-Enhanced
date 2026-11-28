# San Andreas Vanilla Enhanced (SAVE)

Independent graphics enhancement for **Grand Theft Auto: San Andreas Android 2.00 (32-bit ARMv7)** through Android Mod Loader (AML).

SAVE keeps the original RenderWare renderer. It does not require Proper Shaders, SA_DOX, or SAShaderL.

## Current checkpoint — 0.1.1-alpha

- AML plugin entry point using the AML Plugin SDK.
- Targets GTA SA Android 2.00 / ARMv7.
- Uses the game's native TimeCycle data rather than replacing RenderWare.
- Applies a restrained 10% multiplier to the native world and object ambient channels when SkyGFX Mobile is not installed.
- Detects SkyGFX Mobile after all AML mods have loaded.
- When SkyGFX Mobile is detected, SAVE does not install its TimeCycle lighting hook. This prevents SAVE's ambient adjustment from stacking with SkyGFX's PS2-style lighting, shading, and colour pipeline.
- Identifies itself only for the GTA SA package `com.rockstargames.gtasa`.

### Not implemented in this checkpoint

- **Enhanced solar/direct-light intensity:** not implemented by SAVE. The earlier alpha multiplied `m_fDirectionalRed/Green/Blue`, but the pinned mobile SDK identifies those slots as ambient values before brightness. That was not a valid solar-light implementation and has been removed.
- SAVE-owned dynamic shadow mapping.
- SAVE-owned volumetric / procedural cloud rendering.
- A custom replacement GLSL renderer or full-screen post-processing pipeline.

GTA's existing sun direction, sun lighting, day/night cycle, weather, and RenderWare renderer remain under the game's control. SkyGFX Mobile can provide its own PS2 rendering effects when installed separately.

## SkyGFX Mobile compatibility

SAVE checks for the AML mod GUID:

```
net.tofw.rusjj.gtasa.skygfx
```

When that plugin is loaded, SAVE abstains from changing TimeCycle ambient values. SkyGFX Mobile remains responsible for its PS2-style rendering path. SAVE does not bundle, modify, or redistribute SkyGFX Mobile.

Install a GTA SA Android-compatible SkyGFX Mobile build separately through AML. The PC SkyGFX plugin is not a substitute for the mobile port.

## Build target

- GTA San Andreas Android 2.00
- `armeabi-v7a`
- Android Mod Loader
- Android NDK / C++17
- Original RenderWare renderer

GitHub Actions builds `build/libs/armeabi-v7a/libSAVE.so` and uploads the `SAVE-Android-ARMv7-alpha` artifact.

## Validation gates

A green workflow confirms that the source compiles and the expected ARMv7 shared library is produced. It does **not** prove in-game visual correctness.

Before starting the next graphics feature, test:

1. AML loads SAVE without plugin errors on GTA SA 2.00.
2. With SkyGFX Mobile installed, SAVE logs that its TimeCycle hook is skipped and SkyGFX's PS2 appearance remains intact.
3. Without SkyGFX Mobile, SAVE loads and the ambient adjustment does not break day/night or weather transitions.
4. Compare FPS and stability on the target Mali-G51 device.
5. Check for incompatibilities with other mods that also hook TimeCycle.

Do not treat this alpha as a validated release until both build and runtime checks pass.

## Credits and licenses

- AML Plugin SDK and AML: AndroidModLoader.
- SkyGFX Mobile is a separate third-party mod; see its original project and license before use.
- SAVE source code: project-owned.
