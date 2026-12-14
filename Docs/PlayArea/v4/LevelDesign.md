# PlayArea v4 — Level design (Step A, paper map)

Map: `layout_v4.png` · Data: `Content/Main/Python/playarea_layout.json` · Tool: `Content/Main/Python/playarea_preview_v4.py` (validates + renders; engine Python `-I`, PNG via Edge headless).
Status: **revision 2 (after user answers), awaiting final approval.** NOTE: an earlier Step B build of the *previous* layout already exists in `PlayArea.umap`; it must be re-run from this JSON after approval. All numbers below are measured from the JSON by the tool, unless marked *assumed*.

## JSON schema (`playarea_layout.json`)
Units metres. **x east, y north** (map up), z up. `facing` = degrees CCW from +X. Step B converts: `UE_X = x*100`, `UE_Y = -y*100`, `UE_yaw = -facing`.
| Key | Content |
|---|---|
| `playable` | `[x0,y0,x1,y1]` = 0,0,120,100 |
| `plazas[]` | `id,name,rect,ground,accent` — open spaces (adda, chowk, chowki, vanyard) |
| `streets[]` | `id,name,w,role,pts[]` polyline. role: `spine / loop / flank / lane / squeeze` |
| `blocks[]` | `id,name,poly[],density,storeys[min,max],palette[]` hand-drawn building blocks. Everything else non-street = `fill_remainder` filler |
| `landmarks[]` | `id,pos,size,height,mat,...` (`outside_playable` = backdrop only) |
| `cover[]` | `id,team(gang/police),zone,kind,pos,facing,size[w,d,h]` low cover 0.9–1.1 m. Each emits a marker `Cover.<Team>.Z<n>` |
| `occluders[]` | tall solid props (auto, handcart stack, tanker) that block LOS; optional `cover{team,zone}` = also high cover |
| `boundary[]` | `id,side,rect,height,mats,note` blockers |
| `rooftops[]` | `id,use,steps[{label,pos,size,top}]` (top = height above ground, mantle steps) |
| `zones[]` | `id,rect,trigger{pos,size},police{base,report},flank` |
| `routes{}` | named polylines used for the distance table |
| `sightlines[]` | cones drawn on the map |
| `markers[]` | `type,label,pos,facing,+zone/tier/size/note` → `TargetPoint` tagged `HVMarker` + type tag |

Marker types: `PlayerStart, Marker.Bhai, Ally.Spawn, Ally.Follow, Checkpoint, Zone.Trigger, Marker.Kirana, Marker.Shopkeeper, Goon.Spawn, Marker.TeaStall, Witness, PhoneBooth, Marker.Chowki, Cop.Spawn, Patrol, ChaseLoop, Squeeze, Roof.Start/End, Spawn.Police (tier base/report), Van, Van.Interact, Lamp` (+ generated `Cover.*`).

## Layout in one paragraph
Adda courtyard (W) -> 5.5 m main gali with two hard jogs -> **3 m neck** (compression) -> **chowk 20x15 m** (release) -> E gali with a parked-vehicle chicane -> **chowki plaza** -> van road (one jog) -> **van yard at the nallah bridge**. Two chase loops (A north, B south) hang off the E gali and the neck junction and reconnect (tool check: 0 dead ends). The west back-lane ring was removed: only **C_cut** (20 m, Z1 flank) remains; the rest is shack filler.

## Principle -> beat
| Beat | Principle | Where (m) |
|---|---|---|
| Start / Bhai | Safe home + landmark (water tank 15 m, green flags) | courtyard (3-17, 43-57); Bhai (13.5, 51); PlayerStart (10, 47.5) |
| Walk to shop | Breadcrumb (orange lamps/tarps) + bends block sightline | gali (17,52)->(31,52)->(31,44)->(37,44) |
| Neck -> chowk | Compression -> release; minaret reveal behind N block | neck 3x6 m (37-43, 44) -> chowk (43-63, 42.5-57.5) |
| Kirana fight | Open arena, shop on S face (west end) | Kirana door (47, 42.8); goons (45,43.4), (49,43.4) |
| Witnesses | Spread across chowk, one clear run to the booth | W1 (52.5,54), W2 (58.5,46.5), W3 (50,51.5) -> booth (72.8, 47.6) |
| Tea stall / disguise | On the S face, 8 m from the kirana, start of R1 | (55.5, 43.3) |
| Police patrol | Chowki far enough (40 m) to be out of cop sight (15 m) | chowki door (92, 60.2); 5 patrol points |
| Chase | Loops break LOS within 4 m; squeeze; roof escape | loops A/B, squeeze (36-43, 56), R1, R2 |
| Raid (Phase 2) | Same W->E direction as Phase 1; police hold the east facing west; van stays the goal | Z1 adda+gali, Z2 chowk+E gali, Z3 plaza+van road |
| Exit | High-rise silhouette = "go there" | van (105, 27); high-rise (130, 72) |

