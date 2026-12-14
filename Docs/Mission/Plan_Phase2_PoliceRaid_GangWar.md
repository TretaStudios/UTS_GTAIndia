# Plan — Phase 2 "Gang War at the Adda" (police raid → escort Bhai to the van)

Manager plan, 2026-12-02. Once approved it gets copied to `Docs/Mission/Plan_Phase2_PoliceRaid_GangWar.md`, and a **Sonnet 5.5 worker session** implements it. That session uses the Ponytail skill and compiles after each package.

## Context
Mission 1 ends like this: MISSION PASSED → Bhai walks to `Bhai.Adda3F` with his guards → 60–120 s of free roam → "Raat ko..." + `DA_Atmos_Night` → `DA_Mission_GangWar`. That last one is a placeholder with a single step, `RaidStart`. Phase 2 fills it in.

What already exists and gets reused:
- **Raid cop brain:** `Gangwar/HVRaidCopAIController` (plain C++; Idle/Fight/Search; `Activate()`; `FirstShotGraceOverride`), plus `DA_RaidTuning` and `BP_Cop_Raid`.
- **Gang brain:** `Gangwar/HVGangAIController` (Follower/Guard/Escort/Down, respawn, barks via `DT_Barks_Gang`), plus `DA_GangTuning`.
- **Shared AI:** `AI/HVTargetSelectorComponent` (player 60%, ally when closer), Cover v2, and the per-NPC `AHVNPCCharacter::AimSpreadScale`.
- **Mission system:** `UHVMissionSubsystem` (steps, `OnEnterActions`, `PostEvent`, `CompleteMission` card, `FailMissionWithReason`, `FailTitles`), `UHVMissionPassedWidget`, `UHVEndScreenWidget`, and the dialogue component's `StepDialogueRows`.
- **L_Basti markers:** `Zone.Trigger` ×3, `Checkpoint` ×3, `Spawn.Police` (`zone:n`, `tier:base|report`), `Van`, `Van.Interact`, `Cover.*`.

What doesn't exist yet: `EncounterManager`, `ZoneTrigger`, `GetawayVan`, an in-place raid restart, Bhai as a fighter, and the raid steps in `DA_Mission_GangWar`.

## Decisions (Ankush, 2026-12-02)
| # | Decision |
|---|---|
| D1 | **One ally**: one of Bhai's 2 guards switches to the Follower role at raid start. The **2nd guard is disabled** (hidden, no AI). |
| D2 | **Bhai fights:** he follows the player, gives covering fire and defends himself with his pistol. **Bhai and the ally have low accuracy.** The player **escorts Bhai to the van**. |
| D3 | **Bhai dies → mission fails** (new fail reason `BhaiDied`) → end screen → checkpoint button. |
| D4 | **Restart, by default: any fail (player or Bhai dies) → in-place restart of the whole raid from the adda 3F.** There's no level reload. A dev-menu / tuning toggle switches to **zone-start** restart for testing. |
| D5 | **The raid starts when the player reaches Bhai on 3F.** After the night transition the player is wherever he was. Objective: go to the adda, marker on Bhai. |
| D6 | **Raid size is flat 2/3/4** (`tier:base` markers only). Heat doesn't change the size this pass. |
| D7 | **End:** van interact → MISSION PASSED card ("GANG WAR AT THE ADDA" + stats) → end screen "slice complete" + Restart (fresh run). |
| D8 | **In this pass:** barks for the ally and Bhai. **Deferred to M9:** Bhai's intro line by heat, Zone 1 disguise grace, night point lights. |
| — | Already decided: cops target the player 60% of the time; ally ×0.5 damage and down/respawn; gun SFX/FX skipped; gang AI is plain C++; raid cops use `HVRaidCopAIController`, not `BT_Cop`. |

**Cast cap:** player + Bhai + ally + at most 4 raid cops = **7 of 8**. All Phase 1 NPCs are switched off at raid start (package A).

## Work packages (worker does them in order; compile after each)

