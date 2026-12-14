# Handover — PlayArea v3 (250 m Dharavi-style slum blockout)

Spec: `Docs/PlayArea/Plan.md`. Layout: `Docs/PlayArea/Layout.md`. Top-down render: `Docs/PlayArea/playarea_v3_topdown.png`.

## Files
- `Content/Main/Python/build_playarea_blockout.py` — **new v3** generator.
- `Content/Main/Python/build_playarea_blockout_v2.py` — old 1 km grid generator, renamed, unchanged.
- `Content/Main/Maps/PlayArea.umap` — regenerated and saved (~4 MB). `L_Lane` untouched.
- Reused from v2: `MI_Block_*` materials (no new assets created), `AHVInstancedBlockout` (C++, unchanged), tag `HVBlockout`, `build_house()`, `lighting_and_nav()` (NavMesh bounds now 250 m, signs moved).

## Re-run
Deterministic (seed 7). It deletes only `HVBlockout`-tagged actors in PlayArea, then respawns.
- Editor closed: `UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="<path>" -unattended -nosplash -nullrhi` (~1 min).
- Editor open: Output Log Cmd → `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_playarea_blockout.py"`.
- Offline layout preview (no editor): `"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe" -I <script> --preview out.png`.
- **Size (2026-11-25, user asked for a smaller map):** 500 m → 250 m. `SCALE = 0.5` shrinks the street coordinates, `HALF`/`N`/`ORIGIN` set the raster, nav bounds are 125×125×6. Change these four to resize again. Tunables are constants at the top (`SEED`, `MARGIN`, `CULL`, `SCALE`, `HALF`) and the street lists in `define_streets()`.

## Result (this run, 250 m)
| Item | Count |
|---|---|
| Instances / HISM batches / tagged actors | 9,897 / 37 / 98 |
| Shacks | 1,956 (frontage 537 · fill 1,083 · plug 336) |
| Mix | brick 1-storey 882 (45 %) · brick 2-storey 359 (18 %) · tin 715 (37 %) |
| Roofs | flat 641 · sloped sheet 821 · tarp 494; junk on 591 (≈ 30 %) |
| Streets | 7 m 274 m · 4 m 1.4 km · 2 m 0.5 km (2 hand-made + 26 generated alleys) |
| Dressing | 34 wires · 6 lamps (7 m road) · 40 cover props (4 m gallis) · 2 autos |
| Skyline | 5 towers 45–80 m just outside the edge, no collision / no cull / no shadows |
| House | G1 gali, x -51.5…-42.5 m, y 24…33 m; PlayerStart on the first floor |
## Known limits
- The PNG is an offline render of the generated data, not an engine capture. In the editor viewport, instances beyond `CULL` (150 m) disappear when you fly high, so the map can look half-empty from far away; that is culling, not missing shacks.
- **Gaps between shacks:** only street gaps are guaranteed ≥ 1.5 m. Between neighbouring shacks gaps are 0.1–1.5 m; the plug pass fills most, but a few 0.7–1.4 m slivers can still be walkable pockets.
- Shacks are boxes (no doors cut in); a door/window is a dark slab on the street face.
- ~2k separate shack masses is lighter than before but still worth checking for Mali-G52. HISM keeps draw calls to ~40, but tris/overdraw need `stat unit` on the phone. Levers: `CULL` (15,000 cm now), fewer junk items, drop the plug pass.
- 2 m alleys are tight for the ALS camera (expect clipping) — not addressed here.
- Static lighting from the old map is stale: rebuild lighting.
- The `.umap` stores instance transforms as an array; HISM reconstructs on load.

## In-engine test checklist
1. PlayArea opens; old grid streets gone; `L_Lane` unchanged.
2. Map ≈ 250 m edge to edge (perimeter walls at ±125 m).
3. Top-down: S-road, curves, zig-zags, L/T turns and dead-end alleys visible.
4. Shacks: brick/tin mix, uneven heights, tarps + junk on roofs, nothing blocking a gali.
5. Player house on a 4 m gali (G1, y ≈ 35 m); PIE spawns inside, can walk out and along the gali.
6. NavMesh (P) green through every 2 m alley and gali (build nav first; Build → Build Paths).
7. Skyline towers visible beyond the edge, no collision.
8. PIE `stat unit` + `stat scenerendering` — note draw calls and game/GPU ms; phone test later.
9. Rebuild lighting.


