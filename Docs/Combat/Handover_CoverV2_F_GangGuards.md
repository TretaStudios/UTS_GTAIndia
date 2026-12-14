# Handover — Cover v2 step F: Bhai's guards, grudge, Bhai war (2026-12-01)

Built (Win64 editor, succeeded). Scripts ran headless. Not play-tested yet.
Also in this build: the cover-facing fix (back to the wall, side picked from the character's own left/right) and `setup_cover_idle_anims.py` (yaw offsets 180, low_idle_right = anim_CoverDown_Idle_Right).

## What it does
- **Guards** (`BP_NPC_Gang`, GangRole Guard): stand still at the spot they were placed, facing the same way.
  - Cops in Chase/Combat within `GuardEngageRange` (20 m) of the post: they draw and fight from cover near the post.
  - When no cops are left, they holster, walk back and stand still again.
- **You hit a gang member** (punch or shot): only he hunts you, barking `Gang_Grudge`.
  - Guard: pistol, cover brain.
  - Follower (`BP_Gang_Ally`): fists (`bFollowerGrudgeUsesFists`).
  - He forgets after `GrudgeForgetTime` 20 s without a new hit, or past `GrudgeBreakDistance` 30 m. He barks `Gang_Forget`, then goes back to the post or to following you.
- **You hit Bhai** (`BP_MoneyBhai`, GangRole Boss): every gang member hunts you with guns. One of them barks `Gang_BhaiAttacked`. They never forget (`BhaiWarForgetTime` 0).
  - Bhai takes no damage (`bBossInvulnerable`).
- **Friendly fire:** only the player's hits on his own team count. NPC hits on their own team are still ignored.
  - Gang gunmen hold fire when the player (unless he is the target) or any teammate is near the line of fire.

## Files
- `Combat/HVHealthComponent.h/.cpp`:
  - `OnPlayerTeamHit` delegate, `bPlayerFriendlyFire`, `IsPlayerTeamHit`.
  - `CanBeHitBy` = punches from the player on his own team land. Soft-lock still uses `CanBeDamagedBy`, so it never turns you toward allies.
- `Combat/HVCombatComponent.cpp`: the melee hit uses `CanBeHitBy`.
- `AI/HVNPCCharacter.h/.cpp`:
  - `EHVGangRole` and `GangRole`.
  - BeginPlay turns on player friendly fire (Boss: only if not invulnerable) and reports hits to the gang.
- `Gangwar/HVGangAIController.h/.cpp`:
  - States Guard / Hunt / Return (appended).
  - Methods: `ReportPlayerAttack`, `StartGrudge`, `EndGrudge`, `ThinkGuard`, `TickGuardPost`, `TickHunt`, `TickFistHunt`, `TickGunFight`. Teammate line-of-fire check.
- `Gangwar/HVGangTuning.h`: sections **Guard** and **Grudge**, plus lines BarkGrudge, BarkBhaiAttacked and BarkForget.
- `Cover/HVShooterBrainComponent.h/.cpp`: `SetSearchAnchorPoint` and `ClearSearchAnchor`.
- `Content/Main/Data/Barks_Gang.json`: 3 new rows (your approved drafts).
- `Content/Main/Python/setup_gang_roles.py`: ran. The result is in `Saved/GangRoles.txt`.
  - BP_NPC_Gang = HVGangAIController + Guard + Gang. Its gun was already `DA_Weapon_Pistol` (full damage).
  - BP_Gang_Ally = Follower.
  - BP_MoneyBhai = Boss. It was already team Gang. Its controller stays HVNPCAIController.

## Notes / risks
- Bodyguards placed in the level are instances of `BP_NPC_Gang`. An instance with its own AI Controller Class override would keep the old idle controller. If one doesn't react, check that field.
- Guard pistol damage is the full player pistol (25). Change BP_NPC_Gang → Gun Data to `DA_Weapon_Pistol_Gang` for half damage.
- Killing a gang member: no extra consequence beyond the grudge (not asked).

## Test checklist
See `Checklist_Test_2026-12-01.md` section 8.
