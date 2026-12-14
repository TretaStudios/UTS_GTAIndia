# Plan — M5 gaps: ally down/revive, ally damage ×0.5, cops target allies (2026-12-01)

**Status:** waiting for approval. No code written.
Decisions this builds on: `Docs/Recap_2026-12-01.md` → Decisions (2 allies, half damage, down → revive after 10 s, never die; cops target the player 60% of the time, allies when closer).

## What exists today (checked in source)
- `UHVHealthComponent`: at 0 HP it goes `bIsDead` → `OnDied`. There's no "downed" step. `ResetHealth()` exists.
- `AHVNPCCharacter::HandleDeath`: ragdoll, then the corpse is removed after 12 s. So **allies die for good** today.
- `AHVGangAIController`: states Idle / Follow / Fight / Guard / Hunt / Return on a 10 Hz `Think`. No Down state.
- `AHVCopAIController::TickCombat`: **always the player**. It uses `GetPlayer()`, `bSeesPlayer`, `PlayerDistance()` and `ShooterBrain->TickFight(Dt, Player, …)`. NPC guns aim at the controller's **focus actor** (`AHVNPCCharacter` aim provider).
- No outgoing-damage multiplier anywhere.

## Changes

### A. Down / revive (gang followers only)
1. **`UHVHealthComponent`**: new `bCanBeDowned` (default false).
   - At 0 HP with it on: `bIsDowned = true`, fire `OnDowned`, ignore further damage.
   - It does **not** set `bIsDead` and does not fire `OnDied`.
   - New `Revive(float HealthFraction)` → `OnRevived`, and `IsDowned()`.
2. **`AHVNPCCharacter`**: `EnterDowned()` / `ExitDowned()`.
   - Holster the gun, stop movement, set the down pose (Q1), and stop blocking bullets (`bCorpseIgnoresBullets` logic) so cops stop wasting shots.
   - Unregister from sight while down; re-register on revive.
3. **`AHVGangAIController`**: append `Down` to `EHVGangState` (append only, no reorder).
   - On `OnDowned`: `ShooterBrain->StopFight()` (frees the cover point and peek token), then a timer of `ReviveTime`.
   - On revive: `Revive(ReviveHealthFraction)`, then back to `Follow`.
   - `ReviveNow()` public, for M6 checkpoints.
4. **`UHVGangTuning`** (`DA_GangTuning`, editable in the editor): `bFollowersCanBeDowned` = true, **`ReviveTime` = 10 s (user: adjustable)**, `ReviveHealthFraction` = 0.5.
5. **Down pose (user choice):** crouch + the ALS `Injured` overlay. Revive is the timer only. No barks.
   - Guards keep dying normally (they are disabled in the raid anyway).

### B. Ally damage ×0.5
- **`AHVCharacterBase`**: `OutgoingDamageScale` (default 1). The gun (`AHVWeaponBase` point damage) and melee (`UHVCombatComponent`) multiply by it.
- The gang controller sets it from `DA_GangTuning.FollowerDamageScale` = 0.5 on possess (followers only).

### C. Phase 2 police = a separate raid-cop brain (user decision 2026-12-01)
**Why:** Phase 1b cops (`AHVCopAIController` + `BT_Cop`, crime ladder, arrest, police memory) stay **untouched**. Raid cops are a separate, clean, plain-C++ brain. Future missions add their own brain or tuning instead of editing Phase 1b.

1. **`AI/HVTargetSelectorComponent`** (new, reusable for any NPC):
   - Team-aware pick among hostile `AHVCharacterBase`s (by `EHVTeam`): alive, **not downed**, in range, with line of sight.
   - Rechecks every `RecheckInterval` 0.5 s.
   - **Rule:** if the nearest ally is closer than the player by > `AllyCloserMargin` (300 cm), take that ally. Otherwise roll: player `PlayerTargetChance` 0.6, else the nearest visible ally.
   - **Sticky:** keeps the target ≥ `TargetHoldTime` 3 s unless it goes down or dies. Also remembers the target's last known spot.
   - Values come from a `FHVTargetingTuning` struct, so every brain can own its own numbers.
