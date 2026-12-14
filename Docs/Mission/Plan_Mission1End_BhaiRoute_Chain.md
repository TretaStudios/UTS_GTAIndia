# Plan — Mission 1 end, Bhai walks to the adda, mission chain, crowd AI (2026-12-02)

**Status:** APPROVED 2026-12-02 (Q1: "Reported, no cop hunting" counts as clean; the report is kept for Phase 2 heat).
**User answers (2026-12-02):**
- Wanted: Bhai blocks the hand-over while you're wanted, and the mission marker shows only when you're clean.
- Mission passed: a full-screen black card with the mission details. Player control is locked while it shows and comes back after it (GTA V).
- After the card, Bhai walks to his 3rd-floor spot as world action, not an objective, with his guards. Then a wait of 1–2 min, then night and the Mission 2 title.
- Mission 2 must start on its own from data ("Gang War at the Adda" is just the next mission asset).
- CrowdFollowingComponent on all NPC controllers.

## What exists (checked in source)
- **Missions:**
  - `UHVMissionSubsystem` holds ONE `UHVMissionDataAsset`. Steps are `{StepId, ObjectiveText, CompleteOnEvent, NextStepId, MarkerTargetId}`.
  - DA_MissionPhase1 runs: … `ReturnToBhai` → (`Mission_HaftaComplete`, gives the pistol) → `WaitForNight` (a dead end).
  - `StartMission()` **resets money to StartMoney**, which would wipe the hafta if it's reused for a chained mission.
- **Wanted:**
  - `UHVPoliceMemorySubsystem::GetWantedState()` returns None / Reported / Suspicious / Searching / Chase.
  - **A report never clears by itself.** Only the dev menu calls `ClearReport()`.
- **Markers:** the level has one `AHVMissionMarker`. It goes to the `UHVMarkerPointComponent` whose `TargetId` matches the step's `MarkerTargetId`.
- **Gang:**
  - `AHVGangAIController` has the states Idle / Follow / Fight / Guard / Hunt / Return / Down. Guards stand at `PostLocation`.
  - Bhai (GangRole Boss) has his own story controller.
- **No crowd avoidance anywhere** (no CrowdFollowing / RVO in source).

## Changes

### A. "Clean" gate for steps (3A)
- `FHVMissionStep` gets new fields, **appended at the end**:
  - `bRequiresClean` (bool)
  - `WantedObjectiveText` (FText, e.g. "Pehle police se bacho", in the asset)
- **Clean** = `WantedState` is `None` or `Reported`. No cop is suspicious, chasing or searching.
  - The report itself is **kept**: plan §1 needs it for the Phase 2 raid size and Bhai's line. See Q1.
- While a `bRequiresClean` step is current and you're not clean:
  - The marker is hidden.
  - The HUD objective shows `WantedObjectiveText`.
  - Bhai's interact is refused, with a prompt text from the data.
- The mission subsystem listens to `OnWantedStateChanged`, so there's no polling.
- Script: set `bRequiresClean` on `ReturnToBhai` in DA_MissionPhase1.

### B. Mission passed card (3B)
- `UHVMissionDataAsset` gets new fields, **appended at the end**:
  - `MissionTitle`, `PassedHeading` ("MISSION PASSED"), `PassedDetails` (lines like "Hafta: ₹2000", "Mila: Pistol")
  - `CardFadeIn` 0.5 s, `CardHold` 4 s, `CardFadeOut` 0.7 s
- `FHVMissionStep` gets a new `bCompletesMission` field, **appended at the end**. Entering such a step → `UHVMissionSubsystem::CompleteMission()`.
- `OnMissionPassed` delegate → `UHVMissionPassedWidget` (new, C++-built):
  - Full-screen black, fades in, holds, fades out.
  - The touch HUD is hidden while it shows.
- **Input lock:** `AHVPlayerController::SetStoryLock(bool)`.
  - It ignores move and look input, and a character flag blocks fire, punch, aim and jump.
  - That flag is needed because the touch widget calls the character directly.
  - Control comes back when the card ends. `OnMissionPassedClosed` fires.
