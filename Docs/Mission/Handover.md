# Mission (Phase 1) — Handover

Status 2026-11-26: **User play-tested it and it passed** (including the manual DefaultSlot step and HitTime/Reach tuning). Compiles clean, assets + L_Lane set up.
Full description of the finished mission: [Phase1_Overview.md](Phase1_Overview.md).

## Files
**C++ (`Source/GTAIndia/Main/`)**
- `Combat/HVHealthComponent` — real §6.2 health (team, no friendly fire, regen 4 s / 25 per s, OnHealthChanged/OnDied). Headshot check not yet (M3).
- `Core/HVMissionTypes.h` (steps + `UHVMissionDataAsset`), `Core/HVMissionSubsystem`, `Core/HVGameMode` (+ `.cpp`, `MissionData`, starts mission in `StartPlay`), `Core/HVPlayerController` (IA_Interact/IA_Punch, creates HUD/subtitle/end widgets, `SetMissionUIMode`).
- `Phase1/HVInteractable`, `HVDialogueTypes.h`, `HVDialogueSubsystem`, `HVMissionNPC`, `HVShopkeeper`, `HVMissionDevMenu`.
- `Player/HVInteractionComponent`; `Player/HVPlayerCharacter` (+ health + interaction components, `StubPunch`, `GivePistol`, death → fail).
- `UI/HVHUDWidget`, `HVSubtitleWidget`, `HVEndScreenWidget`; `UI/HVTouchControlsWidget` (+ `PunchButton`, contextual `InteractButton`).

**Assets / scripts** (`Content/Main/Python/`): `setup_mission_assets.py`, `add_mission_touch_buttons.py` (add-only), `setup_mission_lane.py` (L_Lane only, tag `HVMission`). Data: `Content/Main/Data/Dialogue_Phase1.json`.
Created: `DT_Dialogue_Phase1`, `DA_MissionPhase1` (`/Game/Main/Data`), `IA_Interact`, `IA_Punch` (in `IMC_HV`), `BP_Bhai`, `BP_Shopkeeper` (`Blueprint/Character/NPC`). `BP_HVGameMode.MissionData` and `BP_HVPlayerController.InteractAction/PunchAction` set. All verified by reading them back (₹ and … survive the JSON import; the TMap dialogue rows read back correctly).
Plan v4 §8 has the "M7-core before M2" note.

