# Plan — Cover system + covering fire (NPCs and player)

**Status:** waiting for approval. No code written.

## Where we are today
- Only the **pistol cop** shoots (`AHVCopAIController::TickCombat`). He stops **in the open** and fires bursts.
- **No gang/ally shooter AI exists.** Gang NPCs only do fist self-defence (`AHVNPCAIController`).
- **No cover code at all** (player or AI). The player's crouch only lowers the camera.
- Good pieces to reuse: `AHVSafeSpot::FindBest` (scoring pattern), `UseAimingStyle`, `SetCrouched`, `TryShoot` bursts, the 10 Hz AI tick, the team interface (Gang ⟷ Police hostile).

## The design: one cover core, three users

```
AHVCoverPoint (placed / generated)  ──registers──►  UHVCoverSubsystem (grid, reservations, FindBestCover)
                                                         ▲                 ▲
UHVCoverUserComponent (on every AHVCharacterBase):       │                 │
  enter / leave cover, crouch, peek, "am I protected?"   │                 │
        ▲                        ▲                        │                 │
  Player driver            UHVShooterBrainComponent (AI) ─┘                 │
  (input, touch)           cops + gang allies + goons; asks the subsystem ──┘
                           and the team's UHVSquadSubsystem (peek / suppress tokens)
```
New code goes in a new folder `Source/GTAIndia/Main/Cover/` (needed, it's shared by Player, AI and Police).

### 1. Cover points (robust, Android-cheap)
- **`AHVCoverPoint`**: one actor = one spot. Arrow = the direction cover protects.
  - `Height`: **Low** (crouch behind, stand to shoot over) or **High** (stand behind a wall, step out left/right to shoot).
  - `PeekLeft` / `PeekRight` (High only), `Side` filter (Any / Gang / Police), `ZoneIndex` (for the gang war).
  - Editor-only arrow plus a coloured shape; nothing ticks.
- **`AHVCoverVolume` + "Generate cover" button** (editor, `CallInEditor`): traces the walls, crates and cars inside the box, and **bakes** cover points at their edges. You move or delete any of them. **No runtime scanning on the phone.**
- **`UHVCoverSubsystem`** (World Subsystem):
  - A grid of points (4 m cells), so a query only looks at nearby cells. No "Get All Actors" per query.
  - One holder per point (reserve / release, cleared on death).
  - `FindBestCover(Query)`: score = protects from the threat (dot of arrow vs threat) + distance to me + distance to target in weapon range + not flanked. Only the **top 3** get one trace each (can I shoot the target from the peek spot?).
  - **Budget:** at most 2 cover searches per frame across the world; the rest wait a frame (queue).

### 2. `UHVCoverUserComponent` (shared by player and AI)
- `EnterCover(Point)`, `LeaveCover()`, `SetPeeking(bool)`, `IsInCover()`, `IsExposed()`.
- Low cover: crouch (ALS stance); peeking = stand. High: stand; peeking = slide 60 cm to the open side.
- **Protection is real geometry.** Bullets still trace normally, so cover just blocks them. No fake damage cut.
- Events for animation/UI: `OnCoverChanged`, `OnPeekChanged` (BP-friendly).

### 3. NPC brain: take cover + covering fire (`UHVShooterBrainComponent`)
One component, plugged into the cop's pistol branch (replaces "stand in the open") and into a new **`AHVGangAIController`** for gang allies and goons. Same states for everyone:

| State | What he does |
|---|---|
| **MoveToCover** | asks for the best point, reserves it, runs to it |
| **InCover** | hidden 1.5–3 s, reloads here |
| **PeekAndShoot** | needs a **peek token** (max 2 per team), bursts of 3, back down |
| **CoverFire** (suppress) | when a teammate **moves between covers**, one teammate in cover is told to fire bursts at the target's last-seen spot (wider spread, no need to see him) for the move's duration |
| **Reposition** | after 3 bursts, or flanked (target can see him in cover), or the point gets too close |
| **Advance** | no cover in range → move closer like today |

- **`UHVSquadSubsystem`**: per team, the peek tokens + "who is moving / who covers". A mover asks for a cover-fire buddy before leaving cover (bounding overwatch).
- **Suppressed** (bullets landing within 2 m): the NPC stays down longer, so covering fire actually works on enemies too.
- Lathi cops are unchanged (melee).

### 4. Player side (different from the enemy)
**A) Player's own cover**: decide one (question 2 below).
- *Option 1 — Snap cover (GTA V-like):* a **COVER** touch button near a wall/crate snaps you in. The stick slides along the cover; AIM peeks/stands; FIRE without AIM = **blind fire** (high spread). Exit with COVER or by pushing away.
- *Option 2 — Soft cover (v4 plan §6.5):* walk close to low cover → auto-crouch + "COVER" icon; AIM stands you up. Simplest on touch, but no high-wall cover.

**B) Allies' covering fire for you** (gang side, behaves unlike cops):
- When you **reload, run between covers, or get low on health**, a gang ally in cover calls "Cover de raha hoon!" (draft bark) and suppresses **what you were shooting at**.
- Allies prefer cover points **near you** and a step behind you; cops prefer points near their target.
- Cops facing the player get the same suppression reaction, so your allies' fire pins them.

### 5. Data assets (all tunables, `Category="Hafta|Cover|..."`)
- `DA_CoverTuning` (`UHVCoverTuning`): search radius, scoring weights, peek/hide times, burst sizes, token counts, suppress spread/duration, budget per frame.
- Per character class override: `CoverProfile` on the NPC (aggressive / cautious), so gang and police can feel different without code.

### 6. Dev menu → new **Cover** tab
Draw cover points + holders (PC only), show each NPC's cover state, force "everyone take cover", token counts, queries per second.

## Mobile budget
- No EQS, no per-frame queries: brains run on the existing 10 Hz tick, cover searches ≤ 2 per frame, ≤ 3 traces each.
- Points are static actors with no tick; the grid lookup is pure math.
- Covering fire reuses `TryShoot` (no extra traces beyond the shot).

## Build order (each step ends with a test)
1. Cover core: point, volume generator, subsystem, user component, dev tab.
2. Pistol cop uses cover (+ peek tokens).
3. Covering fire between cops (squad subsystem, suppression).
4. Player cover (the chosen option) + touch button.
5. `AHVGangAIController`: gang allies with cover + covering fire for the player.

## Decisions (user, 2026-11-30)
1. Player side = **both**: your own cover + gang allies give you covering fire.
2. Player cover = **Snap (GTA V)**: COVER touch button, slide along, AIM peeks, FIRE without AIM = blind fire. Soft cover (§6.5 of the v4 plan) is replaced by this.
3. New `Source/GTAIndia/Main/Cover/` folder + `DA_CoverTuning`: **approved**.
4. Ally bark "Cover de raha hoon!": **approved** (row `Gang_CoverFire` in the bark table).
