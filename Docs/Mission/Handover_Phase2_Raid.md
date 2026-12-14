# Handover — Phase 2 "Gang War at the Adda" (police raid)

Plan: `Docs/Mission/Plan_Phase2_PoliceRaid_GangWar.md` (decisions D1–D8). Worker session, 2026-12-02. **Nothing committed.**

## Build status
- **Game target** (`GTAIndia Win64 Development`) compiles clean with these changes. It was built while the editor stayed open, so it touches no editor DLLs.
- **Editor target** (`GTAIndiaEditor`): see the status line at the end of this file. Headers changed, so the editor must be **closed** for a full Build.bat. Live Coding can't apply new UPROPERTYs or classes.
- `setup_raid_encounter.py`: see the status line at the end of this file. It needs the editor build first, because the script uses the new classes.

## Files

### New (`Source/GTAIndia/Main/Gangwar/`)
| File | What |
|---|---|
| `HVRaidEncounterTuning.h/.cpp` | Data asset `DA_RaidEncounter`: cops (cap 4, tier, reinforcement delay, corpse life), Bhai (HP 200, spread ×2, damage ×0.5, follow 3 m, low-HP fraction), van (unlock zone 3, Bhai radius 6 m), restart (mode, marker ids, fade, ammo top-up), texts. `EHVRaidRestartMode { RaidStart, ZoneStart }`. |
| `HVEncounterManager.h/.cpp` | The raid. It covers packages A (world switch), B (Bhai and ally), C (zones and cops), D (in-place restart), E (van hand-off), F (barks) and H (the dev-menu **Raid** tab). Timers only (a 0.5 s watch), no Tick. |
| `HVZoneTrigger.h/.cpp` | Box trigger (player pawn only) → `HandleZoneTriggered(ZoneIndex)`. |
| `HVGetawayVan.h/.cpp` | `IHVInteractable` door (a Pawn-type query sphere, so the interaction scan finds it). The prompt changes with Bhai's distance. |

### Edited
| File | Change |
|---|---|
| `Core/HVMissionTypes.h` | Events `Raid_VanReached` and fail reason `BhaiDied`. Mission data: `bShowEndScreenAfterCard`, `EndScreenTitle`, `EndScreenRestartText` (appended). |
| `Core/HVMissionSubsystem.h/.cpp` | `SetRestartOverride` / `ClearRestartOverride` / `HasRestartOverride`, `ResumeStep`, `OnMissionResumed`, `ReloadLevel`, `SetCardFormatArgs`. `RestartLevel()` uses the override when it's bound. `PassedDetails` are formatted with `{Cops}` / `{Time}`. |
| `UI/HVEndScreenWidget.h/.cpp` | Win mode (`ShowWin`) after the card; it hides on resume. The caption uses the restart text while an override is bound. In win mode, Restart = `ClearSaveAndRestart` (a fresh game). |
| `AI/HVTargetSelectorComponent.h/.cpp` | `BossTargetWeight` 0.5 (appended to the struct). Cops skip Bhai half the time, so the player draws most of the fire. |
| `Gangwar/HVGangAIController.h/.cpp` | `bRaidEscortee`, `FollowDistanceOverride`, `ResetForRestart()`. |
| `Gangwar/HVGangTuning.h` | Raid bark row names and the cooldowns (`RaidBarkCooldown` 4 s, `BhaiHitBarkCooldown` 12 s). |
| `Core/HVGameMode.h` | `RaidEncounterTuning` slot. |
| `Police/HVPoliceMemorySubsystem.h/.cpp` | **Not in the plan's list:** `bCrimesSuspended` gates the crime ladder, kills, dispatch, backup, threats and reports. |
| `Player/HVPlayerCharacter.h/.cpp` | **Not in the plan's list:** `ReviveAt(Location, Rotation)` stands the player up after the ALS ragdoll, without a level reload. |

### Data / scripts
- `Content/Main/Data/Barks_Gang.json`: 7 rows added (`Gang_ZoneClear`, `Gang_Reloading`, `Gang_CopDown`, `Gang_Reinforcements`, `Bhai_Hit`, `Bhai_LowHealth`, `Bhai_NearVan`).
- `Content/Main/Data/Dialogue_GangWar.json` (new): `Raid_Intro`, EventTag `Raid_Start`.
- `Content/Main/Python/setup_raid_encounter.py` (new, re-runnable, tag `HVRaid`): sets up all the assets and level actors (see its header).

