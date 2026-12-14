# Plan — Police Spawner (havaldar spawned from an actor, nothing pre-placed)

**Status:** waiting for approval. No code written yet.

## Goal
- You place **one actor** in the level (`HV_PoliceSpawner`) and fill in three things in Details: the havaldar Blueprint, an optional patrol route, and a few options.
- No `HV_Havaldar` has to be placed in the world. The spawner creates him at start, and creates backups from the same actor.
- **Patrol route set:** he walks the spline points on the NavMesh. **Route empty:** he roams random NavMesh spots around the spawner.

## Hierarchy (shared as high as possible)
```
AActor
 └─ AHVPoliceSpawnPoint        (exists: a backup spawn spot, FindClosest)
     └─ AHVPoliceSpawner       (NEW: + havaldar class, route, spawn-at-start, backup overrides)
```
- The spawner **is** a spawn point, so `FindClosest` and the old `HV_PoliceSpawn` keep working with no change.
- The cop classes don't change. Only the spawner decides what spawns.

## The actor: `AHVPoliceSpawner` (Details, category `Hafta|Police|Spawner`)
| Property | What it does | Default |
|---|---|---|
| `HavaldarClass` | Blueprint to spawn (pick `BP_Cop` or your own child) | empty |
| `PatrolRoute` | `AHVPatrolRoute` actor (dropdown or eyedropper). **Empty = roam the NavMesh** | empty |
| `bSpawnAtStart` | Spawn one havaldar here at BeginPlay. He stands at this spot until a report | on |
| `bUseForBackup` | This spawner is where backups appear | on |
| `BackupClass` | Backup Blueprint. Empty = same as `HavaldarClass` | empty |
| `BackupPatrolRoute` | Route for backups. Empty = same as `PatrolRoute` | empty |
| `RoamRadius` | Roam radius when there is no route. 0 = use `DA_PoliceTuning` | 0 |

## Changes
1. **`Police/HVPoliceActors.*`**: new class `AHVPoliceSpawner` (spawns in BeginPlay with deferred spawn, so route and class are set before the cop starts). It keeps a weak pointer to its havaldar.
2. **`HVPoliceMemorySubsystem::SpawnBackup`**: if the nearest spawn point is a spawner, use its backup class and route. Otherwise use the old rule (tuning class, route copied from a placed havaldar). Old levels keep working.
3. **`AHVCop`**: reads the spawner's `RoamRadius` when it has no route.
4. **Dev menu, Police tab:** "Respawn havaldar" button (for testing), and the cop list already shows `[backup]`.
5. **`Content/Main/Python/setup_police_spawner.py`** (re-runnable): in L_Lane, put an `HV_PoliceSpawner` where `HV_PoliceSpawn` is now, set `HavaldarClass = BP_Cop` and `PatrolRoute = HV_PatrolRoute`, and remove the old `HV_PoliceSpawn`. It does not touch your own actors.
6. **Docs:** `Handover_Spawner.md` and a test checklist.

## What stays the same
- Guards stay placed in the level (`BP_Cop_GuardLathi/Pistol`). Say so if you want the spawner to place them too (see question below).
- Dispatch rule: nearest havaldar to the booth answers, else a backup spawns here, capped by `MaxCops` (4). The start havaldar counts toward the cap.
- The havaldar's behaviour, the Behavior Tree and the dispatch/investigate flow do not change.
- `DA_PoliceTuning.BackupClass` stays as a fallback for levels with no spawner.

## Risks
- The spawn spot must be on the NavMesh, or the cop can't walk. The spawner draws a green/red marker in the editor and warns in the log if it is off the NavMesh.
- If the havaldar dies, nobody respawns him by default. The next call brings a backup from the same actor. A timed respawn is possible (see question).
- Spawn at BeginPlay means a checkpoint restore, which already runs one tick later, finds him ready.

## Build
C++ change, so close the editor for the build (header changes). Then run the Python script (editor open or closed).

## Questions (defaults in bold)
1. Should the spawner also place the **guards** (a list: class, route, offset)? **No, keep them placed.**
2. If the havaldar dies, should he **respawn after a delay**? **No, a backup comes with the next call.**
