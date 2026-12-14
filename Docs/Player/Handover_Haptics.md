# Handover — Haptics (group c, 2026-12-03)

Plan: `Docs/Plan_Improvements_2026-12-03.md` → Findings (Haptics), D6, Group (c). No commits made.

## What it does
The phone vibrates (or a gamepad rumbles) when:

| Event | Source delegate | FFE | Default Scale / MinInterval |
|---|---|---|---|
| Fire | player `InventoryComponent->OnShotFired` | `FFE_Fire` (0.08 s, linear) | 1.0 / 0.07 s |
| MeleeHitTaken | player `CombatComponent->OnHitReceived` | `FFE_MeleeHit` (0.15 s, linear) | 1.0 / 0.12 s |
| BulletHitTaken (optional) | player `HealthComponent->OnHealthChanged` (Delta < 0, not lethal) | **empty by default** | 0.8 / 0.2 s |
| Death | player `HealthComponent->OnDied` | `FFE_Death` (1.2 s, smooth ramp-down) | 1.0 / 0 |

- **Rate limiting** uses real time, so slow motion (weapon wheel) and hit-stop don't change it. Each event also plays with its own **tag**, so a new shot replaces the last buzz instead of stacking. Auto-fire gives separate pulses, not one long buzz.
- **Time:** every event ignores time dilation. Death also plays while paused.
- **BulletHitTaken** is skipped when a melee hit just vibrated, so a punch never buzzes twice.
- **Per-event Scale:** the engine has no per-play intensity for FFE assets. The component bakes Scale into a private, transient copy of the FFE, built once per event. At Scale 1 the asset is used as it is.
- **Player settings** (`UHVPlayerSettings`, saved in GameUserSettings.ini): `bVibrationEnabled` → `PC->bForceFeedbackEnabled`, and `VibrationStrength` (0..1) → `PC->ForceFeedbackScale`.
- **Android:** `[ConsoleVariables] Android.VibrationThreshold=0` in DefaultEngine.ini. The engine default of 0.3 turns strength into on/off. No UPL change, because VIBRATE is already in UE's default manifest.
- **Cost:** zero per frame. The component never ticks and is event-driven only.

## Files changed
New:
- `Source/GTAIndia/Main/Player/HVHapticsData.h`: `FHVHapticEvent` {Effect, Scale, MinInterval} and `UHVHapticsData` (Fire, MeleeHitTaken, BulletHitTaken, Death).
- `Source/GTAIndia/Main/Player/HVHapticsComponent.h/.cpp`: `UHVHapticsComponent` (`BindToPawn`, `PlayEvent`, `ApplySettings`, plus the tool helper `SetEffectCurve`). It also adds the `EHVHapticEvent` enum.
- `Content/Main/Python/setup_haptics.py`

Edited:
- `Source/GTAIndia/Main/Core/HVPlayerController.h/.cpp`:
  - new `HapticsData` (EditDefaultsOnly) and `HapticsComponent` (default subobject)
  - binds in BeginPlay and OnPossess, unbinds in the new `OnUnPossess`
  - System dev tab, "Vibration" section
- `Source/GTAIndia/Main/Core/HVPlayerSettings.h`: `bVibrationEnabled`, `VibrationStrength`, `SetVibrationEnabled`, `SetVibrationStrength` (appended).
- `Config/DefaultEngine.ini`: the `[ConsoleVariables]` section.

Not touched: `HVPlayerCharacter`, `Combat/*`, `Police/*`, other groups' files.

## Assets (made by `setup_haptics.py`)
`/Game/Main/Data/Haptics/`: `FFE_Fire`, `FFE_MeleeHit`, `FFE_Death`, `DA_Haptics`. `BP_HVPlayerController` → Hafta|Haptics → Haptics Data = `DA_Haptics`.

Re-running the script keeps existing assets and your curve edits. `--force-curves` rewrites the three curves to the defaults.

## Editor steps
1. Build with the editor closed. `setup_haptics.py` has already been run headless (see the status below).
2. Open `BP_HVPlayerController` → Class Defaults → **Hafta|Haptics → Haptics Data**. It should show `DA_Haptics`.
3. Optional tuning:
   - Open an `FFE_*` to reshape its curve. Keep `FFE_Fire` ≤ 0.1 s.
   - Open `DA_Haptics` to change Scale or MinInterval, or to give BulletHitTaken an effect (for example `FFE_MeleeHit` at Scale 0.6).
4. Package Android as usual. The CVar ships through DefaultEngine.ini. On device, `Android.VibrationThreshold` in the console should read `0`.

## In-engine test checklist
Plan verification 7–8.

**PC with a gamepad (verification 7)**
- [ ] Pistol: each shot gives a short tick. Hold auto-fire: separate ticks, not one long rumble.
- [ ] Let a melee enemy (Gupta / goon) punch you: a firmer 0.15 s rumble per hit.
- [ ] Die: a long rumble that fades out over about 1.2 s.
- [ ] Dev menu → System → Vibration → toggle **off**: fire, hits and death give no rumble. Toggle on again: back.
- [ ] Strength cycle: 0 % … 100 % in 10 % steps. Each step plays a test pulse. At 0 % there's no rumble.
- [ ] Restart PIE: the toggle and strength keep their values (GameUserSettings.ini).
- [ ] Open the weapon wheel (slow motion) and fire after closing: tick length is unchanged.

**RMX3710 (verification 8)**
- [ ] The phone vibrates on each shot. Auto-fire gives a pulse train, not a continuous buzz.
- [ ] It vibrates on each melee hit taken, and on death with a long fade.
- [ ] **Amplitude check:** set Strength to 30 %, fire a few shots, then 100 %. If they feel different, the phone has amplitude control. If they feel the same, it's an on/off-only vibrator: that's expected, so note it here. Strength 0 % or the toggle off → no vibration either way.
- [ ] `~` console → `Android.VibrationThreshold` prints `0`.
- [ ] `stat unit` while firing: no change to Game ms (the component doesn't tick).

## Build / script status
- 2026-12-03: the **Game target** and the **GTAIndiaEditor target** both compiled clean (`Result: Succeeded`).
- `setup_haptics.py` ran headless and created FFE_Fire (3 keys, 0.08 s), FFE_MeleeHit (3 keys, 0.15 s), FFE_Death (4 keys, 1.20 s) and DA_Haptics, with all three slots filled. It then set `BP_HVPlayerController.HapticsData` = DA_Haptics, compiled and saved it, and verified the setting.
- Not yet tested in PIE or on the device: that's the checklist above.