## Deviations from the plan
1. **No separate RaidDirector.** The world switch lives in `AHVEncounterManager::SetupWorldForRaid`.
2. **Phase 1 NPCs are destroyed**, not hidden: pawn and controller, including all `BT_Cop` cops, witnesses, civilians, the shopkeeper and the 2nd guard. It's the cheapest option on mobile. The phone booth is hidden, with collision and tick off.
3. **Police gating:** `bIgnorePlayer`, a new `bCrimesSuspended`, `ResetCrimeLevel()` and `RecomputeWantedState()`. The flag was needed because `AHVNPCCharacter::HandleDeath` → `NotifyKill` wasn't gated, so every raid kill would have climbed the crime ladder.
4. **Bhai's "death" is the downed state under the hood.** He has `bCanBeDowned`, but no revive timer is bound for him. The plan said "never downed / OnDied". The reason: the `OnDied` path freezes the ragdoll and destroys his controller, so a restart couldn't stand the same actor up again. To the player he dies (ragdoll, BHAI MARA GAYA); he never revives on his own.
5. **The ally is re-possessed** (`GangRole` = Follower, then UnPossess + Possess) so the gang brain applies the follower down/respawn setup.
6. **Raid.Restart is a TargetPoint with the actor tag `Raid.Restart`**, not a marker component. `FindMarker` accepts either. Move it freely; the script keeps it once placed.
7. **Zone 1 starts with the raid** (cops are already on the road). Its trigger box is placed anyway and is harmless.
8. **Van with no Bhai in the level** (test maps): the van counts Bhai as close.
9. **End-screen Restart button text** has no approved draft line, so `EndScreenRestartText` is left empty (the widget default shows). Fill it in `DA_Mission_GangWar` if wanted.

## Editor steps (Ankush)
1. **Close the editor.** Then run the full build:
   ```
   "C:\Program Files\Epic Games\UE_5.6\Engine\Build\BatchFiles\Build.bat" GTAIndiaEditor Win64 Development -Project="D:\Naresh\UnrealProject\GTAIndia\GTAIndia.uproject" -WaitMutex -NoHotReload
   ```
2. Run the setup script headless, with the editor still closed. Skip this if the status line below says it already ran.
   ```
   "C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Naresh\UnrealProject\GTAIndia\GTAIndia.uproject" -run=pythonscript -script="D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_raid_encounter.py" -unattended -nosplash -nullrhi
   ```
   Look for `HVRAID done` (and no `HVRAID ERROR`).
3. Open `L_Basti`. Check **Raid/Markers**: move any cop spawn that landed inside a wall or roof, and put `Raid_Van_Interact` at the van door. Then check the **Raid** folder in the Outliner:
   - `HV_EncounterManager`
   - `HV_ZoneTrigger_1..3`: the boxes should span the road. Scale them if the road is wider than 24 m.
   - `HV_GetawayVan`: at the van door.
   - `HV_RaidRestart`: move it to where the player should stand on 3F.
4. Check `DA_RaidEncounter` (`/Game/Main/Data`). `Raid Cop Class` should be `BP_Cop_Raid`. Set `Bhai Gun Data` if BP_MoneyBhai has no gun.
5. Check `DA_Mission_GangWar`:
   - steps GoToAdda → EscortToVan → RaidComplete
   - Dialogue Table = `DT_Dialogue_GangWar`
   - Fail Titles has `BhaiDied`
   - Next Mission is empty
6. `BP_MoneyBhai` → DialogueComponent → Step Dialogue Rows should contain `GoToAdda → Raid_Intro`.
7. Rebuild the NavMesh on L_Basti if cops get stuck. Zone 1 spawns are on the road, and cops shouldn't path up to 3F.
8. **Do not open BT_Cop.** Nothing here needs it.

## In-engine test checklist
**Test first (riskiest):** the player's ALS ragdoll revive.
- Raid tab → Start, then die to cops.
- Press **Adde se dobara**.
- You should stand up on 3F with full HP, the camera and controls should work, and the gun should fire.
- If the body stays limp or the capsule floats, report it before testing the rest. The fallback is a level reload (`Mission->ReloadLevel()`), which needs a decision.

