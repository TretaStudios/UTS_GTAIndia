# Handover — Mission 1 end, Bhai route, mission chain, crowd AI (2026-12-02)

Plan: `Docs/Mission/Plan_Mission1End_BhaiRoute_Chain.md` (A–F). **Build: succeeded, no new warnings.** `setup_mission_chain.py` ran headless with no errors. Nothing has been tested in the editor yet. No git commit.

## Files
**New**
- `Core/HVAtmospherePreset.h`: data asset for the sun, sky and fog look.
- `Core/HVAtmosphereSubsystem.h/.cpp`: `ApplyPreset(Preset, BlendTime)`. It drives the actors tagged `HVSky`.
- `AI/HVNPCRouteComponent.h/.cpp`: walks waypoints, then the destination, then faces the marker's forward and fires `OnRouteFinished`.
  - Stuck safety: re-paths after 8 s with no progress, and places the NPC at the destination after 90 s.
  - The route component is added at runtime if the NPC doesn't have one.
- `UI/HVMissionPassedWidget.h/.cpp`: the black card, built in C++. It has a heading, a title and detail lines, and fades in, holds and fades out on Slate time.
  - Fires `OnFullyBlack` and `OnFinished`. It's also used for the "Raat ko..." transition.
- `Content/Main/Python/setup_mission_chain.py`

**Edited**
- `Core/HVMissionTypes.h`: new `EHVMissionActionType` (MoveNPC / EscortNPC / PostEvent, append-only) and `FHVMissionAction`.
  - Fields appended to the step: `bRequiresClean`, `WantedObjectiveText`, `bCompletesMission`, `OnEnterActions`.
  - Fields appended to the data asset: `MissionTitle`, `PassedHeading`, `PassedDetails`, `CardFadeIn/Hold/FadeOut`, `NextMission`, `NextMissionDelay` (60–120), `TransitionText`, `NightPreset`, `TransitionTimes` (1 / 3 / 1.5 s), `StartBannerTitle`, `StartBannerSeconds`.
- `Core/HVMissionSubsystem.*`:
  - Clean gate: listens to `OnWantedStateChanged`, and adds `IsPlayerClean`, `IsStepBlockedByWanted`, `IsActorBlockedByWanted` and `OnWantedBlockChanged`.
  - `GetObjectiveText()` returns the wanted text while blocked, and nothing after MISSION PASSED.
  - `CompleteMission`, card handling, story lock and step actions.
  - Chain: wait timer → transition → `StartMission(Next, bChained=true)`, which keeps the money → start banner.
  - `SkipNextMissionWait` and `StartNextMissionNow`, plus the delegates `OnMissionPassed`, `OnMissionPassedClosed` and `OnMissionStarted`.
- `Core/HVPlayerController.*`:
  - `SetStoryLock`: ignores move and look, sets the character flag, hides the touch HUD (and restores it afterwards), and closes the weapon wheel.
  - `MissionPassedClass` / `GetMissionPassedWidget`; the card is at Z 40. The wheel won't open while locked.
- `Player/HVPlayerCharacter.*`: `SetStoryLocked` / `IsStoryLocked`.
  - While locked, these return early: move, look, jump, sprint, stance, aim, punch and the weapons (`CanUseWeapons`).
  - Locking releases aim, fire and sprint.
- `Player/HVInteractionComponent.cpp`: no focus and no new interaction while locked. Dialogue can still advance.
- `Phase1/HVDialogueComponent.cpp`: refuses while `IsActorBlockedByWanted(owner)`.
- `Phase1/HVMissionMarker.*`: hidden while the step is blocked. It comes back on `OnWantedBlockChanged`.
- `Phase1/HVMissionDevMenu.cpp`: new **Chain** section with Mission, Next-in, Clean gate, **Complete**, **Skip wait** and **Start next**.
- `AI/HVNPCAIController.*`: constructor takes the ObjectInitializer and swaps in `UCrowdFollowingComponent`. Settings are applied in `OnPossess`.
  - New `Hafta|NPC|Crowd` tunables: `bUseCrowdAvoidance`, `AvoidanceQuality` (Medium), `SeparationWeight` 2, `AvoidanceGroup` 0, `GuardAvoidanceGroup` 1, `GroupsToIgnoreMask`, `bBossIgnoresGuards`.
  - Guards go into group 1. The Boss ignores group 1.
- Constructors that now pass the ObjectInitializer through (signature only, no logic change): `Gangwar/HVGangAIController`, `Gangwar/HVRaidCopAIController`, `Police/HVCopAIController`.
- `Gangwar/HVGangAIController.*`:
  - `Escort` is appended to `EHVGangState`. New `BeginEscort`, `SetPost`, `IsEscorting`, `GetPostLocation`.
  - Escort works by slot: staggered start, slot behind and beside the leader, never inside the lane.
  - When the leader's route ends, each guard picks a fit point (12 tries; ≥ 1.2 m apart; outside the doorway cone; same floor; fallback is the nearest navmesh point). That point becomes the new post.
  - A fight pauses the escort, which then resumes.
- `Gangwar/HVGangTuning.h`: new **Escort** section (slot distance/side, stagger, lane half-width, run distance, acceptance, fit radius/spacing/tries, doorway angle, height tolerance).

**Assets (made by the script)**
- `DA_MissionPhase1`:
  - `ReturnToBhai` gets `bRequiresClean` and the wanted text.
  - `WaitForNight` gets `bCompletesMission` and two actions, both run after the card: MoveNPC `Bhai` → `Bhai.Adda3F`, then EscortNPC `Bhai`.
  - Card texts are set, `NextMission` = `DA_Mission_GangWar`, `NightPreset` = `DA_Atmos_Night`.
