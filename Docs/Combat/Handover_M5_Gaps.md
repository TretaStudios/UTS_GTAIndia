# Handover — M5 gaps: ally down/revive, ally damage x0.5, Phase 2 raid cops (2026-12-01)

**Build:** `GTAIndiaEditor Win64 Development` succeeded (editor closed). `setup_raid_cops.py` ran headless (log: `Saved/RaidCops.txt`). Not yet tested in the editor or on the phone. No commits (no git).

## Files changed
- `Combat/HVHealthComponent.*`: `bCanBeDowned`, `IsDowned`, `OnDowned`/`OnRevived`, `Revive()`, `ForceDown()`. Downed = 0 HP, no damage taken, not dead, no `OnDied`.
- `Core/HVCharacterBase.*`: `OutgoingDamageScale`, `IsDowned()`.
- `Combat/HVWeaponBase.cpp`, `Combat/HVCombatComponent.cpp`: damage multiplied by the shooter's `OutgoingDamageScale`.
- `AI/HVNPCCharacter.*`: `EnterDowned()` / `ExitDowned()` and `bDownedUseInjuredOverlay`. The pose is holster, crouch and the ALS Injured overlay. Bullets and sight traces pass through, and he unregisters from AI sight.
- `Gangwar/HVGangAIController.*`: `Down` appended to `EHVGangState`, `ReviveNow()`, `GetReviveTimeLeft()`. Followers get `bCanBeDowned` and the damage scale on possess. `PickTarget` skips downed targets and also finds raid cops.
- `Gangwar/HVGangTuning.h`: `bFollowersCanBeDowned`, `ReviveTime` 10, `ReviveHealthFraction` 0.5, `FollowerDamageScale` 0.5.
- `Core/HVGameMode.h`: `RaidTuning` slot.
- `Cover/HVCoverDevMenu.cpp`: Cover tab, new "Gang / Raid" section.
- **New:** `AI/HVTargetSelectorComponent.*`, `Gangwar/HVRaidCopAIController.*`, `Gangwar/HVRaidTuning.*`, `Content/Main/Python/setup_raid_cops.py`.
- Not touched: `Police/*`, `BT_Cop`.

## Assets made by the script
- `/Game/Main/Data/DA_RaidTuning` (targeting, bursts, first-shot grace, lose-sight 6 s, search 8 s, `RaidCopClass`). Set on `BP_HVGameMode` → Raid Tuning.
- `/Game/Main/Blueprint/Character/NPC/BP_Cop_Raid`: child of `BP_NPC`, Police team, `DA_Weapon_Pistol_Cop` (10 damage), AI controller = `HVRaidCopAIController`.
- `DA_Weapon_Pistol_Gang` damage 12.5 → 25. Ally ×0.5 now comes from `DA_GangTuning.FollowerDamageScale`; halving both would give ×0.25.

## Deviations from the plan
- Allies' target picking now also finds raid cops. The Phase 1b-only lookup would have ignored them. They count as fighting only in the raid Fight state.
- The pistol asset is `DA_Weapon_Pistol_Cop`, not `DA_Weapon_Cop`.
- The engage range lives in `FHVTargetingTuning.MaxRange`.
- The raid cop is dormant until `Activate()`. A hit or `bActivateOnPossess` also wakes it.
- `ABP_HVNPC` still has Injured layer references (checked by name scan, not played). If the pose looks wrong, untick `bDownedUseInjuredOverlay` on `BP_Gang_Ally`.

## Editor steps
1. Open the editor and the `L_Basti` map. `DA_GangTuning` now shows a "Down" section (`ReviveTime` is adjustable).
2. Make sure `DA_GangTuning` → Ally Class is set (it was already).
3. Dev menu (Home) → Cover tab → "Gang / Raid".

## Test checklist
1. Spawn 2 allies and 3 raid cops (SPAWN, 15 m ahead each press). Cops take cover and shoot an ally who stands closer than you. The info row shows the target switching, but not faster than every 3 s.
2. An ally at 0 HP, or DOWN: the pose is crouch + injured and he has no gun and doesn't move. Cops stop shooting him. After 10 s he gets up at 50% HP and follows or fights again. The ally row shows "Down 7s".
3. REVIVE and DOWN work. Allies never disappear.
4. Ally kills take about twice as long as yours.
5. Hide from all raid cops for longer than 6 s: they search your last spot, then go Idle.
6. Phase 1b is unchanged: the havaldar patrol, chase, arrest and BT_Cop cops.
7. Phone: 2 allies + 4 cops at 30 fps, game thread under 20 ms.

## Addendum A (2026-12-01): ally respawn (built and checked in-engine by the user, 2026-12-01)
- `DA_GangTuning` -> Down: `DownStyle` (Respawn default / CrouchInjured), `DownHideDelay` 3, `RespawnDistance` 800..1500, `RespawnHealthFraction` 1.0, `RespawnTries` 8. `ReviveTime` is counted from going down.
- `AHVNPCCharacter`: `EnterDowned` ragdolls (ALS `RagdollStart`; no OnDied / NotifyKill / lifespan), `HideDownedBody` after the delay, `RespawnAt(Location, Rotation)` (physics off, `RagdollEnd`, get-up montage stopped, mesh re-attached at its stored relative transform, teleport, Grounded, cheap NPC settings back). `ExitDowned` re-enables sight and collision and draws the gun.
- `AHVGangAIController::ReviveNow` / `FindRespawnPoint`: a NavMesh spot 8-15 m behind the camera, outside the view cone or blocked from the camera; after `RespawnTries` misses it falls back to his original spot. State then goes to Follow.
- **Test:** an ally at 0 HP (or DOWN) ragdolls like a kill and disappears after about 3 s. About 10 s after going down he runs in from behind you, off-screen, at full health, gun in hand, and fights again. Repeat 3x: no T-pose, no sunken capsule, no duplicate ally. REVIVE does the same at once.

## Addendum B (2026-12-01): gang hunters can hurt the player (built and checked in-engine by the user, 2026-12-01)
- Cause: `UHVHealthComponent::CanBeDamagedBy` dropped every same-team hit, and the player and gang are both Gang.
- Fix: new virtual `AHVCharacterBase::IsHuntingActor(Victim)` (default false). `AHVNPCCharacter` asks `AHVGangAIController::IsHuntingActor` (grudge target == victim). `CanBeDamagedBy` lets a same-team hit through only if the causer hunts the owner. All other same-team hits stay ignored.
- `DA_GangTuning` -> Grudge -> `bGrudgeFullDamage` (true): a hunting follower's `OutgoingDamageScale` is 1 from `StartGrudge`; it goes back to `FollowerDamageScale` at `EndGrudge` or when he is downed.
- **Test:** punch Bhai -> gang shots drop the player's health -> death fails the mission. Punch a follower -> his punches hurt until he forgets. Normal fights -> allies never hurt the player.

