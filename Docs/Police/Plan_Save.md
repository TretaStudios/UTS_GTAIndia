# Checkpoint + Save/Load (part of Phase 1b, user decision 2026-11-27)

Goal: arrest or death after the hafta → respawn at the **"AfterHafta" checkpoint**, not the start. Saved **to disk**, so relaunching the app continues from it.

## Classes
| File | What | BP equivalent |
|---|---|---|
| `Core/HVSaveGame.h` | `UHVSaveGame : USaveGame`. Fields: `SaveVersion`, `MapName`, `CheckpointId`, `StepId`, `Money`, `Appearance`, `bHasPistol`, `OwnedWeaponIds`, `PoliceState` (`bHasReport`, `Profile`, `Heat`), `ShopkeeperPaid`, `WitnessesDone`, `PlayerTransform`. | SaveGame Blueprint |
| `Core/HVSaveSubsystem.h/.cpp` | `UGameInstanceSubsystem` (survives the level reload). `SaveCheckpoint(Id)`, `HasCheckpoint()`, `LoadCheckpoint()` → reload level, `ClearSave()`. Slot `"HV_Checkpoint"`, user 0. **Async** write (`AsyncSaveGameToSlot`), so no hitch on the phone. | GameInstance + Save/Load Game to Slot nodes |
| `Core/HVCheckpoint.h` | `AHVCheckpoint` actor: `CheckpointId` + spawn transform (arrow). Placed outside Gupta's shop by script. | PlayerStart-like actor |
| `IHVSaveable` (interface) | `WriteSave(UHVSaveGame*)` / `ReadSave(const UHVSaveGame*)` on: mission subsystem, player, police memory, shopkeeper, witnesses, cop. Each system owns its own fields, so new systems plug in without touching the save subsystem. | Blueprint Interface |

## When it saves
- **AfterHafta** is written when **both** are true: `Hafta_Collected` was posted **and** the witness situation is settled (report filed, runner silenced, or nobody saw). This avoids saving a half-run phone call.
- While the checkpoint exists, **police memory is re-saved** whenever it changes (a new report / profile update), so an arrest never erases what the police know (RDR2 logic). Warning strikes are **not** saved (reset on respawn).
- Later steps (pistol given) update the same slot when `Mission_HaftaComplete` is posted.

## When it loads
- `AHVGameMode::StartPlay`: if a valid save exists for this map → **restore** instead of `StartMission` from step 1:
  1. mission `JumpToStep(StepId)` (no rewards re-posted), money, appearance, pistol/inventory;
  2. Gupta → `Paid` at home (new `RestorePaid()`), witnesses → done (no new report from the old crime);
  3. police memory restored; cop → Patrol if a report exists, else AtChowki;
  4. player teleported to the checkpoint transform.
- End screen **Restart** → `LoadCheckpoint()` if one exists, else full restart (today's behaviour).
- Save version mismatch or another map → ignored (fresh start), logged.

## Dev menu (Mission tab)
Info: checkpoint id / step / time. Buttons: **Save checkpoint now**, **Load checkpoint**, **Clear save + restart from step 1**.

## Risks
| Risk | Mitigation |
|---|---|
| Restore order (BeginPlay of actors vs GameMode StartPlay) | Restore runs in `StartPlay` after all actors' BeginPlay; each `ReadSave` is idempotent. |
| Old save after code changes | `SaveVersion` constant bumped on layout change → old save ignored. |
| Testing always resumes at the checkpoint | Dev menu "Clear save"; `bLoadCheckpointOnLaunch` toggle on the game mode (PIE can turn it off). |
| Mobile write path | `SaveGameToSlot` uses the app's private storage on Android (no permission). |