1. **Chain → night → objective:** "Bhai ke paas adde pe jao", with the marker on Bhai on 3F. Talk to Bhai → intro line → the raid starts.
2. **Phase 1 NPCs and the second guard are gone.** One guard follows you. Bhai follows and shoots, and misses noticeably more than you.
3. **Zone 1:** 2 cops on the road. Zone 2: 3. Zone 3: 4. Never more than 4 alive at once; extras arrive as reinforcements (dev tab: "Cops alive / queued / down").
4. **Cops spread their fire:** the player most, Bhai less. The ally goes down and respawns. Bhai never goes down and revives.
5. **Bhai dies** → BHAI MARA GAYA → "Adde se dobara" → you, Bhai and the ally are back on 3F. Cops reset, night stays, no level reload.
6. **The player dies** → the same restart (default). Raid tab → Restart mode = ZoneStart → you respawn at that zone's checkpoint.
7. **Van:** without Bhai close, the prompt says "Bhai ko saath lao". With Bhai close → MISSION PASSED card with the cop count and time → end screen "KAHANI JAARI HAI..." → Restart runs a fresh game.
8. **Barks** show as subtitles and don't overlap (shared 4 s cooldown).
9. **The 1b crime ladder and wanted HUD don't react** to raid kills.
10. **Phone (RMX3710):** zone 3 fight at 30 fps, game thread < 20 ms (`stat unit`).

**Raid dev tab:** state (zone, cops, Bhai HP, ally state, time), Start, Restart mode, Restart now, Jump to zone 1/2/3, Unlock van, Kill cops, Heal Bhai, Kill Bhai.

## Phone perf notes
- **Cast during the raid:** player + Bhai + 1 ally + ≤ 4 cops = **7 ALS characters** (the cap is 8). Every Phase 1 NPC is destroyed at the raid start, not hidden, so none of them tick.
- **Encounter cost:** a 0.5 s timer, plus marker scans only at the raid start and on a restart. Dead cops are removed after `DeadCopLifeSeconds` (8 s).
- **If zone 3 drops below 30 fps:** lower `DA_RaidEncounter → Max Alive Cops` from 4 to 3. Zone 3's 4th cop then becomes a reinforcement.
- **Not measured on device yet.** Fill in the `stat unit` / `stat anim` numbers here after the phone run.

## Known gaps / follow-ups
- Talking to Bhai during the escort: his DialogueComponent has no row for EscortToVan, and `Bhai_Idle` isn't in `DT_Dialogue_GangWar`, so no line plays. The "talk" prompt may still show near him.
- Deferred per D8: the heat-based raid size and intro line, the disguise grace, and night point lights.
- Gun SFX / impact FX are still skipped (decision of 2026-12-01).

## Status (2026-12-02)
- Editor build: built by Ankush in Visual Studio. The Game target was also built clean (0 errors, 0 warnings).
- `setup_raid_encounter.py` ran headless: `Success - 0 error(s), 0 warning(s)`.
- `verify_raid_encounter.py` (read-only, writes `Saved/raid_verify.txt`) confirms all of the following:
  - `DA_RaidEncounter` has cop class BP_Cop_Raid and the texts, and is set on BP_HVGameMode.
  - `DA_Mission_GangWar` has its 3 steps, `DT_Dialogue_GangWar`, the card tokens, the BhaiDied title, the restart and end texts, and no next mission.
  - `DT_Barks_Gang` has 11 rows.
  - BP_MoneyBhai and the placed Bhai both have `GoToAdda → Raid_Intro`.
  - L_Basti has the manager, 3 zone triggers (index 1–3), the van door, `HV_RaidRestart` on 3F (z 7.4 m) and 20 raid markers.
- **L_Basti had lost its build_basti.py raid markers**: only PlayerStart was still tagged. The script placed them again from `basti_layout.json` in the Outliner folder **Raid/Markers**:
  - 12 `Spawn.Police` (9 base + 3 report)
  - 3 `Zone.Trigger` + 3 `Checkpoint`
  - `Van` + `Van.Interact`
  
  They sit at the layout positions, 50 cm above z = 0. **Check them against your hand-edited level**: spawns must be on open road, not inside buildings, and the van door must be beside the van mesh (if the level has one).
