# Police v2 — Behavior Trees, dispatch, chowki guards, witness fixes

**Status:** approved + built 2026-11-27, awaiting the in-engine test (`Handover_v2.md`, `TestChecklist_v2.md`). Builds on the M8 Heat code (`Plan.md`, `Handover.md`).

## Decisions (2026-11-27, round 2)
| Topic | Decision |
|---|---|
| Cop brain | **UE Behavior Tree + Blackboard**, all nodes in C++. Overrides plan rule 8 for cops only. Civilians stay on C++ timers. |
| Patrol | **Both:** spline patrol route when set, random NavMesh roam around the post when empty |
| Violations | 3-level ladder, with **weighted randomness** (cop personality + heat), not fixed rules |
| Witness intercept | Freeze 2 s → scared run to a safe spot → **silenced**. Other witnesses who saw it can still retry. |
| Self-defense | Cops + goons always fight with their ability. Civilians: random fight back or run, can switch mid-fight |
| Chowki guards | **2:** 1 lathi, 1 pistol (+ the roaming havaldar) |
| Cop cap | **Max 4 alive** (havaldar + 2 guards + 1 backup) |

## 0. Class hierarchy (follows `Docs/Architecture/CharacterHierarchy.md`)
Rule: shared behaviour goes **as high as it is true**. Variants are **Blueprint children + data**, not new C++ classes.

