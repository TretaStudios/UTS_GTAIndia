# PlayArea v4 — designed slice district (both phases)

## Context
- v3 (250 m) = random procedural slum. Looks Dharavi-ish but has **no design**: nothing to steer by, no spaces built for fights, chases or story beats, and it's still too big.
- Goal: a small, **hand-designed** district (~120 × 100 m) that hosts the **whole slice** (Phase 1 hafta + police memory, Phase 2 raid). Every street, landmark and prop has a job.
- PlayArea becomes the default slice map once approved. L_Lane stays untouched as the test/perf map.

## Risks in the current v3 map (why redo)
- **No wayfinding:** uniform shack density, no landmarks → the player gets lost and the objective line has to carry everything.
- **No designed spaces:** no arena for the raid zones, no cover rhythm, nothing sized to pistol range (25–35 m).
- **Random dead ends** break chases (police memory needs LOS-breaking loops, not traps).
- **Long sightlines** on the S-road → AI shoots from too far and the phone draws more (no occlusion).
- **2 m alleys** clip the ALS camera and jam the AI.
- **Scale:** 250 m means minutes of empty walking; 2k shacks, ~10k instances is a perf risk on Mali-G52.
- **Player house** isn't in the slice script; PlayerStart is in the wrong place (it should be at Bhai).
- **Static lighting** is baked; Phase 2 needs night → conflicts with §5 (movable directional).

## Decisions (user)
- Single slice map, both phases. Footprint **~120 × 100 m playable**, with fake depth beyond.
- **Hand-designed core + procedural filler** (filler only fills block interiors and the background).
- Phase 2 **reuses Phase 1 streets, reversed**, at night.
- **Limited rooftops:** 2 designed routes only (ALS mantle 0.5–2 m).
- Widths: **3 m minimum alleys**, 5–6 m gallis, 8–10 m chowk/arena. One 2 m squeeze as a chase set piece.
- **Drop the player house.** Start at Bhai's adda.
- Landmarks: **mosque minaret, water tank, half-built high-rise**.
- Boundary: **natural blockers** (rail embankment, nallah wall, construction hoarding, dense shack walls). Invisible walls only as a backup.
- **Tagged placeholder markers** for gameplay spots (real actors replace them in M5–M8).
- **Paper map first** → user approves → then build in engine.

## Level design principles applied
1. **Critical path + loops:** one readable spine (Adda → Chowk → Chowki → Van). Loop alleys branch off it and always reconnect; no pointless dead ends.
2. **Landmarks / weenies:** each beat has a silhouette visible over the rooftops.
   - Minaret: centre, behind the chowk = hub.
   - Water tank: on Bhai's adda = home.
   - Half-built high-rise: NE, behind the chowki/van = exit.
3. **Compression → release:** narrow gali → opens into the chowk (reveal moment). Each raid zone opens after a squeeze.
4. **Sightline control:** a bend or offset between every beat. Max open sightline in a zone ~35 m (pistol range, AI fairness, occlusion for mobile).
5. **Combat arena rules (Phase 2):**
   - low cover every 6–10 m, alternating sides
   - one flank route per zone
   - police cover points face the player's entry
   - safe pocket at each checkpoint
6. **Chase / evasion (Phase 1 police):**
   - loops around 2 blocks near the chowk to break LOS within ~8 m
   - the 2 m squeeze + a rooftop escape
   - the tea stall (disguise) sits on the loop
7. **Breadcrumbing / colour language:**
   - warm orange tarps + lamps lead along the critical path
   - police-blue barricades at the chowki
   - Bhai's adda = green flags
8. **Pacing:** adda (safe) → chowk (social, fight) → heat walk back → night raid (combat) → van (release).
9. **Distances tuned to the design:**
   - Bhai → shop ≈ 40–45 m (~12 s run)
   - witness → phone booth 20–25 m (5 s call, interceptable)
   - chowki → chowk patrol loop ≈ 60 m
   - raid route ≈ 110 m in 3 zones (~30/40/35 m)
10. **Boundaries feel diegetic:**
    - N: rail embankment
    - S: nallah with wall
    - E: construction hoarding (high-rise site)
    - W: unbroken shack wall
