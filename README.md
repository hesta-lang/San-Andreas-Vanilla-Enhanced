# San Andreas Vanilla Enhanced (SAVE)

An independent Android enhancement project for **Grand Theft Auto: San Andreas 2.00 (32-bit ARMv7)** using Android Mod Loader (AML).

SAVE keeps the original RenderWare renderer. It does not depend on Proper Shaders, SA_DOX or SAShaderL.

## Current implementation — 0.1.0-alpha

- AML plugin entry point using the AML Plugin SDK.
- Hooks the Android 2.00 `CTimeCycle::Update` function through the SDK.
- Enhances the game's existing ambient lighting channels by 10%.
- Enhances the game's existing directional/solar colour channels by 8%.
- Preserves the game's own TimeCycle colours, weather transitions and sun direction.
- Does not replace RenderWare or add a full-screen post-processing pass.

**Important:** this first alpha uses GTA's native TimeCycle/RenderWare lighting inputs. It is not yet the planned custom GLSL material-shader pipeline, and the visual result still requires in-game validation on the target device. Dynamic shadow mapping is not implemented in this build.

## Target

- GTA San Andreas Android 2.00
- ARMv7 / `armeabi-v7a`
- Android Mod Loader (AML)
- Android NDK / C++17
- Original RenderWare renderer

## Build

GitHub Actions checks out the pinned AML Plugin SDK and AML mod headers, then builds:

`build/libs/armeabi-v7a/libSAVE.so`

The workflow artifact is named `SAVE-Android-ARMv7-alpha`.

## Installation

After a successful Actions build, download the artifact and place `libSAVE.so` in the AML mods directory used by your GTA SA 2.00 installation. Keep a backup of the game files and test with other graphics mods disabled first.

## Validation still required

1. Confirm the plugin loads without errors in AML.
2. Confirm day/night and weather transitions remain correct.
3. Compare ambient and direct sunlight in the same location and time with SAVE enabled/disabled.
4. Check frame rate and stability on the target Mali-G51 device.

Do not treat this alpha as a validated release until those checks pass.

## Credits and licenses

- AML Plugin SDK: AndroidModLoader, see the upstream repository and its license.
- AML mod headers: AndroidModLoader, see the upstream repository and its license.
- SAVE source code: project-owned.
