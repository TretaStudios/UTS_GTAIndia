# Handover — Cover step 1: cover core (2026-11-30)

**Status:**
- Built OK.
- `DA_CoverTuning` was created and assigned on `BP_HVGameMode` (`setup_cover_tuning.py`).
- Not play-tested.
- No level has cover points yet: you place them yourself (steps below).
- Plan: `Plan_Cover.md` (approved, step 1 of 5).

## What exists now (folder `Source/GTAIndia/Main/Cover/`)
| Class | What it does |
|---|---|
| `AHVCoverPoint` | One cover spot. The **arrow points at the cover** (toward the danger).<br>**Low** (yellow): crouch behind, stand to shoot.<br>**High** (orange): stand, step out to a **Peek Left / Right** side (cyan arrows).<br>Also: Side (Any/Gang/Police), Zone Index, Enabled. No tick. |
| `AHVCoverVolume` | Editor-only box with a **Generate Cover** button. It bakes points at the edges of walls, crates and cars inside it. High cover is kept only at the wall ends.<br>**Clear Generated** removes only its own points. Never cooked into the phone build. |
| `UHVCoverSubsystem` | Lookup grid of all points, one holder per point, **Find Best Cover** (NPCs) and **Find Nearest Cover** (player snap).<br>Phone budget: at most 2 searches per frame, at most 3 traces per search. |
| `UHVCoverUserComponent` | `CoverComponent` on **every character** (player, cops, gang). Enter / Leave cover, Peek / duck (crouch handled), Is Protected From, Get Peek Location. Events: `OnCoverChanged`, `OnPeekChanged`.<br>It does not move anyone: steps 2–5 add the drivers. |
| `UHVCoverTuning` | `DA_CoverTuning` (`/Game/Main/Data`): search radius, threat distance min/ideal/max, protection angle, score weights, traces per search, searches per frame, peek offset, snap radius. |
| `HVCoverDevMenu` | Dev menu → **Cover** tab. |

A character that dies leaves its cover (the point becomes free).

## Editor steps
1. Build the NavMesh in the level (Build → Build Paths) if it isn't built.
2. Place Actors → search **HV Cover Volume** → drop it over the street and scale the box to cover the area.
   - Keep the box's top above the obstacles and its bottom below the floor.
3. In its Details → **Hafta|Cover|Generate** → press **Generate Cover**. **Last Result** shows how many points were made.
   - The points go in the Outliner folder `Cover/<volume name>`.
4. Fix by hand where needed: move, rotate (the arrow must face the obstacle), change Height or Peek sides, or delete points. You can also place an **HV Cover Point** yourself.
5. Optional: set **Side** or **Zone Index** on the volume before generating (it is copied to every point).

**Generating is not undoable with Ctrl+Z.** Use Clear Generated + Generate again instead.

## Test checklist (PIE)
- [ ] Generate in the lane: low points along crates, carts and wall stubs, high points at wall corners. None in the middle of long walls, none floating or inside walls.
- [ ] Dev menu → Cover → **Draw cover points**: yellow/orange posts with arrows near you, cyan peek lines on high points.
- [ ] Points / held shows the count (held 0).
- [ ] Face a crate, press **SNAP**: you teleport onto the point facing it and crouch (low). The point turns red (held). "Player cover" shows it.
- [ ] **PEEK** on low cover: you stand. Again: you crouch.
- [ ] SNAP at a wall corner (high): you stay standing. PEEK changes the state text only; stepping out comes with the player controls in step 4.
- [ ] **LEAVE**: you stand up and the point is free (not red).
- [ ] **SEARCH** (threat 15 m ahead): a green point appears, in front of a crate that faces the way you look. In an empty street it shows "none found".
- [ ] Press SEARCH several times fast: "Searches per second" counts. Deferred stays 0 for a single caller.
- [ ] Phone: no fps change with points in the level (nothing ticks; drawing is PC only).

## Next (step 2)
Pistol cops use cover: find → run → crouch → peek with a token → burst → duck → reposition when flanked.