### A. Raid world switch: `Gangwar/HVRaidDirector` (new, a World Subsystem or part of the EncounterManager)
On `Raid_Start`:
- Disable the Phase 1b police: the police spawner, every `AHVCop` / `BT_Cop` pawn, witnesses and phone booth, wander civilians, and the shopkeeper. Hide them, turn collision and AI off, and clear their timers.
- Set `UHVPoliceMemorySubsystem::bIgnorePlayer = true` so that raid kills don't climb the 1b crime ladder or dispatch backups.
  - **The worker must verify** that raid cop deaths don't call 1b `NotifyKill` / dispatch. If they do, gate that on the raid being active.
- **Guards:** pick guard[0] → Follower (gang brain, ally `bCanBeDowned`, `FollowerDamageScale`). Guard[1] → disabled.
- **Bhai:** see package B.
- Tunables go in a new `UHVRaidEncounterTuning` data asset (`DA_RaidEncounter`, on `BP_HVGameMode`), category `Hafta|Raid|...`.

### B. Bhai as a raid fighter
- At raid start, un-possess Bhai's story controller and possess him with `AHVGangAIController`.
  - Append a UPROPERTY `bRaidEscortee` (or an append-only enum value). It makes the **Boss follow the player and fight like a follower**, but with his own numbers.
  - Bhai is **never downed**: `bCanBeDowned` is false. `OnDied` → `FailMissionWithReason("BhaiDied")`.
- Tunables (`DA_RaidEncounter`):
  - `BhaiRaidHealth` 200
  - `GangRaidSpreadScale` 2.0, applied to Bhai's and the ally's `AimSpreadScale`
  - `BhaiDamageScale` 0.5
  - `BhaiFollowDistance`
- **Cops target Bhai less:** append `BossTargetWeight` (0.5) to `FHVTargetingTuning`, read by `HVTargetSelectorComponent`.
- The Bhai-war grudge stays as it is: shooting Bhai still turns the gang on you and fails the run.

### C. Encounter: `Gangwar/HVEncounterManager`, `Gangwar/HVZoneTrigger`
- **`AHVZoneTrigger`:** a box actor with `ZoneIndex`. The player overlapping it → `ActivateZone(n)`. Pushing early is allowed.
- **Zone 1** activates on `Raid_Start`, so cops are already on the street when you come down.
- **`AHVEncounterManager`** (placed in L_Basti):
  - It reads the `Spawn.Police` markers by `zone:` with `tier:base` (flat 2/3/4) and spawns `RaidCopClass` (`BP_Cop_Raid`), then calls `Activate()`.
  - **Max alive cops** is `MaxAliveCops` 4. Extra cops queue and spawn when one dies.
  - **Zone cleared** → HUD toast (asset text) + the ally's "zone clear" bark.
  - Delegates: `OnZoneActivated`, `OnZoneCleared`, `OnEncounterComplete`.
  - Stats: cops down and elapsed time, used by the end card.
- Mobile: spawn on activation only, and destroy dead cops after their ragdoll lifespan.

### D. Fail and in-place restart
- **`ERaidRestartMode { RaidStart, ZoneStart }`** (append-only): default `RaidStart`, with a dev-menu cycle.
- **Hook into the end screen:**
  - `UHVMissionSubsystem::RestartLevel()` first asks for a registered restart override (a delegate the encounter sets while the raid is active).
  - If it's handled, there's no level reload.
  - The button caption comes from the asset text.
- **Reset:**
  - Fade to black.
  - Destroy all raid cops and empty the queue.
  - Player:
    - **RaidStart mode:** teleport to the new `Raid.Restart` marker on 3F.
    - **ZoneStart mode:** teleport to that zone's `Checkpoint` marker.
    - Then end the ragdoll and revive: full HP, ammo ≥ 1 mag.
  - Bhai: back at `Bhai.Adda3F` (or beside the player in ZoneStart mode), full HP.
  - Ally: `ReviveNow` beside the player.
  - Mission: back to the `EscortToVan` step through a new `UHVMissionSubsystem::ResumeStep(StepId)` that clears Failed and unlocks story.
  - Re-activate the zone, then fade in.
  - Night and money stay.
