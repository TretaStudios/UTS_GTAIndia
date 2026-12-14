# PlayArea v3 — 500 m organic slum blockout

## Context
- Current `PlayArea` (1 km, axis-aligned grid streets, chawl facades) feels too big + too straight.
- Want: 500 m, Dharavi-like (ref image): dense 1–2 storey brick/tin shacks, tarp+junk roofs, gallis with L/T turns, zig-zags, curves, dead ends.
- Script: `Content/Main/Python/build_playarea_blockout.py` (v2). Reuse its materials, `AHVInstancedBlockout` HISM batching, tag `HVBlockout`, house builder, lighting/nav.

## Decisions (user)
- Size 500 m × 500 m.
- Gali mix: 2 m alleys, 4 m gallis, one 7 m road (autos/van).
- Keep player house + PlayerStart, re-placed on a 4 m gali.
- Skyline: 4–6 cheap tall boxes outside the playable edge, no collision, no shadows.
- Houses: brick 1–2 storey shacks, tin/corrugated huts, tarp + junk roofs. (No 3–4 storey pucca blocks.)
- Clear old: delete all `HVBlockout` actors in PlayArea first. L_Lane untouched.

## Approach (new v3 script, v2 kept as `build_playarea_blockout_v2.py` for reference)
1. **Street network = polylines** (metres), hand-authored list:
   - 7 m road: gentle S-curve across the map (spline points every ~5 m).
   - 4 m gallis: L-turns, T-junctions, one long zig-zag, one curved gali.
   - 2 m alleys: short dog-legs, dead ends, connectors between gallis.
   - Road surface = rotated thin boxes per segment (smooth curves). Junction patches fill gaps.
2. **Occupancy raster** (1.5 m cells, ~334²): stamp polylines with width + 0.5 m clearance → free/blocked.
3. **Shack packing**:
   - Frontage pass: walk each street edge, place shacks rotated to street tangent (3–6 m wide, 3–5 m deep, ±3° jitter, small random setbacks) → irregular frontage like the image.
   - Fill pass: remaining free cells → axis-ish shacks with random yaw jitter, sizes 3–6 m.
   - Place only if footprint cells all free → no overlaps, no blocking gallis.
   - Types (weights): brick 1-storey 40%, brick 2-storey 25%, tin hut 35%.
   - Roofs: flat slab / sloped corrugated sheet (rotated thin box) / tarp-covered; 30% get junk (sacks, drums, dish cylinder).
   - Height jitter so the skyline is uneven.
4. **Dressing** (reuse v2 set, lighter): overhead wires + kite strings, lamp posts on the 7 m road, low cover props (crates, drums, handcarts) in 4 m gallis, 1–2 autos on 7 m road.
5. **Player house**: v2 `build_house()` moved to a 4 m gali plot; PlayerStart inside (first floor).
6. **Skyline**: 4–6 boxes 40–80 m tall, ~50–100 m beyond edge.
7. Lighting + NavMesh bounds (reuse v2 `lighting_and_nav`, resized to 500 m).

## Risks
- **Nav**: 2 m alleys − capsule (~70 cm) OK but tight; corners may snag. Check nav coverage (P key). Alleys < 1.5 m forbidden.
- **Camera clipping** in 2 m alleys (ALS camera). Expect it; tune later (spring arm probe) — not in this task.
- **Perf**: ~3–5k shacks × several parts = 20–40k instances. HISM keeps draws low (~40 batches), but tris/overdraw on Mali-G52 → end-cull distance ~150 m, roof junk only near streets. Measure `stat unit` on device.
- Rotated shacks on a raster → small gaps/overlaps at curves; footprint check + 0.5 m slack handles most.
- Static lighting was built by user on the old map → needs a lighting rebuild after (user step).
- **Coordination**: BP-tool worker session may build/run headless at the same time. Run this script only when that session isn't compiling (or in the open editor via `py`).
- Art-asset rule: this generates blockout geometry only (engine shapes + existing flat MIs). No new art assets.

## Files
- New `Content/Main/Python/build_playarea_blockout.py` (v3), old saved as `..._v2.py`.
- Docs: `Docs/PlayArea/Layout.md` (street list + map sketch), `Docs/PlayArea/Handover_PlayAreaV3.md`.

## Execution
- Sonnet worker session. Run in the open editor (`py "<path>"`) or headless; save map; screenshot top-down once (visual check is top priority here).

## Verification (in-engine checklist)
1. PlayArea opens; old grid streets gone, L_Lane unchanged.
2. Map ~500 m across (measure edge to edge).
3. Top-down: curves, zig-zag, L/T turns, dead ends visible.
4. Shacks: brick/tin mix, uneven heights, tarps + junk on roofs, no overlaps into gallis.
5. Player house on a 4 m gali; PIE spawns inside, can walk out.
6. NavMesh (P) green through all 2 m alleys + gallis.
7. Skyline towers visible on edges, no collision.
8. PIE `stat unit` + `stat scenerendering` draws noted; phone test later.
9. Rebuild lighting.