## Editor steps
1. Open the project, open `L_Lane`. `HV_Bhai` (≈ X 550, Y 220) and `HV_Shopkeeper` (X 4650, Y −480) are placed. Nudge them to taste (Gupta should stand in front of Sharma Kirana Store). Re-running `setup_mission_lane.py` resets them.
2. Check `L_Lane` World Settings → GameMode Override is **None** or `BP_HVGameMode` (otherwise the mission won't start; the log says "no MissionData").
3. Open `WBP_HVTouchControls`: `PunchButton` and `InteractButton` were added at bottom-right (left of Crouch/Aim). Move as you like.
4. Optional: if ₹ shows as a box in the HUD, set `HUDClass`-level `MoneyPrefix` to `Rs ` (UHVHUDWidget default property).

## Controls
Interact: **F** / gamepad bottom (also advances dialogue). Punch (stub): **left mouse** / gamepad right. (E/Q/G are your appearance debug keys.) Touch: TALK button appears only near an NPC; PUNCH always. Tap anywhere to advance a line.

## In-engine test checklist (PIE in L_Lane)
1. HUD: objective "Bhai se baat karo" top-centre, health bar, `₹ 300` top-right.
2. Walk to Bhai → prompt "Baat karo", TALK button appears (touch). F → 3 lines, tap to advance; movement/look locked; cursor visible on PC. Objective becomes "Kirana dukaan se hafta vasool karo".
3. Talk to Bhai again → idle bark.
4. Go to Gupta → talk → two choices. Try both (re-run PIE to try the other). After his refusal line, dialogue closes and he walks at you.
5. Punch him (LMB / PUNCH): hits only within ~1.2 m in front. 60 HP, 15 per hit → surrenders on the 3rd hit: line "Bas, bas! … ₹2000", money +2000 (₹ 2300), objective "Bhai ke paas wapas jao". He can't be punched or talked into a fight again; talking gives "Aur kya chahiye ab…".
6. Gupta hits you for 5 every 1.5 s; health regenerates 4 s after the last hit. Punching Bhai does nothing (same team).
7. Return to Bhai → 3 lines; toast "Pistol received", ALS pistol pose; objective "Raat ka intezaar karo".
8. Fail: let Gupta kill you (or Dev menu → Mission → Fail): ragdoll, "Mission Failed" + Restart → level reloads clean, mission restarts at step 1.
9. Dev menu (Home) → **Mission** tab: current step, jump step, post events, +₹500, force surrender, give pistol, fail.
10. Phone: touch buttons work, no stuck input after a dialogue, 30 fps with the HUD on.

## Melee combat (added 2026-11-25)
**Code:** `Combat/HVCombatComponent` (combo, input buffer, timed hit sphere, soft lock-on, hit-stop, stagger + shove), `Combat/HVMeleeData.h` (`UHVMeleeDataAsset`). `AHVPlayerCharacter::Punch()` replaces `StubPunch`; Gupta attacks through the same component. Dev menu **Combat** tab (hit sphere debug, hit-stop toggle, Punch).
**Assets:** `DA_Melee_Player` (AM_Attack_01 -> 02 -> 03, dmg 15/15/20), `DA_Melee_Gupta` (01, 02, dmg 5, rate 0.9) in `/Game/Main/Data`, assigned to `BP_HVPlayer` and `BP_Shopkeeper` CombatComponent. `AM_Attack_04` (charged) unused.

**MANUAL STEP (required, or no punch animation shows):** your montages use slot `DefaultSlot`, which the AnimBPs don't have. In BOTH `ABP_HVPlayer` and `ABP_HVNPC`: AnimGraph -> add a **Slot** node (name `DefaultSlot`) between the last pose node and **Output Pose** -> Compile + Save. (Gupta also needs it.)

**Tuning:** the montages have no anim notifies, so in `DA_Melee_Player` > Attacks set `HitTime` (when the punch lands), `ChainOpenTime` (when the next attack may start), `Reach`/`Radius`. Defaults are guesses. Turn on Dev menu > Combat > "Draw hit sphere" to see it.

### Combat test checklist
1. Do the manual DefaultSlot step first. Play in L_Lane.
2. Left mouse / PUNCH: the punch montage plays (no more silent punches). You can't walk while it plays.
3. Click 3 times quickly: attacks 01 -> 02 -> 03 chain; clicking too early still chains (0.3 s buffer); stop clicking and the combo restarts at 01.
4. Punch near Gupta (even slightly off-angle): you turn toward him; a hit shows a tiny freeze (hit-stop), shoves him back and staggers him (he flinches/pauses ~0.35 s).
5. Hit sphere (Dev > Combat > Draw hit sphere) lines up with where the fist is; adjust HitTime/Reach if hits land too early/late.
6. Gupta attacks you with the montage (not just damage): swing, 5 dmg, you stagger/shove; he alternates attacks 01/02.
7. Hit Gupta while he winds up: his attack is cut.
8. 3 hits still make him surrender at <= 30% (+Rs 2000), then he stops fighting and can't be hit.
9. Punching Bhai does nothing; punching during dialogue does nothing; after death you can't punch.
10. Dev > Combat shows combo index / attacking / staggered live; Hit-stop toggle works.
11. Phone: PUNCH button chains the combo; 30 fps while fighting.
## Combat polish (added 2026-11-25, round 2)
1. **Gupta goes home:** after he pays he walks back to where you placed him in the map and turns to his original facing (`AHVShopkeeper`: `bReturnHomeAfterPaying`, `HomeTolerance`, `ReturnTimeout` - if blocked 12 s he is moved home).
2. **Enemy health bar:** HUD shows name + bar under your bar for 5 s after you hit someone or someone hits you (`EnemyBarSeconds`). Name = `DisplayName` on the NPC BP ("Gupta", "Bhai").
3. **Headgear is data:** `DA_Headgear` (`/Game/Main/Data`) holds rows {Id, DisplayName, Mesh, Offset}; `BP_HVPlayer.HeadgearSet` points to it. Add a row = a new hat in the F6 / HELMET button / dev-menu cycle, no code. Old `HelmetMesh/CapMesh` props are gone; `FHVAppearance.Headgear` is now an `FName` id (police memory compares ids). Your cap/helmet offsets were copied across.
4. **Hit react per attack:** each attack row in `DA_Melee_*` has `VictimHitReact` (montage the victim plays when THAT attack lands); empty = the victim's own `HitReactMontage`. No hit-react montages exist yet: assign yours (slot must exist in the victim's AnimBP, same `DefaultSlot` step).
5. **Camera shake:** code-made, no assets. `DA_Melee_*` > Camera: `AttackShake` (swing, Light), `HitShake` (punch lands, Medium), `DamageShake` (you get hit, Heavy), each with a Scale. Only the player's camera shakes. For other shapes make a Blueprint child of a shake class and assign it.

