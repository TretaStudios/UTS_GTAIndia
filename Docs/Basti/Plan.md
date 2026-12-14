# L_Basti — small Dharavi-style map for Phase 1 + gang war (Stage 1: layout for approval)

Preview: `Docs/Basti/basti_preview.png` (offline top-down render, 10 cm/px, north up; yellow lines = zone triggers, coloured pins = markers).
Data: `Content/Main/Python/basti_layout.json` (edit this). Generator: `Content/Main/Python/build_basti.py`.

## Footprint (L_Lane measured 2026-11-30, read-only)
- L_Lane = 3 copies of `SM_SM_MERGED_Lane`, **each 89 × 39 m**, laid out as a T. The bounding box is 127 × 207 m, but the built area is only ~10,400 m².
- **L_Basti = 96 × 80 m rectangle (7,700 m²)**, with ~330 m of streets. Same scale of play as L_Lane, much smaller than PlayArea v4. It's walled at the edge (6 m).

## Layout
| Street | Width | Shape |
|---|---|---|
| R Main Road | 7 m | West → east, gentle curve, 96 m. The gang-war route. |
| G1 north loop | 4 m | Road → north → east → back to the road at x −3 |
| G2 east loop | 4 m | G1's corner → east → south to the road at x 28 |
| G3 south loop | 3 m | Road → south → east → back to the road at x 18 |
| A1 squeeze | **2 m** (the one allowed) | Road behind the kirana → G2. Chase shortcut. |

Every gali loops back, so there are no dead ends. Shacks come from the v3 generator, unchanged: 194 shacks (b1 86 / b2 37 / tin 71), roofs flat 70 / sheet 75 / tarp 49, and junk on 73 roofs. Three chawls (3–4 storeys) act as landmarks and occluders: Bhai's adda, ChawlEast (behind the chowki) and ChawlNorth. Four skyline towers sit outside, with no collision.

## Beats & distances (straight line)
| From → to | m |
|---|---|
| PlayerStart / Bhai's adda (−38, −9) → kirana (7, −2) | 46 |
| Adda → tea stall (−20, −13) | 18 |
| Kirana → phone booth (25, −11) | 20 (witnesses at 2–13 m from the shop, one in G1 at 34 m from the booth) |
| Chowki (38, −11) → kirana | 32. Patrol P1–P7 loops the road plus G1/G2. |
| Adda → van (44, −5), along the road | ~82 |

**Gang war:** Z1 x −36…−12 (adda → tea stall), Z2 −12…14 (kirana), Z3 14…44 (booth → chowki → van). Each zone has a trigger, checkpoint and Ally.Follow marker.
- **Cover:** generated every **8 m, alternating sides**, and skipped at gali mouths. There are 6 props plus 2 autos and a barricade. The tea-stall and kirana counters also count as cover.
- **Cover points:** gang cover points go on the west faces in each zone's first half, police on the east faces in the second half.
- **Police spawns:** 2/3/4 base plus 1 extra "report"-tier spawn per zone, matching §1.

## Markers (TargetPoint, tags `HVBasti` `HVMarker` `<Type>` `zone:n` `tier:x`)
- **Phase 1:** PlayerStart, Marker.Bhai, Ally.Spawn ×2, Marker.Kirana, Marker.Shopkeeper, Goon.Spawn ×2, Marker.TeaStall, Witness ×3, PhoneBooth, Marker.Chowki, Cop.Spawn, Patrol ×7, Squeeze.
- **Phase 2:** Zone.Trigger ×3, Checkpoint ×3, Ally.Follow ×3, Cover.Gang/Police (generated), Spawn.Police ×12, Van, Van.Interact.
- **No NPCs are placed.**

## Perf estimate (§5 budget)
- ~1,240 HISM instances in ~40 batches (one per mesh+colour), and 2 shapes (cube, cylinder).
- Expect < 120 draw calls including shadows, and < 50k tris.
- 1 movable sun with 1 CSM cascade, plus a movable skylight. No static bake.
- HISM cull is 120 m, so the whole map stays visible. Verify with `stat unit` / `stat scenerendering` in Stage 2.

## Stage 2 (after approval)
1. Run `build_basti.py` in the open editor. It creates `/Game/Main/Maps/L_Basti` and touches only `HVBasti` actors. L_Lane and PlayArea are untouched.
2. Build paths, then take 1 top-down and 2 street screenshots.
3. Write `Handover.md` with the in-engine checklist, plus the adaptation list for `setup_mission_lane.py` and `setup_police_v2.py`.

No new art assets: engine shapes and the existing `MI_Block_*` materials only.
