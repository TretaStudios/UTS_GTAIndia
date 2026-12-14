# PlayArea v4 - Step B handover (2026-11-25)

Built `/Game/Main/Maps/PlayArea` from `Content/Main/Python/playarea_layout.json` with `build_playarea_blockout.py` (v3 kept as `_v3.py`). `L_Lane` untouched. `GameDefaultMap` now = PlayArea (Config/DefaultEngine.ini); revert to `/Game/Main/Maps/L_Lane.L_Lane` for the perf map.

## Result (headless run, 0 errors)
1,081 instances in 35 HISM batches, 96 markers, 40 street segments, 26 cover props, 10 roof steps, 2 occluders, 7 skyline towers, high-rise frame (sky batch, no collision). Not visually checked in-engine (run was -nullrhi).

## Re-run
Editor closed, no build running:
`UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_playarea_blockout.py" -unattended -nosplash -nullrhi`
Or Output Log: `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_playarea_blockout.py"`. Dry count: engine python `-I` + script. Paper map: `playarea_preview_v4.py`.
Edit the JSON, re-run; only `HVBlockout` actors are replaced.

## Differences from the paper map
- B_S and B_SE are 1 storey (3.2 m) so the 3.8 m roof routes sit above neighbouring roofs (JSON storeys unchanged; generator overrides).
- Filler density clamped to >= 0.9 (JSON set to 0.9) so no walkable pockets; B_C (tiny) gets no buildings.
- Building fill uses 2.5 m scanline rows, so gaps up to ~1-2 m can remain between a block and the street edge.
- Lamps = pole + orange head only (no light actors). Awnings and 6 text signs added. No wires, no roof-only background ring.
- Nav bounds 122 x 102 x 14 m centred on the map.

## Markers
TargetPoints tagged `HVBlockout`, `HVMarker`, `<type>`, plus `Zone.n`, `Tier.base/report`, `Size.WxD` where relevant. Outliner: `Blockout/Markers/<group>/<type>`. Cover markers `Cover.Gang|Police.Z<n>` are generated from the cover list (facing = toward the player side). PlayerStart is a real PlayerStart at (10, 47.5).

## In-engine checklist (yours)
1. PlayArea opens, ~120 x 100 m; PIE spawns at the adda. 2. Minaret visible from the adda, high-rise from the chowk. 3. Bhai -> kirana ~12 s run. 4. Build Paths: nav green on spine, loops, flanks, squeeze; no pockets. 5. Loop LOS break, squeeze + R1/R2 mantle (+jump gap on R2). 6. Boundaries hold, nothing climbable out. 7. Markers present in the Outliner folders. 8. `stat unit` / `stat scenerendering`, then phone. 9. Build lighting not needed (movable); check the 12 m cull distance doesn't hide far buildings.

## Rebuild (revision 2, 2026-11-25)
Rebuilt from the approved revised JSON: 1,220 instances, 35 batches, 97 markers, 0 errors (headless, -nullrhi; not viewed in-engine). Layout numbers: raid 133 m (Z1 33 / Z2 55 / Z3 44.5), sightlines 30/32/34 m, van at (105, 27). C_cut is the only back lane. Z2 chicane vehicles + yard tanker are solid occluders (the two chicane vehicles also emit `Cover.Police.Z2` markers). Check NavMesh through the 1.6 m chicane gap.
**An UnrealEditor process was already running during the rebuild.** If PlayArea is open in it, close it without saving (or reload the level) so the stale copy doesn't overwrite this build.
