# Handover — Gupta NavMesh chase (Improvements 2026-12-03, group b)

Plan: `Docs/Plan_Improvements_2026-12-03.md` → Findings (Gupta bug), D5, "Group (b)".

## What was wrong
In the fight, `AHVShopkeeper::Tick` chased with a straight-line `AddMovementInput` plus a per-tick `SetActorRotation`. There was no pathfinding, so Gupta walked into his own counter and got stuck.

## What changed
**Files:** `Source/GTAIndia/Main/Phase1/HVShopkeeper.h`, `Source/GTAIndia/Main/Phase1/HVShopkeeper.cpp`. Nothing else.

- **Fighting state** (`TickFight`) follows the same moving/facing pattern as `AHVNPCAIController::DefenseTick`:
  - **Out of range:** `AI->MoveToActor(Player, ChaseAcceptanceRadius, stopOnOverlap, pathfinding, no strafe, partial path allowed)`, ALS `VelocityDirection`, no focus. While walking, he re-paths at most every `ChaseRepathInterval` (0.5 s), and only when the player moved more than `ChaseRepathDistance` (150 cm). The path already follows the player by itself between requests.
  - **In range** (`AttackRange` 170): `StopMovement`, ALS `LookingDirection`, turn with `RInterpTo`, then swing every `AttackInterval`.
  - **Swinging or staggered:** stop and hold still (the combat lock-on turns him).
  - No `AddMovementInput` and no per-tick `SetActorRotation` while pathing.
- **No full path (D5):** the move allows a partial path. He walks it to the end, stops, faces the player and retries every `NoPathRetryInterval` (1 s). When the player comes back to a reachable spot, he resumes. No bark (no new lines).
- **No path at all** (he's off the NavMesh): he stands, faces you and retries every 1 s. There's one log warning: `Shopkeeper ...: no NavMesh path to the player`.
- **Surrender:** stops the path and restores his pre-fight ALS rotation mode, so the walk home saves and restores the right one.
- **Return home:** `MoveToLocation` now uses `bProjectDestinationToNavigation = true` and `bCanStrafe = false`. It was false and true before, and the comment was wrong. Comment fixed.
- **Freeze** (dialogue open, mission failed, player gone): now also stops path following.
- **Dev menu → Mission tab → "Gupta chase":**
  - toggle "Chase on NavMesh (off = straight line)" (A/B against the old behaviour)
  - info "Chase mode / path": `NavMesh | full path`, `partial path (walking)`, `partial path (waiting at end)`, or `NO PATH (off NavMesh?)`

**New tunables** (`Hafta|Shopkeeper`, appended after `HomeTurnSpeed`): `bUseNavMeshForChase` (true), `ChaseRepathInterval` (0.5), `ChaseRepathDistance` (150), `NoPathRetryInterval` (1.0), `ChaseAcceptanceRadius` (60).
- **Deviation from the plan:** the acceptance radius is its own value (60), not `AttackRange * 0.8`. `bStopOnOverlap` adds both capsule radii (~34 + 34), so 136 + 68 ≈ 204 cm would stop him **outside** the 170 cm swing range. 60 + 68 ≈ 128 cm lands inside it.

## Level steps for Ankush (L_Basti)
1. **Header change:** close the editor and do a full build (Live Coding can't add UPROPERTYs).
2. Open `/Game/Main/Maps/L_Basti` and press **P** in the viewport to show the NavMesh.
3. Select Gupta (`BP_Shopkeeper` / the shopkeeper actor) and check that his feet are on **green**.
   - If he's on grey (behind the counter with no NavMesh), either:
     - **(a)** move him in front of the counter, onto the green, or
     - **(b)** widen the gap between the counter and the wall/shelf to **≥ 70 cm** so the NavMesh reaches him and links to the lane.
4. Check that the green under him connects to the lane (no grey ring around the counter). If the counter mesh has collision blocking a gap, check that the gap really is ≥ 70 cm.
5. **Build → Build Paths** (or move the NavMeshBoundsVolume a little to force a rebuild). Save the map.
6. PIE: Home → **Mission** tab → **Gupta chase**. The info should read `NavMesh | not fighting`. During the fight it should read `full path`.

## In-engine test checklist (plan Verification item 6)
- [ ] Start the fight with the **counter or a crate between you and Gupta** → he walks **around** it (no sliding into the counter). The dev menu shows `full path`.
- [ ] He stops at swing range, turns to you smoothly and punches. No jitter between walking and facing.
- [ ] Back off while he's walking → he follows and re-paths around obstacles. No stutter every 0.5 s.
- [ ] **Climb onto a roof / ledge he can't reach** → he walks as close as he can, stops, faces you and waits. The dev menu shows `partial path (waiting at end)`.
- [ ] **Come down** → within ~1 s he resumes the chase (`full path`).
- [ ] Open a dialogue mid-fight (if possible) or fail the mission → he stops walking.
- [ ] Get him to surrender → after paying, he **walks home** along the NavMesh, then turns to his placed facing. He doesn't keep staring at you.
- [ ] Dev toggle **off** → the old straight-line chase (for A/B). Toggle on again → the NavMesh chase.
- [ ] Output Log: no `no NavMesh path to the player` warning. If it shows, he's off the NavMesh (see the level steps).
- [ ] Phone (RMX3710): `stat unit` during the fight is no worse than before (one MoveTo every ≥ 0.5 s).

## Follow-ups (not done, outside this group)
- `Source/GTAIndia/Main/AI/HVNPCRouteComponent.cpp:109` passes `bProjectDestination=false`, despite its comment saying otherwise. Same fix as Gupta's return home.
- An optional "wait" bark while Gupta can't reach you (needs new approved lines).
