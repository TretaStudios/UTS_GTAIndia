# Police and Gang
_GTAIndia designer guide · AI, wanted system, spawning, raid, tuning_

## Overview
Two phases. **Phase 1b**: street police react to your crimes (wanted/heat). **Phase 2 raid**: gang war — police waves vs you, Bhai and gang allies. Both run on C++ AI; designers tune data assets and place markers.

## Police
### Classes
```flow
AHVNPCCharacter -> AHVCop -> BP_Cop -> BP_Cop_GuardLathi / BP_Cop_GuardPistol
| BPs: Content/Main/Blueprint/Character/NPC/Police. AI: Blueprint/Police/AI/BT_Cop + BB_Cop
```
Each cop has a **Role** (Havaldar / Guard) and a **Personality** (Strict / Lazy / Greedy, random at start).

### AI states
```flow
AtChowki / Patrol -> Suspicious -> Questioning -> Chase -> Arresting
Crime level 3+ -> Combat -> Search -> back to Patrol
| Also: Watching, Bribed, Guarding, Responding. Controller decides; BT only picks the branch
```
Level 1–2 crime: roll between shout / warn / takedown (by personality). Level 3+: combat. Lathi cops share a melee token; pistol cop uses cover.

### Wanted flow
```flow
Crime (punch, kill, gunshot) -> Crime level 0-4 -> Witness runs to phone booth -> Call 5 s -> Dispatch cop
Dispatch -> Free havaldar nearby -> else backup spawn (max 4 cops) -> Arrest bar fills -> Arrested = mission fail
| Level drops one step every 45 s. Arrest: within 150 cm for 2.5 s
```

### Spawning (Phase 1b)
| Actor | Job |
|---|---|
| AHVPoliceSpawner | Spawns havaldar at start + backups |
| AHVPoliceSpawnPoint | Extra backup spawn spots |
| AHVPatrolRoute | Spline patrol (ping-pong, wait time) |
| AHVPoliceZone | +crime level inside (radius 1500) |
| AHVSafeSpot | Where civilians flee |
| BP_HVPhoneBooth | Where witnesses call |

### Police tuning — `DA_PoliceTuning` (Content/Main/Data, set on BP_HVGameMode)
| Setting | Default | Effect |
|---|---|---|
| CopSightRadius / CopFOV | 1500 / 75 | How far and wide cops see |
| Severity Punch / Kill / Gunshot / ShootOfficer | 1 / 2 / 3 / 4 | Crime level per act |
| Level1Weights / Level2Weights | 0.1/0.7/0.2, 0/0.15/0.85 | Shout / warn / takedown odds |
| CrimeLevelDecayTime | 45 s | Heat cooldown |
| TakedownStrikes | 3 | Warnings before takedown |
| ArrestRadius / ArrestHoldTime | 150 / 2.5 | Arrest bar |
| GunBurstShots / GunBurstPause | 2-4 / 1-2 s | Pistol cop rhythm |
| BribeCost | 500 | Bribe price |
| BarkTable | DT_Barks_Police | Cop lines |

## Gang and raid
### Roles
One controller, **AHVGangAIController**, drives every gang member. Role is set by `GangRole` on the NPC.

| BP (NPC/Gang) | Role |
|---|---|
| BP_Gang_Ally | Follower |
| BP_NPC_Gang | Guard |
| BP_MoneyBhai | Boss (Bhai) |
| NPC/BP_Cop_Raid | Raid cop (AHVRaidCopAIController) |

Gang states: Idle, Follow, Fight, Guard, Hunt, Return, Down, Escort. Raid cop: Idle, Fight, Search (targets player 60%, Bhai 0.5 weight).

### Raid flow
```flow
Event Raid_Start -> Encounter manager clears Phase 1 NPCs -> Guard near Bhai becomes ally -> Zone 1 cops spawn
Cops die -> Reinforce after 2 s (max 4 alive) -> Zone trigger -> Next zone -> Zone 3: van unlocks
Reach van with Bhai (600 cm) -> Raid_VanReached -> Mission passed
```
Cops per zone = number of markers tagged `Spawn.Police` + `zone:N` + `tier:base`.

### Gang tuning
| Asset | Key settings |
|---|---|
| DA_GangTuning | FollowDistance 350, EngageRange 2500, FollowerDamageScale 0.5, ReviveTime 10, BhaiWarHitCount 4 |
| DA_RaidTuning | Targeting, BurstShots, FirstShotGrace 1, LoseSightTime 6, RaidCopClass |
| DA_RaidEncounter | MaxAliveCops 4, ZoneCount 3, Bhai health 200, van unlock zone, restart mode |
| DA_CoverTuning | PeekTokensPerTeam 2, hide/peek time, cops use cover |

## How to
### New gang member variant
Child BP of `BP_NPC_Gang` or `BP_Gang_Ally`. Set GangRole, Team = Gang, GunData, AimSpreadScale, MaxHealth, AI Controller = HVGangAIController.

### Change cop accuracy / damage / health
- Accuracy: `AimSpreadScale` on the cop BP.
- Damage: `DA_Weapon_Pistol_Cop` (lathi: `DA_Melee_Cop`).
- Health: HealthComponent `MaxHealth` on the cop BP.

### Add a spawn / encounter
- Phase 1b: place an AHVPoliceSpawner or SpawnPoint on NavMesh.
- Raid: place TargetPoints tagged `Spawn.Police`, `zone:N`, `tier:base`, a Checkpoint marker, and an AHVZoneTrigger with ZoneIndex. Raise `ZoneCount` for more zones.

### Tune wanted escalation
`DA_PoliceTuning`: Severity values, Level weights, CrimeLevelDecayTime, TakedownStrikes, Arrest fields.

### Add cover
Drop an `AHVCoverVolume` (example: `Blueprint/Gameplay/Cover/MyHVCoverVolume`), build NavMesh, press **Generate Cover**. Or place AHVCoverPoint by hand, arrow facing the danger.

## Dev menu
Police tab (force report, crime level, dispatch, spawn backup, force state, sight cones), Raid tab (start, jump to zone, unlock van, kill cops, heal Bhai), Cover tab (draw points, spawn ally/raid cop).

## Watch out
> WARN: **Never open and save BT_Cop in the BT editor** — it wipes the nodes. Rebuild with `rebuild_cop_tree.py`. (`Police/Handover_v2.md` says the opposite; it is wrong.)

> WARN: Raid "Jump to zone" is hard-coded to zones 1-3.

> WARN: Phase 1b cops only target the player. DA_AmmoDrops does not exist; C++ defaults run.

> NOTE: Old handovers disagree with code (arrest 120/0.5 vs real 150/2.5; grudge default off). Python setup scripts use old BP paths.