- `DA_Mission_GangWar` (new): one placeholder step, `RaidStart`, with an objective only. It borrows Mission 1's dialogue table.
- `DA_Atmos_Night` (new): uses the C++ defaults. Fog is off (`bApplyFog` false).
- `L_Basti`: `Sun_520`, `SkyLight_521` and `ExponentialHeightFog` are tagged `HVSky`. Both lights are set to Movable.

## Deviations from the plan
1. **Bhai's refusal has no prompt.** While blocked, `CanInteract` is false, so the TALK prompt simply doesn't show. The HUD objective explains why. There's no separate "refused" prompt text.
2. **Crowd quality is our own enum (`EHVCrowdQuality`).** The engine's `ECrowdAvoidanceQuality` isn't a UENUM, so it can't be a UPROPERTY. Ours maps one-to-one onto it.
3. **Crowd Manager `MaxAgents` wasn't changed.** The engine default is already 20.
4. **The start banner uses the HUD toast**, for `StartBannerSeconds`. It's shown only for a chained start, when the transition card finishes.
5. **Escort slot side** is `max(SlotSide × (1 + Index/2), LaneHalfWidth + 40)`. Instead of moving a slot sideways after the fact, it's never placed in Bhai's lane in the first place.
6. **The night preset comes from the mission that just ended** (Mission 1's `NightPreset`). It's applied instantly while the screen is black.
7. `TransitionTimes` (fade in / hold / fade out) is one extra field, for the black screen between missions.

## Draft lines for your approval (they live in the assets, edit them there)
| Where | Draft |
|---|---|
| `ReturnToBhai` → WantedObjectiveText | Pehle police se peecha chhudao |
| DA_MissionPhase1 → MissionTitle | HAFTA VASOOLI |
| PassedHeading (both missions) | MISSION PASSED |
| PassedDetails | Hafta: ₹2000 / Mila: Pistol |
| TransitionText | Raat ko... |
| DA_Mission_GangWar → MissionTitle / StartBannerTitle | GANG WAR AT THE ADDA |
| DA_Mission_GangWar → RaidStart objective | Adde ko bachao |

Re-running the script doesn't overwrite texts you've changed (unless `FORCE_TEXTS = True`).

## Your editor steps
1. **In L_Basti, on the new adda:**
   - Place a **TargetPoint** where Bhai stands on the 3rd floor.
   - Add an **HVMarkerPointComponent** to it with TargetId `Bhai.Adda3F`. Set the component's Z offset to about 0 so it sits on the floor (the default is −90).
   - Rotate the TargetPoint so its forward (X) points the way Bhai should face.
2. **If the stairs are tricky**, add more TargetPoints with `Bhai.Route.1`, `Bhai.Route.2`, … (in order).
   - Then add them to `DA_MissionPhase1 → Steps → WaitForNight → On Enter Actions[0] → Waypoint Ids`.
3. **NavMesh on the stairs:** Build Paths and press **P** to check that the green covers every flight up to the 3rd floor.
   - A Packed Level Actor's meshes must have *Can Ever Affect Navigation* on.
4. **Check the Bhai placed in L_Basti** (`BP_MoneyBhai`): he needs an HVMarkerPointComponent with TargetId `Bhai`. MoveNPC and EscortNPC look him up by that TargetId.
5. **Tune `DA_Atmos_Night`** (sun colour/intensity/pitch, sky). Tick *Apply Fog* if you want the fog to change too.

## Test checklist (from the plan)
1. **Clean gate:**
   - Get a cop chasing or searching, then go back toward Bhai. The marker is hidden, the objective reads "Pehle police se peecha chhudao" and Bhai doesn't offer TALK.
   - Lose them (wanted state back to Reported): the marker comes back and Bhai talks. Dev menu Mission → Chain → *Clean gate* shows the state.
2. **Card:**
   - Bhai gives the pistol, and the black card fades in with MISSION PASSED, HAFTA VASOOLI and the details.
   - While it shows you can't move, look, shoot or jump, and the touch HUD is hidden.
   - After about 5 s it fades out and control comes back.
3. **Escort:**
   - Bhai walks to `Bhai.Adda3F`.
   - The guards start one by one, trail behind and to the side, and are never in front of him.
   - On arrival they spread out to separate spots, facing the way Bhai faces.
4. **Stuck safety:** block the stairs with a crate. After 90 s Bhai is placed at the spot (the log says "placing him at the destination").
5. **Chain:**
   - 60–120 s after the card, the screen fades to black with "Raat ko...", the night look is applied, then the GANG WAR AT THE ADDA banner shows.
   - Money is unchanged.
   - Use *Skip wait* to test it without waiting.
6. **Chain stops cleanly:** clear `NextMission` on DA_MissionPhase1. Nothing happens after the card.
7. **Crowd:**
   - Use dev menu AI → spawn 6 + wander. They slide around each other without getting stuck.
   - Re-test the Phase 1b havaldar chase and arrest (BT MoveTo now uses crowd path following).
8. **Phone:** 30 fps during the Bhai walk with 2 guards and civilians (`stat unit`).

## Risks to watch
- **Crowd + ALS can look slidey.** Untick `bUseCrowdAvoidance` on that controller BP to compare.
- **Night look:** the level had static lighting built. Now that the Sun and SkyLight are Movable, the built lighting no longer applies to them. Rebuild lighting, or check that the day look is still fine.
