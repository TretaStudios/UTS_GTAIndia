# Handover — Police v2 (2026-11-27)

**Status:**
- Built: C++ compiles clean and `setup_police_v2.py` ran.
- **Not play-tested yet.** Test with `TestChecklist_v2.md`.
- Plan: `Plan_v2.md`.

## Changes vs the plan
- **Crime level is not saved.** A checkpoint restore starts calm; the description, report and heat are still saved as before.
- **Gun code lives on `AHVNPCCharacter`** (`DrawGun` / `HolsterGun`), not `AHVCharacterBase`. The player keeps its inventory.
- **Aiming is on the base:** `IHVAimProvider` moved to `AHVCharacterBase`.
- **No `BP_Cop_Havaldar`:** `BP_Cop` is the havaldar and also the backup class.
- **The BT decides branches; the controller decides states.** The controller writes `CopMode`, the decorators observe it, and the tasks run the controller's action code at 10 Hz.

## Code (Source/GTAIndia/Main)
| File | What |
|---|---|
| `Core/HVCharacterBase.*` | + `IHVAimProvider` (default eyes + control rotation), `HandleDamaged` hook ("who hit me") |
| `Player/HVPlayerCharacter.*` | aim interface comes from the base; `FlagCrimeAgainst(Victim, Type)`; melee hits pass the victim |
| `AI/HVNPCCharacter.*` | `GunData`, `DrawGun`/`HolsterGun`, NPC aim + distance spread, `bSelfDefense`, `Bravery` (+ jitter), fight/flee tuning, a kill by the player → `NotifyKill` |
| `AI/HVNPCAIController.*` (new) | self-defense (Cower → Flee / Fight with courage re-rolls), shared MoveTo / ALS facing helpers, `FindFleePoint` (safe spot → NavMesh) |
| `Police/HVCop.*` | `CopRole` (Havaldar / Guard), `Personality` (Random / Strict / Lazy / Greedy), `PatrolRoute`, `BehaviorTree`, `bIsBackup` |
| `Police/HVCopAIController.*` | now : `AHVNPCAIController`, runs `BT_Cop`; new states `Guarding`, `Responding`, `Combat`; crime-ladder roll; dispatch; combat (melee token, pistol bursts, line-of-fire check); officer attacked |
| `Police/HVCopBehaviorTree.*` (new) | `BTService_HVCopSense`, `BTDecorator_HVCopMode` (observer aborts), `BTTask_HVCopAction` (tick intervals), `UHVCopBehaviorTreeLibrary::BuildCopTree` |
| `Police/HVPoliceActors.*` (new) | `AHVPatrolRoute` (spline), `AHVPoliceSpawnPoint`, `AHVPoliceZone`, `AHVSafeSpot` |
| `Police/HVPoliceMemorySubsystem.*` | `NotifyCrimeAgainst`, `NotifyKill`, `ReportOfficerAttacked`, crime level + decay + zone bonus, `DispatchTo`, `SpawnBackup` (cap), melee token, witness retry, `OnPoliceCrime` |
| `Police/HVWitnessComponent.*` | states `Holding`, `ScaredRun`; killed → call fails + retry; `StartAsRetryRunner`; finished call → `DispatchTo` |
| `Police/HVPoliceTuning.h` | Dispatch / Crime / Combat / Witness v2 sections (all `Hafta|Police|*`) |
| `Police/HVPoliceDevMenu.cpp` | crime level + L1/L2/L3, cop roles/personality/BT action, dispatch, spawn backup, kill caller, force Combat / Guard |
| `Phase1/HVShopkeeper.cpp` | `bSelfDefense = false` |

## Assets (made by `Content/Main/Python/setup_police_v2.py`, re-runnable)
- **Behavior Tree:** `Blueprint/Police/AI/BB_Cop` and `BT_Cop`. Open BT_Cop once and Save it, so the editor graph is stored.
- **Cop Blueprints:**
  - `BP_Cop` uses BT_Cop and Role Havaldar.
  - New Blueprint children of it: `BP_Cop_GuardLathi`, and `BP_Cop_GuardPistol` (GunData `DA_Weapon_Pistol_Cop`, 10 damage).
- **Witness:** `BP_Witness` is now a real Blueprint child of `BP_NPC_Civ`. The two L_Lane witnesses were swapped, keeping their labels and lines.
- **Self-defense controller:** `BP_NPC` and `BP_NPC_Civ` use `HVNPCAIController`. `BP_Bhai` has `bSelfDefense` off.
- **Tuning:** `DA_PoliceTuning.BackupClass` is set to `BP_Cop`.
- **L_Lane** (tag `HVPoliceV2`, folder `Gameplay/PoliceV2`):
  - `HV_PatrolRoute`, through your `HV_Patrol_1..6`
  - `HV_PoliceSpawn`, at `HV_Police`
  - `HV_PoliceZone`, at `HV_Spot_Chowki`, 15 m
  - `HV_Guard_Lathi`, `HV_Guard_Pistol`
  - `HV_SafeSpot_1..3`

  Your own actors were not moved.

## Draft lines (need your OK, `Barks_Police.json`)
| Key | Line |
|---|---|
| Cop_Shout | Ae! Kya tamasha hai? Band kar ye sab! |
| Cop_Dispatch | Phone aaya hai. Chalo, dekhta hoon kya hua. |
| Cop_Combat | Police pe haath uthata hai? Maaro isko! |
| Cop_DrawGun | Haath upar! Warna goli maar dunga! |
| Cop_OfficerHit | Arre! Pakdo isko! |
| Wit_Beg | Maaf karo bhai, jaane do mujhe! |
| Wit_RunAway | Bachao! Bhaago yahan se! |
| Wit_Retry | Maine bhi dekha! Main police ko bulata hoon! |

Guard display name: **"Sipahi"**.

## Mobile notes
- Nothing runs every frame:
  - BT tasks tick at 10 Hz (`bTickIntervals`)
  - the sense service runs every 0.25 s ± 0.05, or 0.5 s when far and off-screen
  - decorators are event-driven
  - self-defense runs on a 10 Hz timer only while active
- No EQS, no AIPerception queries: one cone check + one line trace per sense.
- Up to 4 cops alive. L_Lane now has 3 placed cops + 1 possible backup, on top of the existing characters, which is already over the 8-character budget. Measure on the RMX3710.

## Fixes after the first test (2026-11-27)
1. **Pistol guard pose:** while he stands and shoots, he now uses the ALS **Aiming** rotation mode, so the two-hand pistol overlay raises and points at you. When he runs, the gun is lowered. The gun's overlay is forced on draw, and ALS's demo held-prop is cleared.
2. **Dispatched cop:** booth → look around `RespondLookTime` (3 s) → runs to the report's last-seen spot and searches (`bInvestigateAfterCall`). Spotting you (still matching) on the way or there → straight chase (`bChaseWhenSpottedOnCall`).

## Known risks
- **Pistol guard pose:** it uses the player's pistol data (fire montage, `VB RHS_ik_hand_gun` socket). Check the pose and muzzle direction on the ALS NPC.
- **Mission fight vs guards:** guards may see the Gupta fight if the shop is within their 15 m sight. Move the guards or shrink `CopSightRadius` if that is too harsh.
- **Spot placement:** `HV_Guard_Lathi` spawned near the route's first point, and the safe spots are guessed. Move them.