```
AALSCharacter
 └─ AHVCharacterBase  (Core/)   Team, Health, Combat, Stimuli, shirt tint, DisplayName, virtual HandleDeath
     │                          + NEW: IHVAimProvider (virtual GetAimView), Equip/holster a gun (AHVWeaponBase),
     │                            virtual HandleDamaged(Instigator) → "who hit me"
     ├─ AHVPlayerCharacter       aim = camera (override); inventory/wheel stays player-only
     └─ AHVNPCCharacter  (AI/)   throttling, CombatStyle, GunData (NEW), Bravery (NEW), aim = eyes → focus (override)
         ├─ AHVShopkeeper        unchanged
         └─ AHVCop  (Police/)    Role {Havaldar, Guard}, Personality, Post, PatrolRoute, BT asset ref
```
```
AAIController
 └─ AHVNPCAIController (AI/)  NEW base: team attitude, focus, MoveTo helpers, self-defense (fight/flee) on timers
     └─ AHVCopAIController    runs BT_Cop; keeps the police-memory bindings
```
- **No new character classes** for guards, backup or witnesses:
  - Guards and backup are Blueprint children of `BP_Cop` (`BP_Cop_Havaldar`, `BP_Cop_GuardLathi`, `BP_Cop_GuardPistol`). Only data differs: Role, CombatStyle, GunData, MeleeData.
  - Witnesses stay a **component** (`UHVWitnessComponent`). `BP_Witness` becomes a **Blueprint child** of `BP_NPC_Civ` (today it's a copy).
- **Self-defense** lives in `AHVNPCAIController`, so every NPC gets it. `Bravery` on the NPC decides fight or run. Cops have Bravery 1 and use the BT instead.
- **Death:** each class overrides `HandleDeath`.
  - Base: cancel the attack, holster the gun.
  - Cop: also stop the BT and release the melee token.
  - Witness: the component listens to `OnDied` and fails the call.
- **Player-only code is not moved** (money, appearance, inventory/wheel, interaction). Weapon and ragdoll behaviour stay the same; only *where* the gun spawn lives is shared.
- **Blueprint chain:** `BP_NPC` → `BP_NPC_Civ` → `BP_Witness`; `BP_Cop` → its 3 children. Script reparenting via BlueprintTools, a value snapshot before and a diff after, as in the hierarchy refactor.

## 1. Dispatch (your point 1)
- Report filed → the nearest **free** havaldar within `DispatchRadius` (25 m) of the booth runs there, checks the spot, then patrols.
- None free or too far → spawn a **backup havaldar** at the `AHVPoliceSpawnPoint` (your `HV_Police` point, 6490, 1424) → he walks to the booth.
- At the cap (4): the nearest cop goes, whatever the distance. No spawn.
- Backup despawns once the heat is gone and he's off-screen. It isn't saved; a checkpoint restore starts without him.

## 2. Chowki guards + police zone (your point 2 A–C)
- `AHVPoliceZone` (sphere, ~15 m) around the chowki = "police area". Guards stand at their posts, look around, idle-chat.
- **Crime severity** feeds a decaying **heat level** in the police subsystem:

| Act | Severity |
|---|---|
| Punch a civilian | 1 |
| Knock out / kill a civilian, or repeat L1 | 2 |
| Hit an officer, fire a gun near police | 3 |
| Shoot an officer | 4 |

- **Response is a weighted roll** (smart randomness):
  - Each cop gets a personality at spawn: *Strict*, *Lazy*, *Greedy*. It shifts the odds.
    - Lazy may only shout.
    - Greedy offers the bribe more often.
    - Strict skips warnings.
  - Inside the police zone everything counts one level higher.

| Level | Typical response |
|---|---|
| L1 | Warn + strike (mostly), early takedown (sometimes), shout only (lazy) |
| L2 | Lathi takedown + arrest (mostly), final warning (rarely) |
| L3+ | Every cop within `AlertRadius` (20 m) joins. Lathi cops melee; the pistol cop draws and shoots. Player death → checkpoint. |

- **Officer attacked** (point B): the hit cop and the cops near him go to L3 at once. The havaldar joins if he's within range.
- **Smart combat:**
  - The nearest cop engages, the others flank. Only one melee attacker at a time (token).
  - The pistol cop holds 6–12 m, fires short bursts, reloads, and won't fire if another cop is in the line.
  - On death he stops firing; his gun is unequipped and stays with the corpse, not dropped.
- **Guns:** cops reuse `AHVWeaponBase` (the player's pistol) through `IHVAimProvider` on `AHVCop`. Spread grows with distance; there's a first-shot delay.
- The existing strike rule (warn → warn → takedown) stays as the L1 path.

## 3. Behavior Tree (your point D) — mobile-safe
- **Assets:** `BB_Cop`, `BT_Cop` (one tree, used by both havaldar and guards; the role is a Blackboard key).
- **Tree (top priority first):**
  - Dead
  - Arrest
  - Combat (L3)
  - Takedown
  - Question/Warn
  - Respond to dispatch
  - Investigate shot
  - Search
  - Bribed
  - Guard post / Patrol route / Roam
- **C++ nodes:**
  - **Tasks:** `BTTask_HVMoveToTarget`, `HVQuestion`, `HVMeleeAttack`, `HVShootBurst`, `HVArrest`, `HVLookAround`, `HVPatrolNext`, `HVRoam`, `HVBark`, `HVWait`.
  - **Services:** `BTService_HVCopSense` (sight + match ratio).
  - **Decorators:** Blackboard key checks.
- **Mobile rules:**
  - The service ticks at 0.25 s ± 0.05 (staggered across cops). Nothing ticks per frame.
  - Decorators use **observer aborts** on Blackboard keys (event-driven, no polling).
  - No EQS, no AIPerception: same cone + 1 trace as now.
  - Off-screen and > 30 m: sense every 0.5 s.
  - Same NPC anim throttling as now.
- **Making `BT_Cop`:** I'll try to build it with a new BlueprintTools function (`BehaviorTreeEditTools`, from a JSON spec). If that's too fragile, you get exact editor steps (≈15 nodes) instead.

## 4. Witnesses (your Witness 1–3)
1. **Runner killed** while running or calling → the call fails and the bar disappears. The next living witness **who saw the crime** retries: he runs to the booth and calls. Nobody left → no report.
2. **Reached an alert witness** (within 2 m) → **Hold** 2 s: faces you, hands up, begs. Then a **scared run**: sprint, looking back, to the nearest `AHVSafeSpot` (fallback: a NavMesh point away from you) → silenced.
3. **Self-defense:**
   - Hit a civilian → a bravery roll (0–1 per NPC).
     - Brave → fights back with fists.
     - Not brave → cowers, then runs.
   - A brave one re-rolls every 2 s and **breaks and runs** when hurt below 40%.
   - Done by `UHVSelfDefenseComponent` on C++ timers (cheap). Cops use the BT instead.

## 5. Save / checkpoint
- The heat level is saved with the police memory.
- Backup cops, guard alert and strikes reset on restore.
- The checkpoint still waits until no witness is mid-call.

## 6. New assets (Python, `setup_police_v2.py`)
- `BB_Cop`, `BT_Cop`; `DA_Gun_Cop` (copy of the player pistol data, lower damage).
- `BP_Cop_GuardLathi` and `BP_Cop_GuardPistol` (children of `BP_Cop`, role = Guard).
- In L_Lane:
  - `AHVPatrolRoute` built from your `HV_Patrol_1..6` (the TargetPoints stay until you delete them)
  - `AHVPoliceSpawnPoint` at `HV_Police`
  - `AHVPoliceZone` at the chowki
  - 2 guard posts
  - 3 `AHVSafeSpot`
- New bark lines go into `Barks_Police.json`. Drafts are listed in `Lines_Draft.md` for your approval before import.

## 7. Dev menu (Police tab)
- **Info:** heat level, each cop's role/personality/BT branch.
- **Buttons:** force L1/L2/L3, spawn backup, kill runner, show zones and routes.

## 8. Build order (each step compiles)
0. Hierarchy: aim provider + gun on `AHVCharacterBase`, `AHVNPCAIController` base, Blueprint children + snapshot diff.
1. BT parity: the havaldar on the BT does everything he does now.
2. Patrol route + roam.
3. Dispatch + backup spawn + cap.
4. Witness: retry on death, hold + scared run.
5. Guards + zone + severity/heat + weighted responses.
6. Pistol cop (aim provider, bursts, reload, death stop).
7. Civilian self-defense.
8. Dev menu, docs, checklist.

## Risks
- **Phone perf:** 13+ animated characters already (budget 8). The cap of 4 cops helps; measure after step 5.
- **BT asset authoring** through Python may not work → fallback is editor steps.
- **NPC pistol pose/aim** on ALS NPCs is untested (overlay exists, firing doesn't yet).
- This touches `HVNPCCharacter` (self-defense hook) and the weapon code (NPC shooter only). Weapon and ragdoll behaviour stay unchanged.