11. **Mobile:** occluding bends, filler beyond ~40 m is roof-only low-poly, total < 3k instances, cull distance tuned.

## Beat map (draft — finalised on the paper map)
| Spot | Approx (X,Y m) | Phase 1 | Phase 2 |
|---|---|---|---|
| Bhai's adda courtyard (water tank) | 10, 50 | Start, mission giver | Raid start, Zone 1, ally spawn, CP1 |
| Main gali (bends) | 10→45 | Walk to the shop | Zone 1 → 2 squeeze |
| Chowk 20×15 m (minaret behind) | 55, 50 | Kirana (N face), tea stall (S face), witnesses | Zone 2 arena, CP2 |
| Phone booth | ~75, 45 | Witness run target | Cover |
| Chase loops + 2 m squeeze + rooftop 1 | around the chowk | Evade cops | Flank in Zone 2 |
| Chowki (blue barricades) | 95, 70 | Cop post, patrol start | Zone 3 police spawn |
| Van by the nallah bridge (high-rise behind) | 115, 30 | Blocked off | Goal / end card |

## Deliverables
**Step A — paper map (STOP for approval):**
- `Docs/PlayArea/v4/LevelDesign.md`: principles, beats, distances, sightline notes, per-zone cover plan, chase loops.
- `Content/Main/Python/playarea_layout.json`: data-driven layout (streets, blocks, landmarks, cover, markers, boundaries). Designers can tweak it.
- An annotated top-down PNG (`Docs/PlayArea/v4/layout_v4.png`): critical path, loops, zones, sightline cones, landmark positions, distances. Built with the existing `--preview` offline renderer, extended with annotations.

**Step B — build (after approval):**
- `Content/Main/Python/build_playarea_blockout.py` v4 reads the JSON (v3 saved as `..._v3.py`). Clear `HVBlockout` actors → build.
- It places:
  - hand-placed street and block geometry
  - landmarks
  - cover props
  - boundary blockers
  - 2 rooftop routes (mantle-height steps)
  - filler shacks inside blocks plus a roof-only background ring
  - skyline
- **Markers:** labelled `TargetPoint`s tagged `HVMarker` + a type (e.g. `Marker.Bhai`, `Cover.Police.Z2`, `Zone.Trigger.1`, `Patrol.3`, `Witness.1`, `PhoneBooth`, `Checkpoint.2`, `Van`, `ChaseLoop.A`), in Outliner folders.
- NavMesh bounds, PlayerStart at the adda.
- **Lighting:** movable directional + skylight (§5). No static bake, so the Phase 2 day/night switch stays possible.
- Set PlayArea as the `GameDefaultMap`; L_Lane untouched.
- One top-down screenshot + one eye-level shot per beat (5).
- Docs: `Docs/PlayArea/v4/Handover.md`. Update plan v4 §9 (blockout layout) and §2 (default map) to match.

## Execution
- Sonnet worker (fresh session, use the Ponytail skill if installed). Step A → report back → the manager reviews with the user → Step B.
- Coordinate with other sessions: no headless run while a Build.bat is running.

## Verification (in-engine checklist, Step B)
1. PlayArea ≈ 120 × 100 m playable; L_Lane unchanged; PIE spawns at Bhai's adda.
2. From the adda you can see the minaret; from the chowk you can see the high-rise.
3. Walk the critical path: Bhai → shop ≈ 12 s run; no dead end on the spine.
4. Chase loop: break LOS around a block in < 8 m; the 2 m squeeze and rooftop 1 work via mantle.
5. Phone booth 20–25 m from the chowk witness markers.
6. Each raid zone: cover every 6–10 m, a flank route, max sightline ≈ 35 m.
7. Boundaries read as embankment / nallah / hoarding; you can't leave the map.
8. NavMesh green on every path (Build Paths); no alley < 3 m except the squeeze.
9. `HVMarker` actors are all present and labelled (Outliner folders).
10. PIE `stat unit` / `stat scenerendering` noted; instances < 3k; then a phone test.
