# Android crash 2026-12-02: "Array index out of bounds: 8 into an array of size 8"

## TL;DR
- **Phone:** TECNO KI5q (Android 13, **PowerVR Rogue GE8320**). It's not the RMX3710 and not the Huawei.
- **When:** it crashed on the **first rendered frame of every launch**. The window teardown in the logcat is the process dying, not the cause.
- **Not our C++.** It's an engine OpenGL ES limit.
- **Fix:** run that GPU family on **Vulkan**, which is a config change only (`Config/DefaultDeviceProfiles.ini`). Verified on the phone.

## Symbolicated stack (build 2026-12-01 17:37, `Binaries/Android/GTAIndia_Symbols_v1`)
```
FDebug::CheckVerifyFailedImpl2
FOpenGLDynamicRHI::InternalSetShaderBufferUAV        PendingState.UAVs[8], array size 8
FOpenGLResourceBinder::SetSRV                        storage-buffer SRV -> UAV slot
FOpenGLDynamicRHI::SetShaderParametersCommon
FRHICommandSetShaderParameters<FRHIComputeShader>::Execute
FRHICommandListBase::Execute ... FRHIThread::Run     (RHI thread)
-- with -norhithread --
FRHICommandListImmediate::ImmediateFlush <- FRDGBuilder::Execute <- FSceneRenderProcessor::Execute <- RenderingThreadMain
```

## Root cause
1. BaseDeviceProfiles matches `PowerVR Rogue GE8*` → `Android_PowerVR_GE8xxx`, which inherits `r.Android.DisableVulkanSupport=1`. So it runs **OpenGL ES**, even though the device reports Vulkan 1.1.131.
2. Its GL driver: `GL_MAX_COMBINED_IMAGE_UNIFORMS = 8` and ≤ 8 storage blocks. UE sizes its UAV/SSBO slot table to 8.
3. A renderer **compute** pass on the first frame binds a 9th storage buffer. UE 5.6's GL RHI has no bounds check, so `TArray` asserts.
   - The most likely candidate is the mobile **GPUScene** / instance-culling passes (`r.Mobile.SupportGPUScene`, default on). The pass name can't be printed in this build because RDG immediate mode is compiled out.
4. On Vulkan, the same build runs L_Basti fine on that phone (tested with `-dpcvars=r.Android.DisableVulkanSupport=0`).

**Our arrays:** nothing from `Source/GTAIndia/Main` is in the stack. No size-8 array of ours is involved.

## Changes
| File | Change |
|---|---|
| `Config/DefaultDeviceProfiles.ini` | `[Android_PowerVR_GE8xxx]` `r.Android.DisableVulkanSupport=0` → Vulkan on GE8xxx phones. |
| `Source/GTAIndia/Main/UI/HVVirtualJoystick.*` | Releases the stick on `ApplicationWillDeactivate` (Home or lock) and on mouse-capture loss. Before, a finger lifted while the app was backgrounded left it stuck "held". |
| `Source/GTAIndia/Main/UI/HVTouchLookArea.*` | Same for the look area. The pending drag is cleared, so the camera doesn't jump on return. |
| `Plugins/BlueprintTools/Scripts/symbolicate_android.py` | Reusable symbolicator (below). |

`HVTouchButton` needs no change: `SButton` already fires Released when it loses capture.

The 2026-11-30 precautions (`Docs/UI/Handover_Fixes_2026-11-30.md`: checkpoint restore order, debug draw compiled out on Android) are **unrelated** to this crash.

## Still open / risk
- **Other GLES-only phones with only 8 storage slots will still crash.** Examples are older PowerVR or Mali-T devices without working Vulkan.
  - The general fix is `r.Mobile.SupportGPUScene=0` for Android (`Config/Android/AndroidEngine.ini`, `[/Script/Engine.RendererSettings]`). It's read-only and changes shaders, so it applies to **every** Android phone.
  - The cost is losing GPUScene auto-instancing, which means more draw calls (budget < 300).
  - Do this only if such a phone matters. Measure the draw calls on the RMX3710 first.
- **Epic keeps GE8xxx off Vulkan by default, likely because of driver bugs.** If the TECNO shows visual glitches or `VK_ERROR_*`, tell me.
- **The TECNO still has a test override file.** `/sdcard/Android/data/com.Treta.GTAIndia/files/UnrealGame/GTAIndia/UECommandLine.txt` = `-dpcvars=r.Android.DisableVulkanSupport=0`, so the current APK is playable there. **Delete it after installing the new APK**, so the test checks the real config:
  `adb -s 0995831361053548 shell rm /sdcard/Android/data/com.Treta.GTAIndia/files/UnrealGame/GTAIndia/UECommandLine.txt`

## Build / package
- Build the editor with it **closed** (plan §4). The header changes in the touch widgets need a full build, not Live Coding.
- Package (cooks the slice map `L_Basti`; add `+/Game/Main/Maps/L_Lane` only if you still want the perf map):
  ```
  RunUAT BuildCookRun -platform=Android -cookflavor=ASTC -clientconfig=Development -build -nocompileeditor -cook -iterate -map=/Game/Main/Maps/L_Basti "-AdditionalCookerOptions=-noxgecontroller -noxgeshadercompile" -stage -pak -compressed -package -archive -archivedirectory=Saved/Packaged
  ```
  Use the environment from plan §10 (ANDROID_HOME, NDKROOT r27c, JAVA_HOME).

## How to symbolicate a future crash
1. Right after the crash, capture one of these:
   - `adb logcat -d > crash.txt`
   - the game log: `adb pull /sdcard/Android/data/com.Treta.GTAIndia/files/UnrealGame/GTAIndia/GTAIndia/Saved/Logs/GTAIndia.log`
2. Run:
   `"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe" Plugins/BlueprintTools/Scripts/symbolicate_android.py crash.txt`
   - It uses the newest `Binaries/Android/*_Symbols_v*/**/libUnreal.so`, and warns if that's older than the APK.
   - **Keep that folder for every APK you hand out.** A new package overwrites it.
3. If the crash is on the RHI thread, put `-norhithread` in `UECommandLine.txt` (path above) and reproduce. The render-thread caller then shows up in the stack.
4. The game log also has the first lines worth reading: `Selected Device Profile`, `VulkanRHI will / OpenGL ES will be used`, and the `GL_MAX_*` limits.

## Phone test checklist
- [ ] **TECNO KI5q**, new APK, override file deleted: the log says `Selected Device Profile: [Android_PowerVR_GE8xxx]` + `VulkanRHI will be used!`. No crash at start.
- [ ] TECNO: visuals look right (shirt colours, shadows, UI, tracers, night recolour). Check `stat unit` for game/GPU ms.
- [ ] RMX3710 and Huawei still start (unchanged profiles).
- [ ] Each phone: Home → back ×5. Lock → unlock ×3. No crash, and the HUD still responds.
- [ ] Hold the move stick, press Home, release the finger, return: the player is **not** walking on their own, and the stick works on the next touch.
- [ ] Same with a finger on the look area: no camera jump on return, and look still works.
- [ ] Multi-finger stress: stick + look + sprint + fire at once, then release in random order. Nothing stays stuck.
- [ ] Full Phase 1 + raid run, plus one checkpoint restart.
