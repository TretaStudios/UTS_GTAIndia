# Handover — Police Spawner (2026-11-30)

**Status:**
- C++ written, **not built yet** (the editor was open; close it, then build).
- The level script has **not run yet**: it needs the build first.
- Plan: `Plan_Spawner.md` (approved with the defaults).

## What it is
`AHVPoliceSpawner` (class `HVPoliceSpawner`) is a child of `AHVPoliceSpawnPoint`, so the dispatcher finds it like the old backup spawn marker.
You place **one** in the level. It spawns the havaldar at game start and the backups later. No havaldar has to be placed in the world.

## Details panel (category `Hafta|Police|Spawner`)
| Property | Meaning | Default |
|---|---|---|
| Havaldar Class | cop Blueprint to spawn (`BP_Cop` or a child) | empty (the script sets `BP_Cop`) |
| Patrol Route | spline route actor. **Empty = roam the NavMesh around the spawner** | empty (the script sets `HV_PatrolRoute`) |
| Spawn At Start | spawn one havaldar here when the game starts | on |
| Use For Backup | backups appear at this spawner | on |
| Backup Class | empty = same as Havaldar Class | empty |
| Backup Patrol Route | empty = same as Patrol Route | empty |
| Roam Radius | cm, when there is no route. 0 = `DA_PoliceTuning` `RoamRadius` | 0 |

## Other changes
- `HVPoliceMemorySubsystem::SpawnBackup`: a spawner decides the class and route itself. It uses only its own values, with no copy from a placed havaldar. A level with no spawner works as before: class from `DA_PoliceTuning.BackupClass`, route copied from a placed havaldar.
- `AHVCop::RoamRadiusOverride` (new): the spawner sets it. The roam code uses it when it is above 0.
- Dev menu, Police tab: **Respawn the havaldar at the spawner** (works only if he is dead or missing).
- At BeginPlay the spawner warns in the Output Log when it is not on the NavMesh.
- Editor marker: an orange arrow (a plain backup spawn point is blue).

## Steps
1. Close the editor, then build (Build.bat, `GTAIndiaEditor`).
2. Open the editor. Run `Content/Main/Python/setup_police_spawner.py`:
   - editor open: `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_police_spawner.py"` in the Output Log (Python)
   - It places `HV_PoliceSpawner` where `HV_PoliceSpawn` is, sets `BP_Cop` and `HV_PatrolRoute`, and removes the old `HV_PoliceSpawn`.
   - It warns if a havaldar is still placed. Delete that one by hand (it would double up with the spawned one).
3. Select `HV_PoliceSpawner`: move it onto the NavMesh (press **P** to see it), then **Build → Build Paths**.

## Fix after the L_Basti recording (2026-11-30)
**What the recording showed:** before the call the havaldar never patrolled; he waited at the post. He ran straight to the booth (a call = go direct, by design), then stood there for the 3 s look-around. His patrol cut the spline's bends.

**Changes:**
- **Follow the curve.** `HV_PatrolRoute` has a new **Follow Step** setting (200 cm). The cop walks a step every 2 m along the spline between your points, so he follows the bend. He waits **Wait Time** only at your own points and walks through the steps without stopping. Set it to 0 for the old straight point-to-point lines. The walk list is built once when he starts patrolling, not every tick.
- **Patrol from the start.** The spawner has a new **Patrol Before Report** setting (on). The havaldar walks his route (or roams) from game start instead of standing at the post. The same setting exists on `AHVCop` for placed cops (off by default). Crimes, calls and the dispatch flow are unchanged.
- **Your L_Basti data is fine.** `HV_PatrolRoute` has 5 points, 31 m long, all on the NavMesh. The spawner is on the NavMesh with the route assigned.

## Fix 2: answering a call along the route (2026-11-30, recording 13-56-48)
**What the recording showed:** your spline runs from the chowki down the lane to the phone booth. After the call the havaldar ran straight to the booth across the NavMesh instead of along the route.

**Change:** when a call comes in and his route passes near both him and the call, he runs **along the route** (the same curve steps as the patrol, no waiting) to the route point nearest the call. Then he goes straight to the call spot.
- Settings on `HV_PatrolRoute`: **Use For Calls Within** (800 cm). The route must pass within that distance of the cop and of the call. 0 = calls always go straight.
- If the route doesn't lead there, he goes straight as before.
- After 60 s on the route with no arrival (blocked path), he switches to straight.
- Backups spawned for a call use their (backup) route the same way.
- The 3 s look-around, the crime-spot search, and the chase when he spots you are unchanged.

## Test checklist
- [ ] A witness call with the havaldar at the chowki: he runs along the white spline to the booth, not across the open ground.
- [ ] Route **Use For Calls Within** = 0: he runs straight to the booth again.
- [ ] A call from somewhere far from the route: he runs straight (no detour along the route).
- [ ] Play: the havaldar leaves the spawner at once and walks the spline, following its bends. He stops for Wait Time only at your points.
- [ ] Ping Pong: at the last point he turns and walks back the same way.
- [ ] Route **Follow Step** = 0: straight lines between points (the old behaviour).
- [ ] Spawner **Patrol Before Report** off: he stands at the spawner until a report.
- [ ] A call: he runs straight to the booth, looks around for 3 s, runs to the crime spot and searches for 8 s, then goes back to the spline. Record about 20 s after he reaches the booth.
- [ ] Play with no placed havaldar: one appears at the spawner, with the patrol route set. He stands at the post until a report, then walks the spline.
- [ ] Clear **Patrol Route** on the spawner, then Play: after a report he roams random NavMesh spots around the spawner (set **Roam Radius** to change how far).
- [ ] Output Log: no "not on the NavMesh" or "no havaldar class" warnings.
- [ ] A witness call with no havaldar close to the booth: a backup appears at the spawner and runs to the booth. The Police tab shows "[backup]".
- [ ] A backup uses the **Backup Patrol Route**, or the same route when it is empty.
- [ ] Never more than 4 cops alive (Police tab "Cops alive").
- [ ] Kill the havaldar, then use the dev menu **Respawn the havaldar**: a new one appears.
- [ ] **Use For Backup** off: backups no longer appear here (the start havaldar still does).
- [ ] A level with a placed havaldar and no spawner (old setup) still works.
- [ ] Checkpoint restore with a report: cops start patrolling as before.
