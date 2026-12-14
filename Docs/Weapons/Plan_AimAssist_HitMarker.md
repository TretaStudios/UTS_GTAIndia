# Plan — M3 extra: aim assist + hit marker + red dot (2026-12-01)

**Status:** waiting for approval. No code written.
Decisions (Recap_2026-12-01): keep the centre dot, which turns **red over an enemy**; hit marker **X**, white on a hit and red on a kill; aim assist uses the plan §6.4 values (15° snap on AIM, 0.5 friction, 2°/s pull), **on for touch, off for mouse**.

## What exists (checked in source)
- **Dot:** `UHVHUDWidget` draws the white aim dot (`bShowAimDot`, `AimDotColor`). The per-weapon Crosshair Type and `UHVPlayerSettings::AimDotMode` are from the aim-dot-setting session. `RefreshWeaponUI()` runs on weapon events.
- **Weapon hit event:** `AHVWeaponBase::OnHitDelegate(Hit, bHeadshot, bAllowImpactFX)` already fires per hit.
- **Look input:** `AHVPlayerCharacter::CameraRightAction_Implementation` / `CameraUpAction_Implementation`. Touch (`HVTouchControlsWidget` / `HVTouchLookArea`) and mouse both go through these. The camera rig already scales look by profile (`GetLookSensitivityScale`).
- **Hostility:** `EHVTeam` + `GetTeamAttitudeTowards`. The m5-gaps fix adds `IsHuntingActor` (gang hunters become hostile) and `IsDowned`.

## Changes

### 1. `Player/HVAimAssistComponent` (new, created on `AHVPlayerCharacter`)
- **Scan:** a 20 Hz timer, no Tick. Candidates are `AHVCharacterBase`s that are hostile to the player (enemy team, or `IsHuntingActor(player)`), alive, not downed, and within `MaxRange` (gun range, capped at 3000 cm). The best one is chosen by the angle from the camera centre and the distance. One visibility trace, to the best candidate only.
- **Aim point:** the chest. Bone `spine_03` if present, else the actor location + `ChestHeight`.
- **Snap:** on AIM press, if the best target is inside `SnapCone` 15°, rotate the control rotation to the aim point over `SnapTime` 0.12 s. Once per press.
- **Friction:** while the crosshair is within `FrictionCone` (about 3°, scaled by distance) of an enemy, `CameraRight`/`CameraUp` input × `FrictionScale` 0.5.
- **Magnetism:** while aiming, with a target inside `MagnetCone` 6°, pull the view toward it at `MagnetRate` 2°/s.
- **On/off:** `Mode` = Auto / On / Off. Auto means on while the last look input came from touch (the touch widget flags it), off for mouse and gamepad. Stored in `UHVPlayerSettings::AimAssistMode`, next to `AimDotMode`.
- **For the HUD:** `IsCrosshairOverEnemy()`, `GetCurrentTarget()`.
- **Tunables:** `UHVAimAssistTuning` data asset `DA_AimAssist`, set on `BP_HVPlayer` → AimAssist component. Every value is `Hafta|AimAssist`.

### 2. Red dot over an enemy (`UHVHUDWidget`)
- The dot uses `AimDotEnemyColor` (red) while `IsCrosshairOverEnemy()`. This works even with aim assist off (the scan still runs; only the snap, friction and pull switch off).

### 3. Hit marker (`UHVHUDWidget`)
- The HUD binds to the equipped gun's `OnHitDelegate` (rebinds in `RefreshWeaponUI`). A hit on a damageable **hostile** character shows an X made of 4 small rotated bars, code-built.
- **Colours:** white = hit; red = kill (the victim is dead or downed right after the hit). A headshot is `HeadshotScale` 1.3× bigger.
- Shown for `HitMarkerTime` 0.25 s, then fades. No sound (SFX are skipped).
- **Tunables (`Hafta|HUD|HitMarker`):** size, thickness, gap, colours, time.
- If `WBP_HVHUD` has no `HitMarker` child, the C++ builds one (same pattern as Wanted / ArrestBar). No WBP edit needed now.

### 4. Dev menu (Player tab → Aim assist)
- Cycle: Mode (Auto / On / Off). Toggles: snap / friction / magnet.
- Info: current target + angle, and "over enemy".

## Files
- **New:** `Player/HVAimAssistComponent.*`, `Player/HVAimAssistTuning.h`, `Content/Main/Python/setup_aim_assist.py` (makes `DA_AimAssist` and assigns it on `BP_HVPlayer`).
- **Edit:** `Player/HVPlayerCharacter.*` (component + look scaling + AIM press hook), `UI/HVHUDWidget.*` (red dot + hit marker), `UI/HVTouchControlsWidget.cpp` (flag touch look), `Core/HVPlayerSettings.h` (`AimAssistMode`), `Player/HVPlayerDevMenu.cpp`.
- **Not touched:** the m5-gaps files (health, NPC, gang, raid, cover dev menu). It may *call* `IsHuntingActor` / `IsDowned` once m5-gaps lands; until then, team + `IsDead` only.

## Risks
- **The snap fights the camera rig / ALS rotation:** set the controller's control rotation only (the camera follows). Check that the GTA V aim camera doesn't overshoot.
- **2°/s magnetism is very weak:** kept per plan; tune live in `DA_AimAssist`.
- **Touch vs mouse detection:** if Auto misbehaves in PIE, use On / Off from the dev menu.

## Test checklist
1. PIE with the touch HUD: aim near a raid cop (within 15°) and press AIM. The view snaps to his chest in about 0.1 s.
2. Drag across a cop while aiming: the view slows down (friction). Off target: normal speed.
3. Hold AIM near a moving cop: a slight pull toward him.
4. Mouse look (no touch): no snap, friction or pull in Auto. Dev menu Mode = On turns them on.
5. The dot turns red over a cop or a hunting gang member, and stays white over allies and civilians.
6. Shoot a cop: white X. Kill shot: red X. Headshot: bigger X. Shooting walls or allies shows no X.
7. Phone: the snap and friction feel good on touch, and 30 fps holds.