### Polish test checklist
- [ ] Pay Gupta -> he walks back to his spot and faces his start direction; talking to him on the way still works.
- [ ] Punch Gupta: orange "Gupta" bar appears under your health bar, drops with each hit, disappears ~5 s after the fight.
- [ ] Gupta hits you: his bar shows too.
- [ ] F6 / HELMET cycles none -> Helmet -> Cap -> none. Add a third row in `DA_Headgear` (any mesh), play: it joins the cycle.
- [ ] Swing = light camera shake; landed punch = medium; being hit = heavy. Set a Scale to 0 in `DA_Melee_Player` to switch one off.
- [ ] With a montage in an attack's `VictimHitReact`, Gupta plays it when that punch lands (and stops mid-swing).
## Mission marker + Gupta facing (added 2026-11-26)
1. **Gupta faces home:** on the walk home he now uses ALS rotation mode VelocityDirection (faces where he walks); on arrival the old mode is restored and his control rotation + actor rotation are set to the placed rotation. (Before, ALS LookingDirection kept him facing the player.)
2. **ONE modular mission marker:** `Phase1/HVMissionMarker` (`AHVMissionMarker`) - put a single `BP_MissionMarker` in the level. Every step in `DA_MissionPhase1` has `MarkerTargetId` ("Bhai", "Gupta", empty = hidden). On each step change (also Dev menu > Mission > jump step) the marker finds the actor with a `UHVMarkerPointComponent` whose `TargetId` matches and jumps there; it follows him if he walks. No per-target markers.
   - `AHVMissionNPC` (Bhai, Gupta) has a built-in `MarkerPoint` component (default at his feet; move/offset it in the BP viewport) and a `MarkerTargetId` property. For any other target (shop door, van) add a `HV Marker Point Component` to that actor and set its `TargetId`, then use that id in a step.
   - Marker options: `Offset`, `bSpin`, `bBob`, `HideWhenPlayerWithin`, `SetTargetId` (BP callable), `OnMarkerShown/Hidden` events. Hides on mission fail.
   - `setup_mission_markers.py` (re-runnable) sets the ids on BP_Bhai/BP_Shopkeeper + the steps (TalkToBhai->Bhai, CollectHafta->Gupta, ReturnToBhai->Bhai), creates `/Game/Main/Blueprint/Mission/BP_MissionMarker` and places one `HV_MissionMarker` in L_Lane.
   - **Your step:** open `BP_MissionMarker` > `MarkerMesh` > set Static Mesh (pink circle) + Material, Compile, Save.
   - PlayArea: drag one `BP_MissionMarker` in; place Bhai/Gupta BPs with their `MarkerTargetId` already set; no tags needed.

### Marker / facing test checklist
- [ ] Start: marker on Bhai. Talk to him: it jumps to Gupta (only one marker exists).
- [ ] Dev menu > Mission > jump step TalkToBhai / CollectHafta / ReturnToBhai: marker goes to Bhai / Gupta / Bhai; a step with no id hides it.
- [ ] Gupta pays: ReturnToBhai step -> marker on Bhai; while he walks home it would follow him.
- [ ] After paying, Gupta walks home facing his walking direction, then turns to his original facing and stays (does not turn to you).
- [ ] Marker hides on mission fail; reappears after Restart.

## Known stubs / notes
- Punch/Gupta attacks are now real combat (see "Melee combat" below). Gupta chases in a straight line (no navmesh); no goons (his line still shouts for them).
- Steps `GangWar`/`Complete` are placeholders (English text, nothing completes them; dev menu posts `Raid_Start`). No checkpoint: Restart reloads the level.
- Step 1 objective "Bhai se baat karo" and the stub-step texts were not in the approved draft — please confirm or edit in `DA_MissionPhase1`.
- Money lives on the player pawn; the mission subsystem forwards to it. Health component is on player + mission NPCs only (not on all `AHVNPCCharacter`).
- Widgets are C++-built; convert to WBPs after you approve the look (set `HUDClass` / `SubtitleClass` / `EndScreenClass` on the controller).
- Not play-tested by me (headless only): first PIE run may need small layout tweaks.