- **Risk:** reviving the player after an ALS ragdoll, in place. The worker tests this first. Fallback, which needs Ankush's OK: save the mission asset id and reload the level.
- Out of scope: quitting the game during the raid still restores Mission 1's `AfterPistol` save. Noted only.

### E. Van and the end: `Gangwar/HVGetawayVan` (IHVInteractable)
- Placed at `Van.Interact`.
- `CanInteract`: zone 3 has been reached, and **Bhai is within `BhaiVanRadius` 6 m**. Otherwise the prompt text says "Bhai ko saath lao" (asset text).
- Interact → posts `Raid_VanReached` → step `RaidComplete` (`bCompletesMission`) → MISSION PASSED card.
- The card details support the format tokens `{Cops}` and `{Time}`, filled through `FText::Format` from the encounter stats. The text itself stays in the asset.
- Append a data-asset field `bShowEndScreenAfterCard`. When it's true and `NextMission` is empty, the end screen opens in Win mode, and its Restart button runs `ClearSaveAndRestart`.

### F. Barks (ally + Bhai)
- New rows in `DT_Barks_Gang` and new appended `FName` fields in `DA_GangTuning`. Bhai uses the same table, with a shared cooldown so lines don't overlap.
- Triggers: zone cleared, the ally reloading, cop down, reinforcements arriving, Bhai hit (cooldown), Bhai low HP (< 35%), Bhai near the van.

### G. Data / setup script: `Content/Main/Python/setup_raid_encounter.py`
- Re-runnable, tag `HVRaid`.
- **In L_Basti it places:**
  - the EncounterManager
  - 3 ZoneTriggers, one at each `Zone.Trigger` marker, sized across the road
  - the GetawayVan at `Van.Interact`
  - a `Raid.Restart` TargetPoint with an `HVMarkerPointComponent`, placed 2 m in front of `Bhai.Adda3F` (Ankush adjusts it)
- **It creates and fills:**
  - `DA_RaidEncounter`
  - the `DA_Mission_GangWar` steps: `GoToAdda` (marker Bhai; completes on `Raid_Start`) → `EscortToVan` (marker Van; completes on `Raid_VanReached`) → `RaidComplete` (`bCompletesMission`, `bShowEndScreenAfterCard`, card texts, `FailTitles.BhaiDied`)
  - Bhai's `StepDialogueRows`: `GoToAdda` → the intro row, whose `EventTag` is `Raid_Start` (talk to Bhai on 3F = the raid starts)
  - the `DT_Barks_Gang` rows
- Texts are written only if they're empty (`FORCE_TEXTS`, as before).

### H. Dev menu: a new **Raid** tab
- Buttons: start raid now, restart mode (cycle), restart now, jump to zone 1/2/3, kill zone cops, heal/kill Bhai, unlock van.
- Info rows: zone, cops alive/queued, Bhai HP, ally state, elapsed time.