2. **`Gangwar/HVRaidCopAIController`** (new, `: AHVNPCAIController`, 10 Hz timer, no BT):
   - **States:** `Idle` (wait for activation; M6 calls `Activate()`), `Fight` (the existing `UHVShooterBrainComponent` against the selector's target), `Search` (no target seen for `LoseSightTime` → go to the last known spot, look around, then Idle).
   - Every cop has a pistol (draws on Fight). No arrest, no crime ladder, no police memory writes.
   - Getting hit by an ally/player → that attacker becomes the target at once.
   - `FirstShotGrace` is exposed now (M9 disguise uses it).
3. **`Gangwar/HVRaidTuning`** (new data asset `DA_RaidTuning`): targeting struct, burst/pause, first-shot grace, engage range, lose-sight / search times. It's set on `BP_HVGameMode` like `DA_GangTuning`.
4. **`BP_Cop_Raid`** (new Blueprint via script, a child of `BP_NPC`):
   - Police team, cop shirt tint, `DA_Weapon_Cop` gun.
   - `AIControllerClass = HVRaidCopAIController`. M6 spawns this class.
   - Not art; a Blueprint config only.
5. **Gang side:** followers already choose cops themselves. Also skip **downed** targets in `PickTarget` (one line). Moving the gang to the shared selector is a later cleanup, not this step.

### D. Dev menu (Cover tab → Gang / Raid section)
- Buttons: **Spawn raid cop** (in front, 15 m), **Down nearest ally**, **Revive all**.
- Info rows: ally state (incl. "Down 7 s"), each raid cop's state + target.

## Files
- **Edit:** `Combat/HVHealthComponent.*`, `Core/HVCharacterBase.*`, `Combat/HVWeaponBase.cpp`, `Combat/HVCombatComponent.cpp`, `AI/HVNPCCharacter.*`, `Gangwar/HVGangAIController.*`, `Gangwar/HVGangTuning.h`, `Cover/HVCoverDevMenu.cpp`, `Core/HVGameMode.h` (RaidTuning slot).
- **New:** `AI/HVTargetSelectorComponent.*`, `Gangwar/HVRaidCopAIController.*`, `Gangwar/HVRaidTuning.h`, `Content/Main/Python/setup_raid_cops.py` (makes `DA_RaidTuning`, `BP_Cop_Raid`, sets the GameMode slot).
- **Not touched:** `Police/*` (Phase 1b), `BT_Cop`.
- Header changes, so a full build is needed (editor closed).

## Risks
- **Down pose:** the ALS `Injured` overlay may have been trimmed from `ABP_HVNPC`. The worker checks the export first; if it's missing, fall back to crouch only.
- **Two cop types in one level:** Phase 1b cops (havaldar/spawner) still exist during the raid. M6 decides whether to disable them at `Raid_Start`. Until then, test raid cops away from the chowki.
- **Perf:** 2 Hz target pick per cop, with ≤ 4 cops plus 2 allies to check. Negligible.

## Addendum 2026-12-01 — ally "respawn" instead of the crouch pose (user test feedback)
The user tested and all other checks **passed**. Change only the down feel: the ally looks like he dies, the body hides, and the **same actor** comes back as if he respawned.

1. **On down** (`AHVNPCCharacter::EnterDowned`, new mode):
   - Ragdoll like a death (same look as `HandleDeath`), but with **no** `OnDied`, no lifespan and no police `NotifyKill`.
   - Gun holstered/hidden. Bullets and sight pass through, and he unregisters from sight (as now).
2. **Hide** after `DownHideDelay` (3 s): actor hidden, collision off, movement stopped, ticks off.
3. **Respawn** after `ReviveTime` (10 s, counted from going down):
   - **Where:** a NavMesh point `RespawnDistance` (800–1500 cm) **behind the player** (opposite the camera's forward), not visible to the camera (outside the view cone or line of sight blocked). `RespawnTries` (8) attempts; if none fits, fall back to his original spawn spot.
   - **Body:** stop ragdoll physics, re-attach the mesh to the capsule with its stored relative transform (no ALS get-up montage), then teleport, unhide, collision on, re-register sight, re-equip the gun.
   - `Revive(RespawnHealthFraction)` (default **1.0**, full health), then state `Follow`, so he runs back in.
4. **Tunables** (`DA_GangTuning` → Down): `DownStyle` (Respawn / CrouchInjured; the old pose stays as an option), `DownHideDelay` 3, `RespawnDistance` (800, 1500), `RespawnHealthFraction` 1.0, `RespawnTries` 8. `ReviveTime` stays.
5. `ReviveNow()` (M6 checkpoints) uses the same respawn path.

**Risk:** restoring an ALS ragdoll without `RagdollEnd`'s get-up montage. The worker checks `ALSBaseCharacter` ragdoll code first and resets the mesh, movement mode and ALS state cleanly. A T-pose or a sunken capsule = fail.

**Test:** an ally at 0 HP (or DOWN) ragdolls like a kill, disappears after about 3 s, and about 10 s after going down he runs in from behind you, off-screen, at full health, gun in hand, and fights again. Repeat 3×: no T-pose, no stuck mesh, no duplicate ally. REVIVE does the same at once.

## Test checklist (after build)
1. SPAWN 2 allies + 3 raid cops (dev menu): cops draw and take cover, and shoot an ally who stands closer than you. Dev info shows the target switching, but not faster than every 3 s.
2. An ally at 0 HP goes down (pose, no gun, no movement). Cops stop shooting him. After 10 s he gets up at 50% HP and follows/fights again.
3. **Revive all** / **Down nearest ally** work. Allies never disappear.
4. Ally kills take about twice as long as yours (×0.5 damage).
5. Hide from all raid cops for longer than the lose-sight time: they search your last spot, then go Idle.
6. Phase 1b unchanged: the havaldar patrol, chase, arrest and BT_Cop cops behave exactly as before (their code isn't touched).
7. Phone: 2 allies + 4 cops, 30 fps, game thread < 20 ms.