- Script: set `bCompletesMission` on `WaitForNight` (it's entered right after Bhai gives the pistol).

### C. Mission chain (independent Mission 2)
- `UHVMissionDataAsset` gets new fields, **appended at the end**:
  - `NextMission` (soft ref)
  - `NextMissionDelay` (min/max, default 60–120 s, editable)
  - `TransitionText` ("Raat ko...")
  - `NightPreset` (optional, see E)
  - `StartBannerTitle` (shown when this mission starts, e.g. "GANG WAR AT THE ADDA")
- **Flow:**
  1. The card closes.
  2. Wait `NextMissionDelay`. The player plays freely, Bhai walks, and the HUD objective is empty.
  3. Fade to black.
  4. `TransitionText`, with the night preset applied while the screen is black.
  5. Fade in.
  6. `StartMission(NextMission, /*bChained*/ true)`. Money is not reset. The start banner shows for 3 s.
- Mission 2 = a new `DA_Mission_GangWar` with placeholder steps (`RaidStart` objective only). M6 fills it later.
- Any mission can name any next mission. Leaving `NextMission` empty means the chain stops.
- Dev menu Mission tab: **Skip wait**, **Complete mission now**, **Start next mission**.

### D. Step actions: Bhai walks, guards escort (4, 5)
- `FHVMissionStep` gets `OnEnterActions`, **appended at the end**: an array of `FHVMissionAction` with a `Type` enum (append-only).
  - **`MoveNPC`:** NpcId (the `TargetId` of a marker point on the NPC, e.g. "Bhai") walks to DestinationId (a marker point, e.g. "Bhai.Adda3F"), through optional waypoint ids ("Bhai.Route.1..n", for the stairs).
  - **`EscortNPC`:** LeaderId ("Bhai"). Every alive, non-hunting `GangRole Guard` escorts him and then guards the destination.
  - **`PostEvent`** (generic). Later: M6 adds `ActivateRaidCops`, `DisableGuards`, …
  - Actions run after the mission-passed card closes (option `bRunAfterCard`), so Bhai starts walking when you get control back.
- **`UHVNPCRouteComponent`** (new, `AI/`, reusable for any NPC):
  - Walks the waypoints, then the destination, with the ALS walk gait, then faces the marker's forward. Fires `OnRouteFinished`.
  - **Stuck safety:** no progress for `StuckTime` 8 s → re-path. Still stuck after `GiveUpTime` (default 90 s, 0 = off) → placed at the destination. A broken stair NavMesh never stalls the mission.
- **Guard escort** (`AHVGangAIController`, new state **`Escort` appended** to `EHVGangState`):
  - **Slots:** NavMesh-projected points 2–4 m behind and to the side of the leader. The order is staggered: each guard starts 0.5–1.5 s later, so nobody walks in front of Bhai.
  - **Bhai's lane:** a guard whose slot is within `LaneHalfWidth` 80 cm of Bhai's current path segment shifts it sideways.
  - **On arrival:** each guard picks a **fit point** around the destination:
    - NavMesh-reachable, 1.5–5 m from it
    - ≥ 1.2 m from other guards and from Bhai
    - not on the doorway line
    - up to 12 tries; fallback is the nearest reachable point
  - That point becomes his new **post** (`SetPost(Location, Rotation)`, facing the door or the leader's forward).
  - Fights still interrupt the escort, as Guard does now. After a fight he returns to the **new** post.
- Tunables live in `DA_GangTuning` → Escort: slot distances, stagger, lane width, fit radius/spacing/tries.

### E. Night preset (part of C, minimal)
- `UHVAtmospherePreset` data asset holds the directional light colour/intensity/pitch, the skylight intensity/tint and the fog colour/density.
- `UHVAtmosphereSubsystem::ApplyPreset(Preset, BlendTime)` finds the level's directional light and skylight by the tag `HVSky` and blends them. It's mobile-safe: no new lights, no shadows.
- `DA_Atmos_Night` is made by the script. You tune it in the editor.

### F. Crowd avoidance on all NPC controllers (6)
- `AHVNPCAIController` constructor: `ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>("PathFollowingComponent")`.
  - Every child gets it: gang, raid cop, Phase 1b cop + `BT_Cop`, civilians, Bhai's story controller (worker checks which class he uses).
- **Tunables** on the controller (`Hafta|NPC|Crowd`), set on possess:
  - `bUseCrowdAvoidance` (true) and `AvoidanceQuality` (Medium, cheap on mobile)
  - `SeparationWeight`
  - `AvoidanceGroup` / `GroupsToIgnore`
- **Priority:** Bhai ignores the guards' group, so the guards steer around him and he never steers around them.
- The player isn't a crowd agent. NPCs avoid him only through the normal capsule push. See risks.
- Project Settings → Crowd Manager `MaxAgents` 20, enough for the 8-character cap plus civilians.

## Files
- **Edit:**
  - `Core/HVMissionTypes.h` (appended fields + `FHVMissionAction`), `Core/HVMissionSubsystem.*` (clean gate, complete, chain, actions)
  - `Core/HVPlayerController.*` (story lock), `Player/HVPlayerCharacter.*` (input-lock flag)
  - `Phase1/HVMissionMarker.*` (hide while not clean), Bhai's interact (`HVDialogueComponent` / `CanInteract`)
  - `UI/HVHUDWidget.*` (wanted objective, banner), `Phase1/HVMissionDevMenu.cpp`
  - `AI/HVNPCAIController.*` (crowd), `Gangwar/HVGangAIController.*` (Escort, `SetPost`), `Gangwar/HVGangTuning.h`
- **New:**
  - `UI/HVMissionPassedWidget.*`, `AI/HVNPCRouteComponent.*`
  - `Core/HVAtmospherePreset.h`, `Core/HVAtmosphereSubsystem.*`
  - `Content/Main/Python/setup_mission_chain.py`: DA fields, `DA_Mission_GangWar`, `DA_Atmos_Night`, the step actions, and the `HVSky` tag on L_Basti's lights
- **Not touched:** `Police/*` logic (the cop controller only inherits the crowd component), BT_Cop, the raid-cop brain, the M5 down/respawn code.
- Header changes, so a full build is needed (editor closed).

## Your editor steps (after the build)
1. On your new adda: place a TargetPoint (+ `HVMarkerPointComponent`, TargetId `Bhai.Adda3F`) where Bhai stands on the 3rd floor. If the stairs are tricky, add `Bhai.Route.1..n` waypoints.
2. Make sure the NavMesh covers the stairs: Build Paths and check with the green P view.

## Risks
- **Crowd + ALS:** crowd steering drives velocity directly. ALS rotation modes can look slidey. Mitigation: `bUseCrowdAvoidance` per controller, so any one type can be switched back.
- **Crowd + Phase 1b cops:** the BT MoveTo still works (same path-following API), but a re-test of chase/arrest is needed.
- **The player isn't avoided by the crowd:** NPCs may brush into you in tight doorways. Acceptable for now.
- **Stairs NavMesh in the PLA adda:** this is the #1 failure point. Covered by the stuck safety (`GiveUpTime`).
- **Report never clears:** with the "Reported is clean" rule there's no soft-lock. See Q1.
- **Perf:** crowd costs about 0.1 ms with ≤ 10 agents. The escort fit-point search runs once per guard on arrival.

## Test checklist
1. Get a cop chasing or searching, then go back toward Bhai: the marker is hidden, the objective says lose the police, and Bhai refuses. Lose them (Reported only): the marker comes back and Bhai talks.
2. Bhai gives the pistol: the black card fades in with MISSION PASSED, the mission name and the details. You can't move or shoot. After about 5 s it fades out and control returns.
3. Bhai walks to the 3rd-floor spot; his guards trail behind him, never in front of him or blocking him; on arrival they spread out to separate points, facing out.
4. Block the stairs with a crate: after 90 s Bhai is placed at the spot (the safety).
5. 60–120 s after the card: fade, "Raat ko...", the night look, then the "GANG WAR AT THE ADDA" banner. Money is unchanged.
6. Empty `NextMission` on DA_MissionPhase1: nothing happens after the card (the chain stops cleanly).
7. Crowd: 6 NPCs walking through each other's paths (dev menu AI wander) slide around each other without getting stuck. The Phase 1b havaldar chase and arrest still work.
8. Phone: 30 fps during the Bhai walk with 2 guards and civilians.