## Suggested commit
`M7-core: Phase 1 mission flow (stub fight) working` — after your test passes.



## Mission marker: standalone, relocated only (2026-11-26)
- `AHVMissionMarker` is a plain world actor, never attached (no AttachTo* anywhere). On a step change it reads the step's `MarkerTargetId`, resolves the target, and `SetActorLocation`s to it. No id = hidden.
- **Target resolve (no hardcoded names):** a `UHVMarkerPointComponent` with `TargetId == id`; else an actor with Actor Tag == id (location + offset).
- **Tunables (Category `Hafta|Mission`):** `HeightOffset` (cm, added to Z), `bFollowTarget` (false = snap once), `UpdateInterval` (default 0.2 s). `Offset` (world vector) stays in `Hafta|Marker`.
- Follow is a looping timer, not Tick. Tick only runs for spin / bob / hide-near-player. Bob now moves the mesh, not the actor.
- `AHVMissionNPC` unchanged: its `MarkerPoint` is the NPC's own child component (fine). The marker actor is not a child.
- Files: `Phase1/HVMissionMarker.*` only. No level/asset change, so `setup_mission_lane.py` need not be re-run.

### In-engine checklist
1. Start the mission: the marker sits over Bhai.
2. Talk to Bhai: the step changes and the marker jumps to Gupta.
3. Gupta walks home: the marker follows, updating about 5 times a second. Change `UpdateInterval` on `HV_MissionMarker` and check the update rate changes.
4. Untick `bFollowTarget`: the marker snaps once and stays put.
5. On a step with an empty `MarkerTargetId` (e.g. after the mission ends or fails), the marker is hidden.
6. World Outliner: `HV_MissionMarker` is at the top level, not nested under any NPC, before and after the moves.
7. Optional: tag an actor `Van`, set a step's `MarkerTargetId` = `Van`, and the marker goes to that actor's location + `HeightOffset`.

**Update:** FollowTarget now defaults to **false**: the marker relocates once per step change (Bhai step -> Bhai, Gupta step -> Gupta) and stays put even if Gupta chases the player. Tick it on HV_MissionMarker only for a target that should be followed.

## Shopkeeper walk-home facing (added 2026-11-27)
**Cause:** the old code only called `SetDesiredRotationMode(VelocityDirection)`. ALS's *live* `RotationMode` stayed `LookingDirection`, so he kept turning to the control rotation (the player).
**Fix** (`Phase1/HVShopkeeper.*` only): on Paid -> walk home it sets the live mode with `SetRotationMode(VelocityDirection)`, `ClearFocus`, walking gait, and moves with `AAIController::MoveToLocation` (NavMesh). When he arrives he turns at `HomeTurnSpeed` deg/s to his placed rotation, then the saved rotation mode is restored.
- Dialogue open mid-walk: he stops and keeps facing the player (the dialogue component turns him); the stuck timer pauses; he resumes the path afterwards.
- No path / not home within `ReturnTimeout`: logs a warning and teleports home.
- New tunables (Category `Hafta|Shopkeeper`): `bUseNavMeshForReturn`, `ReturnAcceptanceRadius` (40, keep < `HomeTolerance`), `HomeTurnSpeed` (120).
- `NavMovementProperties.bUseAccelerationForPaths` is set in his constructor so ALS sees movement input along the path.
- **NavMesh:** a grep of both maps found no NavMeshBoundsVolume. Please check with P (green overlay) in L_Lane and PlayArea. If missing, add one over the shop area; he teleports home until then. Maps were not edited.

### In-engine checklist
1. Pay the hafta -> he turns and walks facing forward along the path, around obstacles (not looking at you).
2. At home he turns smoothly to his original facing.
3. Talk to him mid-walk: he stops facing you, dialogue works, then he resumes his path facing forward.
4. Block his path / remove the NavMesh: after `ReturnTimeout` he teleports home (Output Log warning).
5. Fight -> surrender -> return, then restart (Dev menu / restart) and do it again: it works twice in a row.
6. Toggle `bUseNavMeshForReturn` off: old straight-line walk still works.
