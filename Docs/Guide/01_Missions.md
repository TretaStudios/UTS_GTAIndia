# Missions
_GTAIndia designer guide · how missions are built, run and edited_

## Overview
A mission is one **data asset** (`UHVMissionDataAsset`). It holds a list of **steps**. Each step shows an objective and waits for an **event name**. When that event is posted, the mission moves to the step's `NextStepId`. Almost everything is editor-only work; C++ is only needed for new action types, new rewards or new trigger sources.

Assets: `Content/Main/Blueprint/Data/Gameplay/Mission/` → `DA_MissionPhase1`, `DA_Mission_GangWar`, `DA_Atmos_Night`. Game mode: `Blueprint/Data/Gamemode/BP_HVGameMode` (field `MissionData` = first mission).

## Runtime flow
```flow
GameMode StartPlay -> StartMission(MissionData) -> Restore checkpoint (if any) -> SetStep(FirstStepId)
SetStep -> Show objective + marker -> Run OnEnterActions -> Wait for CompleteOnEvent
Event posted -> Matches step? -> Go to NextStepId -> bCompletesMission? -> Passed card
Passed card -> Delay 60-120 s -> Black transition + NightPreset -> StartMission(NextMission)
| Fail (Died / Arrested / BhaiDied) jumps to step "Failed" and shows the end screen
```

## Who posts events (triggers)
| Source | How |
|---|---|
| Dialogue row | `EventTag` on a row is posted the moment the line shows |
| Shopkeeper | Surrender row posts `Hafta_Collected` |
| Encounter manager | `Raid_Start`, `Raid_VanReached` |
| Dev menu | Mission tab → Post event |

Events C++ reacts to: `Mission_AcceptHafta`, `Shop_Refused`, `Hafta_Collected` (+money), `Mission_HaftaComplete` (gives pistol), `Raid_Start`, `Raid_VanReached`.

## Step fields (FHVMissionStep)
| Field | Meaning |
|---|---|
| StepId | Unique name. NPC dialogue keys use it, renaming breaks them |
| ObjectiveText | HUD objective |
| CompleteOnEvent | Event that finishes the step |
| NextStepId | Step to go to next |
| MarkerTargetId | TargetId of a MarkerPoint (HUD marker + clean gate) |
| MissionMarkerId | TargetId for the 3D ground circle (see Watch out) |
| bRequiresClean / WantedObjectiveText | Block progress while police are onto you, show alt text |
| bCompletesMission | Entering this step passes the mission |
| OnEnterActions | MoveNPC / EscortNPC / PostEvent actions |
| BossTargetId / BossNameOverride | Show a boss health bar |

## Mission-level fields
| Field | Default | Effect |
|---|---|---|
| StartMoney | 300 | Money at mission start (chained missions keep money) |
| HaftaAmount | 2000 | Paid on `Hafta_Collected` |
| SurrenderHealthFraction | 0.3 | Shopkeeper surrender threshold |
| DialogueTable | DT_Dialogue_Phase1 | Default table for NPC talk |
| MissionTitle / PassedHeading / PassedDetails | – | Passed card text ({Cops}, {Time}) |
| NextMission / NextMissionDelay | – / 60-120 s | Chain to next mission |
| NightPreset | DA_Atmos_Night | Lighting applied on the transition |
| FailTitles | – | End-screen title per fail reason |

## Current missions
```flow
TalkToBhai -> CollectHafta -> ReturnToBhai (clean) -> WaitForNight (complete)
GoToAdda -> EscortToVan -> RaidComplete (win screen)
| Top: DA_MissionPhase1. Bottom: DA_Mission_GangWar
```

## Checkpoints
`BP_HVGameMode.CheckpointEvents` maps event → checkpoint id (`Hafta_Collected → AfterHafta`, `Mission_HaftaComplete → AfterPistol`). Respawn is at the `AHVCheckpoint` actor with the same `CheckpointId`. Saves step, money, weapons and police state.

## How to
### Change an objective or location
1. Open the mission DA → `Steps[i]`.
2. Edit `ObjectiveText`, or set `MarkerTargetId` to another MarkerPoint TargetId.
3. To move a location, move the actor that carries that TargetId in the level.

### Add a step
1. Add an entry to `Steps`; fix `NextStepId` on the step before and on the new step.
2. Pick a `CompleteOnEvent` that something really posts. Simplest: a new dialogue row with that `EventTag`.
3. On the NPC's DialogueComponent add `StepDialogueRows`: new StepId → start row.
4. Place a MarkerPoint with the target id. Set both `MarkerTargetId` and `MissionMarkerId`.

### Add a mission
1. Duplicate a mission DA, edit steps and texts.
2. Link it from the previous mission's `NextMission`, or set it as `BP_HVGameMode.MissionData`.
3. Test with the dev menu Mission tab (jump to step, post event, complete, start next).

## Watch out
> WARN: The 3D ground circle reads `MissionMarkerId`, the HUD reads `MarkerTargetId`. Current steps only fill `MarkerTargetId`, so the 3D circle may never show. Fill both.

> WARN: Save does not store which mission is active. A reload always starts DA_MissionPhase1.

> WARN: Screen markers only find MarkerPoint components, not actor tags. "Van" is only a tag.

> NOTE: `Docs/Mission/Architecture.md` and `Phase1_Overview.md` are outdated. `setup_mission_assets.py` uses old paths; re-running `setup_raid_encounter.py` wipes `BossTargetId`.