## Draft lines (Roman Hinglish, they go into the assets; Ankush approves)
| Key | Draft (English) |
|---|---|
| GoToAdda objective | Bhai ke paas adde pe jao (Go to Bhai at the adda) |
| Raid intro (Bhai, on 3F) | Police ne adda gher liya! Van tak pahunchna hai — chal, mere saath! (The police have surrounded the adda! We have to reach the van — come on, with me!) |
| EscortToVan objective | Bhai ko van tak le chalo (Take Bhai to the van) |
| Zone cleared toast | Aage badho! (Move ahead!) |
| Van prompt / blocked | Van mein baitho / Bhai ko saath lao (Get in the van / Bring Bhai along) |
| Bark: zone clear (ally) | Saaf hai, aage chalo! (All clear, keep moving!) |
| Bark: ally reloading | Goli bhar raha hoon, cover de! (Reloading, cover me!) |
| Bark: cop down | Ek gaya! (One down!) |
| Bark: reinforcements | Aur aa rahe hain! (More are coming!) |
| Bark: Bhai hit | Arre, mujhe lagi! Dhyan rakh! (Hey, I'm hit! Watch out!) |
| Bark: Bhai low HP | Jaldi kar, zyada der nahi tikunga! (Hurry, I won't last much longer!) |
| Bark: Bhai near van | Van aa gayi, chal baith! (Here's the van, get in!) |
| Fail title BhaiDied | BHAI MARA GAYA (BHAI IS DEAD) |
| Restart caption | Adde se dobara (Again from the adda) |
| Card title / details | GANG WAR AT THE ADDA / Police giraye: {Cops} / Waqt: {Time} (Police taken down: {Cops} / Time: {Time}) |
| End screen title | KAHANI JAARI HAI... (THE STORY CONTINUES...) |

## Risks
1. **In-place player revive after the ALS ragdoll** (D). Test it first and fall back if needed.
2. **1b police leaking into the raid:** raid kills climbing the crime ladder, or `BT_Cop` waking up (A). Gate it and verify it.
3. **Bhai's controller swap** (B): the story controller may also own his route component or dialogue. Restoring it isn't needed, because the mission ends.
4. **Phone perf:** 7 ALS characters at night. Earlier measurement: 12 NPCs gave 15–18 fps. Keep the 6-NPC test (`stat unit`). If it fails, `MaxAliveCops` goes 4 → 3 (it's tunable).
5. **The 3F stairs during a fight:** cops shouldn't path up into the adda. Zone 1 spawn markers are on the road. Check the NavMesh.
6. **Untested stack:** Cover v2, guns and the M5 gaps were never formally passed, so bugs will compound. Test checklist step 1 re-checks the basics.

## Rules for the worker
- Plan §0 applies:
  - tunables are `UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hafta|Raid|…")`
  - enums and UPROPERTYs are append-only
  - no Hinglish in C++
  - plain C++ gang AI
  - teaching comments with BP equivalents
  - full build with the editor closed for header changes
  - Python for assets
  - never save `BT_Cop`
  - **no commits**
- Code goes in `Source/GTAIndia/Main/Gangwar/` (plus small edits to `Core/HVMissionSubsystem`, `Core/HVMissionTypes.h`, `AI/HVTargetSelectorComponent`, `Gangwar/HVGangAIController`, `Gangwar/HVGangTuning.h`, `UI/HVEndScreenWidget`).
- When it's done, write `Docs/Mission/Handover_Phase2_Raid.md` with the files, deviations, editor steps and the checklist below.

## Verification (in-engine checklist)
1. **Chain → night → objective:** "Bhai ke paas adde pe jao", with the marker on Bhai on 3F. Talk to Bhai → intro line → the raid starts.
2. **Phase 1 NPCs and the second guard are gone.** One guard follows you. Bhai follows and shoots, and misses noticeably more than you.
3. **Zone 1:** 2 cops are on the road. Zone 2: 3 cops. Zone 3: 4 cops. Never more than 4 alive at once; extras arrive as reinforcements.
4. **Cops spread their fire:** the player most, Bhai less. The ally goes down and respawns. Bhai never goes down.
5. **Bhai dies** → BHAI MARA GAYA → "Adde se dobara" → you, Bhai and the ally are back on 3F. Cops reset, night stays, there's no level reload.
6. **The player dies** → the same restart (default). The dev menu Raid tab switches to ZoneStart → you respawn at that zone's checkpoint.
7. **Van:** without Bhai close, the prompt says "Bhai ko saath lao". With Bhai close → MISSION PASSED card with the cop count and time → end screen → Restart runs a fresh game.
8. **Barks** show as subtitles and don't overlap.
9. **The 1b crime ladder and wanted HUD don't react** to raid kills.
10. **Phone (RMX3710):** zone 3 fight at 30 fps, game thread < 20 ms (`stat unit`).

## After approval (manager)
1. Copy this plan to `Docs/Mission/Plan_Phase2_PoliceRaid_GangWar.md`.
2. Start the worker session ("Phase 2 raid — worker", Sonnet 5.5) with a brief pointing to that doc. Packages A→H, compile after each, handover + checklist at the end, no commits.
