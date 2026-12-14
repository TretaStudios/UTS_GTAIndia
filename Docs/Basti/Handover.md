# Handover — L_Basti (small Dharavi-style map, Phase 1 + gang war)

Plan / layout reasoning: `Docs/Basti/Plan.md`. Screenshots: `Basti_TopDown.png`, `Basti_RoadFromAdda.png`, `Basti_GaliG1.png`. Offline preview: `basti_preview.png`.

## Files
| File | What |
|---|---|
| `Content/Main/Maps/L_Basti.umap` | **New map**, 96 × 80 m. `L_Lane` and `PlayArea` are untouched. |
| `Content/Main/Python/basti_layout.json` | **Edit this**: footprint, streets (polyline + width), landmarks, cover rhythm, zones, markers. |
| `Content/Main/Python/build_basti.py` | Generator. It reuses `build_playarea_blockout_v3.py` (exec'd as a library; that file is not modified). It only touches actors tagged `HVBasti`. |
| `Content/Main/Python/capture_basti_shots.py` | Rebuilds nav, path-tests 10 gali/landmark probes, saves, and takes 3 screenshots. Result: `Saved/BastiCheck.txt`. |

No new art assets: engine Cube/Cylinder plus the existing `MI_Block_*` materials.

## Re-run
- **Editor closed:** `UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_basti.py" -unattended -nosplash -nullrhi` (~10 s).
- **Editor open:** Output Log → Cmd → `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/build_basti.py"`.
- **Then:** `py ".../capture_basti_shots.py"` (nav + shots), or Build → Build Paths by hand.
- **Preview only (no editor):** `"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe" -I Content/Main/Python/build_basti.py --preview Docs/Basti/basti_preview.png`
- **Different shacks:** change `seed` in the JSON. Shacks re-flow around any street or landmark you move.
- **Re-run warning:** a re-run wipes hand-placed actors **only** if they carry the `HVBasti` tag. Your own actors are kept.

## Hand-editing one building (break-out)
Generated boxes are batched per colour: clicking one selects every box of that colour, and dragging a single instance doesn't stick. To hand-edit a building, break it out (in the editor, with L_Basti open, Output Log → Cmd):

| Command | What it does |
|---|---|
| `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/basti_breakout.py" BhaiAdda` | Breaks out a landmark by its label from the JSON (its plot + 1.5 m). |
| `py ".../basti_breakout.py" 12 -20 4 MyShack` | Breaks out any spot: x, y, radius in metres, plus a name. |
| `py ".../basti_breakout.py" sel 4 MyShack` | Same, centred on the actor(s) you selected. Drop a TargetPoint on the shack first. |
| `py ".../basti_breakout.py" list` | Lists the hand-edited regions. |
| `py ".../basti_breakout.py" restore MyShack` | Deletes the hand actors, forgets the region and regenerates the map. |

- **Where they go:** normal StaticMeshActors in Outliner `Basti/Hand/<name>`, tagged `HVBastiHand` + `hand:<name>`. Move, delete or add boxes freely.
- **Surviving re-runs:** the region is stored in `basti_hand.json`. `build_basti.py` skips generated geometry centred inside it, and every other shack stays identical.
- **Packed Level Actor (2026-11-30):** PlayerHouse was hand-edited, then packed into `Content/Main/Blueprint/PackedLevel/BPP_PlayerHouse`. It's 40 boxes in 8 ISM components, so 8 draw calls. The source level is in `/Game/Main/Maps/Blockout/House/PlayerHouse`.
  - The actor is tagged `HVBastiHand` + `hand:PlayerHouse`, and its region stays in `basti_hand.json`, so re-runs skip it.
  - To edit it again: select it → right-click → **Level → Edit**, change things, then **Commit**. Rebuild paths afterwards.
- **Edit order:** finish JSON layout edits before breaking out. If you change streets or the seed, shacks re-flow and a region may then cut a different shack.
- **Cost:** about one draw call per broken-out box (the adda is 18). Use Merge Actors once a building is final.
- **Tested 2026-11-30:** BhaiAdda broken out (18 actors). After a re-run they survive, with 0 generated boxes in the region.

## Light interiors (2026-11-30, `Plan_Interiors.md`)
All of these come from `basti_layout.json`, so editing the JSON and re-running rebuilds them.

| Building | Where | Inside |
|---|---|---|
| **PlayerHouse** (`"type": "house"`) | (−40, −19), opposite the adda | Ground room + upper room, a 16-step stair along the back wall, and a balcony door facing the adda. **PlayerStart is upstairs** (`"z": 3.2` in the marker). |
| **BhaiAdda** (`"interior": true`) | — | The ground floor is one hollow room (11.6 × 8.6 m inside) with a 2 m door gap, a table and a bench. Floors above stay solid. 2 `Gang.Idle` markers. |
| **Chowki** (`"interior": true`) | — | One room with a desk. `Cop.Idle` marker. |
| **Enterable shacks** | `"enterable_chance": 0.45` | 1-storey brick/tin shacks ≥ 3.8 m whose door faces a street become hollow. Currently 8 (~5%), each with 1 crate or bed. They use a separate random seed, so other shacks don't change. |

- **Cost:** 1,211 instances, still 36 batches.
- **NavMesh:** paths start at the upstairs PlayerStart, so the stair works. The house ground floor and chowki inside are reachable.
- **Adda probe:** **13/13 nav probes OK** (re-checked 2026-11-30), including inside the adda. The old hand-broken solid adda that blocked its door has been removed.
- **Screenshots:** `Basti_PlayerStartView.png` (from the upstairs start through the balcony door to the adda) and `Basti_AddaInside.png`.
- **Signs:** they faced the wrong way (mirrored from the street). Fixed.
- **"Unable to Check Out From Revision Control" on save:** revision control is switched on in the editor but there's no repository yet. It's harmless: the save still goes through. Turn it off in Revision Control → Change Settings → None, or set up git (still an open M0 item).
- **Fix 2026-11-30:** `restore` now saves before regenerating. It used to reload the map and bring the deleted hand actors back.

## Result (this run)
- **Build size:** 1,182 instances in **36 HISM batches**, plus 55 markers, 4 signs, lights and nav.
- **Shacks:** 194 (brick 1-storey 86, brick 2-storey 37, tin 71). Roofs: flat 70, sheet 75, tarp 49; junk on 73.
- **Streets:** road 7 m × 96 m, gallis 4 m × 137 m, 3 m × 65 m, 2 m squeeze × 31 m. No dead ends.
- **Landmarks:** 3 chawls (Bhai's adda, ChawlEast, ChawlNorth), kirana, tea stall, phone booth, chowki, van.
- **Cover on the road:** 6 generated props plus 2 autos and a barricade, 8 m alternating. Kirana and tea-stall counters also count as cover.
- **Nav (auto-test):** 10/10 probes reachable from the PlayerStart, including the A1 2 m squeeze, the van and the chowki.
- **Lighting:** a movable sun (1 CSM cascade) plus a movable skylight, atmosphere, and a NavMeshBoundsVolume over the whole map. No static bake.
- **Markers:** TargetPoints tagged `HVBasti`, `HVMarker`, `<Type>`, plus `zone:n` / `tier:base|report` / `label:x`.
  - Same types as `Docs/PlayArea/v4/LevelDesign.md`, plus `Cover.Gang` / `Cover.Police`.
  - Outliner folder: `Basti/Markers/*`.

## Adapting the mission / police scripts (not done — they target L_Lane)
- **`setup_mission_lane.py`:**
  - Change `MAP_PATH` to `/Game/Main/Maps/L_Basti`.
  - Replace the fixed `origin` (300, 0, 110) offsets with marker lookups (`Marker.Bhai`, `Marker.Shopkeeper`, `Goon.Spawn`, `PlayerStart`).
  - Change its cleanup tag so it doesn't use `HVBasti`.
- **`setup_police_v2.py`:**
  - Change `MAP_PATH`.
  - Witnesses go on `Witness`, the booth on `PhoneBooth`, the police spawn and zone on `Cop.Spawn` / `Marker.Chowki`, and the patrol on `Patrol` (P1–P7, by the `label:` tag).
  - Its `origin` comes from the PlayerStart, which is (−38, −9) m here.
- **Gang war (M6):** use the `Zone.Trigger`, `Checkpoint`, `Ally.Spawn` / `Ally.Follow`, `Cover.*` and `Spawn.Police` (filter by `zone:` + `tier:`) markers, plus `Van` / `Van.Interact`.

## Known limits
- **Washed-out colours:** in the editor the `MI_Block_*` colours look pale (bright exposure), so the brick and tin contrast is weaker than in the photo. That's a blockout read only, and art replaces it later. Tweak auto-exposure or a PostProcessVolume if you want more punch.
- **Shacks are solid boxes:** doors and windows are dark slabs, and the chawls and adda have no interiors.
- **Narrow gaps:** gaps between neighbouring shacks can be 0.1–1.5 m. Most are plugged, but a few walkable slivers may exist, so check for stuck spots.
- **Camera clipping:** the 2 m squeeze may clip the ALS camera.
- **Zone triggers are markers only:** they're `TargetPoint`s, not volumes. M6 spawns the real triggers from them.
- **Text signs:** the signs are TextRender actors (4), and their facing may need a flip.
- **Editor launched:** this session opened editor windows on L_Basti to take the shots. Only run **one** editor at a time: two open editors lock the map and cause "Unable to Check Out From Revision Control" dialogs on save.
- **Running the shot script:** `capture_basti_shots.py nosave` skips saving. Add shot names (e.g. `Basti_AddaInside`) to take only those.
- **Build:** the session also did a full `GTAIndiaEditor` build (Succeeded), because the module DLL was older than the Live Coding patches.

## In-engine test checklist
1. Open `L_Basti`. It's about 96 × 80 m between the walls, close to one L_Lane arm in feel and much smaller than PlayArea. `L_Lane` opens unchanged.
2. Press **P**: the NavMesh is green along the road, G1/G2/G3 and the A1 2 m squeeze. No red holes at gali mouths.
3. PIE from the PlayerStart (west end, by Bhai's adda). Walk every loop: road → G1 → G2 → road, the G3 south loop, and the A1 squeeze. No dead ends, no stuck spots.
4. Walk the gang-war route along the road from the adda to the van (~82 m). Low cover should come every 6–10 m, alternating sides, each piece about 90–110 cm high. ALS should auto-crouch behind it later (M4).
5. In the Outliner, `Basti/Markers`: Witness ×3, PhoneBooth, Chowki, Patrol ×7, Zone.Trigger ×3, Checkpoint ×3, Spawn.Police ×12, Van, plus Cover.* are present.
6. Read check: brick and tin shacks of uneven 1–2 storeys, tarps and junk on the roofs, wires overhead, taller chawls and towers behind. Does it read as Dharavi? Say what to push (darker brick, more tarps, density).
7. PIE: run `stat unit` and `stat scenerendering`, and note the draw calls and game/GPU ms. Expected < 120 draws.
9. PIE starts **upstairs in the player house**, facing the balcony and the adda. Walk down the stair, out the door, across to the adda.
10. Walk into the adda ground floor (2 m door), the chowki, and 2–3 enterable shacks (look for door gaps on the galis). Press **P**: the NavMesh is green inside each.
8. Phone: package with `-map=/Game/Main/Maps/L_Basti` (§10 command) and check 30 fps.
