# Handover — HUD health bars + countdown safety net (2026-12-03)

**Problem:** `WBP_HVHUD` has a Designer layout, so the C++ `BuildLayout()` never runs. The WBP lacks `BossBar`, `BossNameText` and `CountdownText`, so the boss bar and the next-mission countdown never showed.

**Fix (C++ only, `UI/HVHUDWidget.h/.cpp`):**
- One builder per block: `BuildCountdown`, `BuildEnemyBar`, `BuildBossBar`. `BuildLayout` uses them.
- `AddMissingWidgets()` runs in `NativeConstruct`. A block missing from the Designer layout gets the code-built one, added to the WBP's root Canvas Panel.
  - If only half of a pair exists (e.g. `BossBar` without `BossNameText`), that half is collapsed and the whole pair is rebuilt.
  - The log says which block was added.
- The enemy bar only moves under the boss bar when it's code-built. A Designer-placed bar stays where you put it.

**New tunables (WBP_HVHUD → Class Defaults):**
- `Hafta|UI` → `bAddMissingWidgets`. Off = use only what the Designer layout has.
- `Hafta|UI|EnemyBar` → `EnemyBarTop`, `EnemyBarGap`, `EnemyBarSize`, `EnemyBarColor`, `EnemyNameColor`.
- `Hafta|UI|BossBar` → `BossNameColor`. The existing `BossBarTop`, `BossBarGap`, `BossBarSize`, `BossEnemyColor` and `BossAllyColor` still apply.

**How each health bar is driven (the same pipeline for all three):**

| Who | Bar | Data |
|---|---|---|
| Gupta (shopkeeper) | Boss bar (red) | Fight step → `BossTargetId = MT_Gupta` |
| Main Bhai | Boss bar (green, Team Gang) | Escort / gang-war steps → `BossTargetId = MT_MoneyBhai` |
| Goons, cops, other enemies | Enemy bar (shows for `EnemyBarSeconds` after a hit) | Automatic |

- **Name:** `BossNameOverride` on the step, else the character's `DisplayName`.
- **Duplicates:** if the enemy you hit is the boss, the small bar hides.

**Root must be a Canvas Panel.** If it isn't, a warning is logged and nothing is added.

## Test checklist
1. Build (editor closed), open L_Basti, PIE.
2. Output Log shows "added code-built BossNameText/BossBar" and "...CountdownText".
3. Mission 1, Gupta fight step with `BossTargetId=MT_Gupta`: a red boss bar with his name. Hitting him doesn't show the small bar too.
4. Hit a goon: the small orange enemy bar shows for 5 s, below the boss bar (shifted by `EnemyBarShiftUnderBoss`).
5. After Mission 1: the countdown plate shows in the objective slot and ticks down.
6. Gang war, escort step: Bhai's green bar shows. It hides when he's downed and returns when he revives.
7. Change `BossBarSize` / `EnemyBarColor` in WBP_HVHUD class defaults → PIE reflects it.
8. Untick `bAddMissingWidgets` → the bars and countdown disappear again (proves the WBP still lacks them).
9. Repackage the APK and check on the phone.
