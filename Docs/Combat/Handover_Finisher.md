# Handover — Cinematic melee finisher (2026-12-04)

**Status:** the C++ compiles clean (full editor build, 0 errors / 0 warnings from these files). Assets were created headless by `setup_finisher.py`. **Not play-tested yet.**

## Fix pass 1 (2026-12-04, after the first video)
| Problem in the video | Cause | Fix |
|---|---|---|
| Kicker and victim face the wrong way, victim flies sideways | The 90° turn was baked into the **root** bone only. With root motion on, the root is pinned to its ref pose, so the turn was thrown away. | BlueprintTools `RotateSequenceYaw(Source, Target, Yaw, RootMotion)` (replaces `RotateSequenceRoot`). It turns the root's path in place and turns its children (pelvis, ik roots). It always re-turns from the originals. |
| Finisher should be the 3rd hit | The window opened after 3 hits, so the finisher was the 4th press | `RequiredPerfectHits` 3 → **2**. Any **PUNCH** press while the window is open is the finisher (`AHVPlayerCharacter::Punch`). |
| Hard to tap in time on the phone | A separate prompt/button | The **PUNCH button itself turns into FINISH** (orange, pulsing) for `PromptDuration` (1.5 s), then turns back. Tunables: `FinishPunchLabel`, `FinishPunchTint`, `FinishPunchPulseSpeed` on the touch widget. |
| Camera too close / inside the bodies | Low shots of 230–330 cm. The pull-in also hit other NPCs. | New shots: 420–500 cm away and 80–120 cm above the look-at point. The pull-in now hits only WorldStatic geometry (walls), never NPCs. |

**Facing control (fix pass 2):** each `DA_Finishers` row has `AttackerYawOffset` / `VictimYawOffset` (degrees). They turn each mesh while the finisher plays, and the root motion turns with it. For a live tweak, use dev menu Combat → Finisher → "Attacker / Victim facing offset (row 1)" (±15° per click), then "Finish nearest enemy now". Save `DA_Finishers` after PIE to keep the values. The pelvis re-turn (`setup_finisher.py`) was run on 2026-12-04 in the open editor.

## What it does (2nd clean hit opens the window; the next punch is the finisher)
1. **Trigger:** 3 *perfect* punches in a row on the **same** enemy. A punch is perfect when:
   - it is chained inside the combo window (the combo did not restart),
   - no swing in between missed,
   - the player wasn't hit or damaged in between,
   - it came less than 1.2 s after the previous hit.

   When the streak completes, a pulsing **FINISH** pill appears over the enemy for 1.5 s.
   - While the streak runs, that enemy can't drop below 1 HP from punches (`bKeepStreakTargetAlive`), so the 3rd hit opens the prompt instead of killing him.
   - If the prompt runs out, the streak resets and normal punches kill again.
2. **Start:** press **F / V / gamepad Y** (mapped only while the prompt shows; F is Interact the rest of the time) or **tap the pill**.
   - It picks a `DA_Finishers` row for the weapon in hand and tries up to 8 layout rotations to find a free floor slot, with room behind the victim.
   - Both bodies slide into place in 0.15 s, then both montages start on the same frame. Root motion moves the capsules, so the victim really flies about 3 m and stops at walls.