## Distance table (vs plan section 7)
Speeds *assumed* ALS defaults: walk 1.65, run 3.5, sprint 6.0 m/s - **verify in-engine**.
| Check | Measured | Target / sec 7 | OK |
|---|---|---|---|
| Bhai -> kirana door (path) | 41.7 m = 11.9 s run / 7.0 s sprint | 40-45 m, ~12 s | yes |
| W1 -> booth (straight / run path) | 21.3 m / 21.9 m | 20-25 m; call = 5 s | yes |
| W2 / W3 -> booth | 14.3 / 23.1 m | inside witness sight 25 m | yes |
| Player intercept (kirana -> booth) | 27.7 m = 4.6 s sprint | witness needs ~6 s run + 5 s call | yes, ~6 s margin |
| Chowki door -> chowk centre | 40.3 m straight | > cop sight 15 m (lose 18) | yes |
| Chowki -> chowk patrol (path) | 47.7 m | ~60 m planned | accepted (shorter) |
| LOS break in loop alleys | 4 m (0.5 m with the chicane vehicles in view), squeeze 1.5 m | < 8 m | yes |
| Alleys / squeeze width | >= 3 m / 2 m | | yes |
| **Raid route Adda -> van** | **133 m** = 38 s run / 22 s sprint | ~130 m (was 163) | yes |
| Zone path lengths | **Z1 33 m / Z2 55 m / Z3 44.5 m** | Z3 <= 45 | yes |

## Zones
Police counts base/report: Z1 2/3, Z2 3/4, Z3 4/5 (5 `Spawn.Police` markers per zone, first N tagged `base`). Sightline = longest clear straight line *inside the zone rect* (tool-measured; occluders count).
| Zone | Arena | Cover (G/P) | Police face | Flank | Max sightline |
|---|---|---|---|---|---|
| **Z1** adda + gali, trigger (11,50) | courtyard 14x14 + gali | 4 / 4 | W, from the gali | **C_cut** 20 m (courtyard NE corner -> gali elbow) | 30 m |
| **Z2** neck + chowk + E gali, trigger neck (38.5,44) | chowk 20x15 | 3 / 4 + 2 vehicles | W, toward the neck | **Loop B** 64 m, or **R1** roof 26 m | **32 m** (was 40; parked auto + handcart chicane at (64-69, 47-53), also high cover) |
| **Z3** plaza + one-jog van road, trigger (85,58) | plaza 12x14, road, yard | 5 / 5 | W/SW, toward the plaza entry | **S_lane** 38 m, or **R2** roof 22 m | **34 m** (tanker at the yard mouth breaks the diagonal) |
Checkpoints: CP1 (11,50), CP2 (30.5,48) gali elbow, CP3 (61.5,48) chowk SW.

## Chase loops, squeeze, rooftops
- **Loop A (north, 112 m)** and **Loop B (south, 100 m)**: E gali (71,50) around the mosque block / tea-stall block back to the neck. 3 m wide, chamfered corners.
- **2 m squeeze:** (36->43, 56), 7 m, shortcut between the x=36 alley and the chowk west face.
- **R1:** crate 1.1 -> awning 2.4 (+1.3) -> roof 3.8 (+1.4) -> walk -> drop 2.2 m to the E gali. **R2:** crate 1.0 -> shed 2.4 (+1.4) -> roof 3.8 (+1.4) -> walk with a 1.5 m jump gap -> drop 2.2 m at the van-road mouth. Mantle steps <= 1.4 m.

## Boundary blockers
N rail embankment y 92-100 (5 m). S nallah y 0-8.5 behind a 2.6 m wall; bridge (x 104-112) closed by a police truck + barricade. E construction hoarding x 115-120 (3.2 m), high-rise behind. W continuous 7 m shack wall x 0-3. No invisible walls planned.

## Colour language (existing `MI_Block_*` only)
Critical path = **TarpOrange** tarps + 16 warm lamps. Adda = **TarpGreen**. Chowki / van yard = **TarpBlue + DrumBlue**. Kirana Mint, tea stall Yellow/Red, mosque White/Mint. Loops stay muted so the spine pops.

## Instance budget
Generator dry run on this JSON: **1,220 instances** (limit < 3k), ~35 HISM batches. Built area: 1.0k m2 hand blocks + 9.0k m2 filler incl. boundary strips; streets 9 % + plazas 8 % of 12,000 m2. Headroom for wires/dressing ~1.5k.

## Decisions log (user, 2026-11-25) and remaining notes
- Raid shortened 163 -> 133 m; Z3 = one jog, 44.5 m. Van moved to (105, 27) to keep Z3 short (bridge is 17 m south, still the backdrop).
- Phase 2 runs W->E like Phase 1; police hold the east facing west.
- Z2 diagonal capped with parked-vehicle chicane (also cover).
- West back-lane ring trimmed to C_cut only.
- Accepted as-is: kirana on the chowk S face (west end), Bhai at (13.5, 51), 48 m chowki patrol, SVG -> PNG through Edge headless.
- Run/sprint speeds are assumed ALS defaults.
- The chicane vehicles sit 1.6 m apart (walkable); NavMesh must be checked there in Step B.