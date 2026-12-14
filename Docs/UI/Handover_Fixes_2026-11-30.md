# Handover — four fixes from the 2026-11-30 phone test

**Status:**
- Code written, **not built yet** (the editor was open; close it, then build).
- Not play-tested.
- I couldn't watch the video (no video player here) and no device or crash log was available. The crash fixes are precautions based on reading the code, not on a stack trace.

## 1. AIM ignored with fists (punch state)
- `AHVPlayerCharacter::CanAim()` (new, BlueprintPure): true only with a gun in hand. A throwable weapon kind adds its own check here later.
- `AimAction_Implementation`: without `CanAim()`, AIM does nothing: no zoom camera, no turning with the camera, and ALS's own aim is not called either. A stuck aim is released.
- The touch **AIM** button hides when no gun is equipped, together with FIRE / RELOAD / MODE / SWAP (`HVTouchControlsWidget.cpp`).

## 2. AIM Hold / Toggle
- New `Core/HVPlayerSettings.h`: `UHVPlayerSettings::Get()->AimInputMode` (`Hold` | `Toggle`), saved on the device in `GameUserSettings.ini`.
- **Hold:** aim while pressed (as before). **Toggle:** a press starts aiming, the next press stops it, and the release is ignored.
- Works for the touch AIM button, the mouse (ALS binding) and the gamepad, because all of them reach `AimAction`.
- Toggle aim also ends when the gun is put away or you die.
- Dev menu → **Camera** tab → **Aim input (Hold / Toggle)**.
- A future Settings screen only needs a button that calls `UHVPlayerSettings::SetAimInputMode` (BlueprintCallable). The default is Hold.

## 3. "Kisi ne police ko khabar kar di!" toast
- It now shows only for **a witness's phone call, when the police were calm**. Calm means no report, crime level 0 and no cop chasing or searching.
- It no longer shows when:
  - a cop heard or saw the crime himself (the shot near the chowki in your screenshot)
  - the police already know (a report, crime level above 0, or a cop already in action)
  - a checkpoint is restored
- Code: `ReportCrime(Profile, bFromWitnessCall)` and `ShouldAnnounceReport()` in the police subsystem. Only `UHVWitnessComponent::FinishCall` passes `true`. The HUD checks `ShouldAnnounceReport()`.
- The dev menu's "report" button doesn't show the toast (it isn't a call).

## 4. Android crashes (precautions, please re-test)
**B. Crash on restart from the checkpoint.** Most likely cause: the checkpoint restore ran inside the GameMode's BeginPlay, *before* the player's own BeginPlay.
- The inventory resets itself to "fists only" in its BeginPlay and needs its mesh / anim ready to equip a gun. Restoring a gun that early touched a half-built character.
- On the phone a saved checkpoint is also applied at **launch**, while PIE skips it, which is why PIE never showed it.
- Fix: `UHVSaveSubsystem::HandleLevelStarted` now applies the save on the **next tick**, after every actor has begun play.
- Also: `AHVCopAIController::OnUnPossess` is null-safe while the world is being torn down.

**A. Crash with "Draw shot traces".** Engine debug drawing (`DrawDebugLine` / `Point` / `Cone` / `Circle` / `Sphere`) is now compiled out on Android and iOS: shot traces, the melee sphere, the cop sight cones and the witness circle.
- The dev menu rows still exist but draw nothing on the phone. The shot traces row is labelled "PC only".
- If you need traces on the phone later, I'll add a draw method that doesn't use the engine's debug lines.

**If a crash still happens:** connect the phone with USB debugging and run `adb logcat -d > crash.txt` right after it, or send the last `UE` lines. Then I can fix the real cause.

## Test checklist
- [ ] Fists equipped: AIM button not visible. The mouse right-click does nothing (no zoom, no body turn).
- [ ] Pistol equipped: AIM button visible. Hold mode: aim only while pressed.
- [ ] Dev menu (Home) → Camera → Aim input = Toggle: tap AIM = aim on, tap again = off. Fire while aimed in toggle mode works.
- [ ] Toggle mode, then switch to fists: aim ends and the button hides. Restart the game: the mode is remembered.
- [ ] Fire a shot near the chowki, with no witness call: **no** "Kisi ne police ko khabar kar di!" toast.
- [ ] Punch a civilian in front of a witness, calm police, and let him finish the call: the toast **does** show once.
- [ ] A second call or crime while police are already alert or chasing: no new toast.
- [ ] Phone: restart from a checkpoint (with and without the pistol, with and without a report) → no crash. Cold-start the app with an old checkpoint saved → no crash.
- [ ] Phone: dev menu "Draw shot traces" on and shooting → no crash (and no lines).