3. **During the finisher:**
   - The player is invulnerable, with all input locked (a separate `bFinisherLocked`, so it can't clash with the story lock).
   - All other punches and gunfire are held (`UHVFinisherSubsystem`).
   - The victim's AI is paused and he can't be damaged.
   - The touch HUD is hidden.
4. **Camera:** it blends from the SpringArm to a spawned camera actor.
   - 4 candidate shots are each tested with ~10 traces, at both the start and the end of the move, and the clearest wins.
   - The camera then makes a slow orbit and dolly around the live pelvis midpoint, pulling in like a spring arm when there's a wall.
   - At the impact: 0.3× slow-mo for 0.4 s, a Heavy shake, and a 10° FOV punch-in.
   - It blends back 0.5 s before the anim ends.
5. **Death:** at `DeathTime` the victim dies through the **normal death path**: `Kill` → ragdoll, police kill crime, encounter count.
   - **Excluded:** Gupta (`bCanBeFinished = false`), Bhai (GangRole Boss) and civilians (unless `bAllowCivilians`).

**Pistol later:** add a row with `RequiredWeapon = Pistol` and a pistol attacker/victim pair. Then call `FinisherComponent->OpenPrompt(Enemy, Pistol)` from a close-range trigger. That trigger is the only code left to write.

## Files
**New**
- `Source/GTAIndia/Main/Combat/HVFinisherData.h/.cpp`: the data asset (rows, shots, trigger, prompt, camera tunables).
- `Source/GTAIndia/Main/Combat/HVFinisherComponent.h/.cpp`: streak, prompt, layout, montages, camera, slow-mo, dev menu.
- `Source/GTAIndia/Main/Combat/HVFinisherSubsystem.h/.cpp`: the world "finisher active" flag that holds AI attacks.
- `Source/GTAIndia/Main/UI/HVFinisherPromptWidget.h/.cpp`: the C++ pulsing, tappable pill.
- `Content/Main/Python/setup_finisher.py`: re-runnable; on re-runs it keeps your tuning.
- `Plugins/BlueprintTools`: new `AnimBlueprintEditTools::RotateSequenceRoot` (editor only).

**Changed**
- `HVCharacterBase.h`: `bCanBeFinished` and `CanBeFinished()`. `HVNPCCharacter.h` adds no-Boss. `HVShopkeeper.cpp` sets the flag to false.
- `HVHealthComponent`: `MinHealthFloor` (transient; `Kill()` ignores it).
- `HVCombatComponent.cpp` `RequestAttack` and `HVWeaponBase.cpp` `FireTrigger`: hold while a finisher plays.
- `HVPlayerCharacter`:
  - adds `FinisherComponent`, `SetFinisherLocked`, `IsInputLocked` and `PressFinisher`;
  - all input checks now use `IsInputLocked()`;
  - `HVInteractionComponent` does the same.
- `HVPlayerController`:
  - runtime `IA_Finisher_Runtime` / `IMC_Finisher_Runtime` (priority 4) and `SetFinisherInputActive`;
  - the weapon wheel is blocked while locked.
- `HVTouchControlsWidget`: optional `FinishButton` (BindWidgetOptional), `PressFinisher`, `SetFinisherAvailable`, and the BP event `OnFinisherAvailabilityChanged`.

**Assets** (made by the script)
- `/Game/Main/Anims/Finisher/AS_Finisher05_Attacker` (root turned +90°) and `AS_Finisher05_Victim` (root turned −90°). Root motion is on for both. **The originals in `AnimationSequence/Player/Attack/` are untouched.**
- `/Game/Main/Anims/Finisher/AM_Finisher05_Attacker` / `AM_Finisher05_Victim`: DefaultSlot, blend 0.2 in / 0.25 and 0.2 out.
- `/Game/Main/Blueprint/Data/Gameplay/Combat/DA_Finishers`: row `DropKick05`. Measured values: attacker travel 82 cm, victim travel 307 cm, ImpactTime 1.67 s, DeathTime 3.05 s, length 3.47 s.
- DefaultSlot is present in `ABP_HVPlayer`, `ABP_HVNPC`, `ABP_HVNPC_Armed` and `ABP_HVNPC_Civ`.

**Why the copies:** the source pair faces +X (ALS faces +Y) and had root motion off, so played as-is they would face 90° sideways. The alignment comes from the bone data: the victim stands about 75 cm in front of the attacker, face to face. The kick lands about 1.7 s in, and the victim lands about 3.1 m back.

## Editor steps
None are required. `BP_HVPlayer` gets `FinisherComponent` from C++, and it loads `DA_Finishers` by default path.
- **Optional:** add a Button named `FinishButton` to `WBP_HVTouchControls`. It's not needed, because the pill itself is tappable.
- **Optional:** `DA_Finishers` → Shots / timings. Use the dev menu **Combat → Finisher** to A/B test.

## Dev menu — Combat → Finisher
FINISH prompt on nearest enemy · Finish nearest enemy now · Debug camera candidates + layout (PC) · Cinematic camera on/off · Camera shot (Auto / force one) · Perfect streak info.

## In-engine test checklist
0. After fix pass 1: compile (Development Editor), then run `setup_finisher.py` once. Check the log for `'pelvis' turned`.
1. PIE on L_Basti. Punch a goon or cop **2×** cleanly → PUNCH turns into an orange, pulsing **FINISH**, and the dev info shows `2 / 2 [PROMPT]`. Press PUNCH (tap / click / F) → the finisher plays.
2. Miss a swing, get hit, or pause and restart the combo midway → the streak resets (dev info goes back to 0).
3. Let the prompt expire (1.5 s) → it disappears, and the next punches kill normally.
4. Press F (or tap the pill) → both bodies line up face to face, the camera blends to a cinematic shot, the drop-kick plays, and the victim flies back with no 90° twist and no sliding.
5. On the kick: slow-mo, shake and zoom punch-in. Then the camera returns smoothly and the victim ragdolls on the floor.
6. During the finisher: other cops don't shoot or punch, you take no damage, and move, look and punch do nothing.
7. Near a wall: the layout rotates to free space, or the camera picks another shot. Turn on "Debug camera candidates" to see the traces.
8. Gupta (Phase 1) and Bhai never show the prompt. Gupta still surrenders.
9. Raid: a finisher kill counts for the zone (the encounter advances). The police memory gets a kill crime.
10. Gamepad: Y finishes. Touch: tapping the pill finishes. F is Interact again after the prompt closes.
11. Phone (RMX3710): `stat unit` during a finisher. Expect 30 fps; the cost is ~40 traces once and 1 sweep per frame.

**If the pair looks off:** tune `VictimDistance` (75), `VictimSideOffset`, `VictimYaw` (180) or `ImpactTime` in `DA_Finishers`. Re-running the script keeps those values.

## Known limits / notes
- **Status 2026-12-07:** the user tested it and it's "good for now". Polish is parked for later: tighter alignment and facing, camera feel, more finisher rows, impact SFX/VFX.
- With one finisher row, the same drop-kick plays every time. Add rows for variety (Weight = random pick).
- The impact has no SFX/VFX yet (gun SFX are skipped project-wide for now).
- The prompt key hint `[F]` also shows on touch. Empty `PromptKeyHint` if that bothers you.
- During this session, an inspection script I ran through Python remote execution crashed the editor once: it evaluated a **montage** with `AnimPoseExtensions`. Evaluating **sequences** is safe. No assets were affected.
- Suggested commit: `Finisher: cinematic melee finisher working` (after the test passes).
