# Handover: Improvements group (a): HUD countdown, boss bar, screen markers, alerts, friendly fire

Plan: `Docs/Plan_Improvements_2026-12-03.md`, packages A1–A5. Date: 2026-12-03. Nothing has been committed.

**Build status**
- A1 + A2 compiled together. The editor was open when A1 was ready, so it couldn't be built alone.
- A3 compiled on its own; that build already included the alert subsystem.
- A4 and A5 build: see **Status** at the end.

**Ponytail skill:** it wasn't available in this worker session. The code follows plan §0 by hand:
- tunables are EditAnywhere/BlueprintReadWrite under `Hafta|...`
- every enum and UPROPERTY change is an append
- no Hinglish in C++
- teaching comments include BP equivalents

## What changed

Paths are under `Source/GTAIndia/Main/`.

| File | Change |
|---|---|
| `Core/HVMissionTypes.h` | **Appended:** `FHVMissionStep::BossTargetId`, `BossNameOverride`; `UHVMissionDataAsset::NextMissionCountdownFormat` |
| `Core/HVMissionSubsystem.h/.cpp` | `GetNextMissionPreviewTitle()`: NextMission's `StartBannerTitle`, else `MissionTitle`. Loads once per mission and caches the result. |
| `Core/HVGameMode.h` | New slot `MarkerStyles` (`UHVScreenMarkerStyleSet`, category Hafta\|UI) |
| `UI/HVHUDWidget.h/.cpp` | A1 countdown plate in the objective slot. A2 boss bar (the small enemy bar hides when it shows the same actor, and moves down otherwise). A3/A4 pooled screen-marker layer. Dev-menu rows. New BlueprintNativeEvents: `OnNextMissionCountdown`, `OnBossChanged`. New BindWidgetOptional slots: `CountdownText`, `BossNameText`, `BossBar`. |
| `UI/HVScreenMarkerTypes.h` (new) | `FHVScreenMarkerStyle` and `UHVScreenMarkerStyleSet` (DA_ScreenMarkers) |
| `UI/HVScreenMarkerWidget.h/.cpp` (new) | One marker: icon, "19 M" text, edge arrow. Moved with render transforms only. |
| `UI/HVAlertMarkerSubsystem.h/.cpp` (new) | World subsystem `AddAlert(Target, StyleId) → Handle`, `RemoveAlert`, `RemoveAlertsFor`. Targets are weak pointers, removed automatically when destroyed. |
| `UI/HVWitnessAlertBridge.h/.cpp` (new) | World subsystem that binds every witness's `OnStateChanged` and re-scans `GetWitnesses()` every 1 s. **No `Police/*` edits.** |
| `Phase1/HVMarkerLookup.h/.cpp` (new) | `UHVMarkerLookup::FindMarkerActor(Id, bNeedsHealth)`: a marker-point id, else an actor tag |
| `Phase1/HVMissionMarker.h/.cpp` | Public `GetCurrentTarget(FVector&)`, `bShowWorldMesh` + `SetShowWorldMesh()`, dev-menu row |
| `AI/HVNPCCharacter.h/.cpp` | Per-NPC friendly-fire state (`LastFriendlyFireBarkTime`, `FriendlyFireHitTimes`), `ResetFriendlyFireState()`, `RefreshPlayerFriendlyFire()`. BeginPlay now uses `bFriendlyFireDamage`. |
| `Gangwar/HVGangAIController.h/.cpp` | Static `HandleFriendlyFire(Victim, Player)` (the bark, hit count and war logic). `ResetForRestart()` also resets the NPC's friendly-fire state. |
| `Gangwar/HVGangTuning.h` | **Appended** section `Hafta\|Gang\|FriendlyFire`: `bFriendlyFireDamage` (false), `bPersonalGrudgeOnFriendlyFire` (false), `FriendlyFireBarkCooldown` (4), `FriendlyFireBarkRows`, `BhaiFriendlyFireBarkRow`, `BhaiWarningBarkRow`, `BhaiWarHitCount` (4), `BhaiWarHitWindow` (6) |
| `Content/Main/Data/Barks_Gang.json` | Five new rows (see Lines) |
| `Content/Main/Python/setup_improvements_hud.py` (new) | Creates and fills the assets (see Editor steps) |

`Combat/*`, weapon, hit-react, `Police/*` and `HVHealthComponent` are untouched. `BT_Cop` was not opened.

## How it works (short)

### A1: next-mission countdown
- The HUD polls `GetNextMissionWaitLeft()` at 10 Hz. If the value is ≥ 0 and the mission has a `NextMissionCountdownFormat`, it shows `{Title} — {Time} mein` in the objective slot, on a dark plate.
- `{Time}` is `m:ss`. The objective text hides while the countdown shows.
- The event fires only when the text changes, so about once a second.

### A2: boss bar
- On `OnStepChanged` (and once at construct), the HUD reads the step's `BossTargetId` and resolves it with `UHVMarkerLookup`. If the actor isn't found, it retries once a second.
- **Name:** `BossNameOverride`, else `DisplayName`.
- **Colour:** green if `Team == Gang`, else red.
- **Hidden** when the actor is dead **or downed**, which is Bhai's raid "death".
- The old enemy bar hides while it targets the same actor. Otherwise it moves down by `EnemyBarShiftUnderBoss`.

### A3: screen markers
- **Pool:** a pool of `UHVScreenMarkerWidget` lives in the HUD canvas. It grows to the most markers ever shown at once (1 + MaxVisibleAlerts) and is then reused.
- **Projection:** runs every `DA_ScreenMarkers.UpdateInterval` (0.04 s, which is 25 Hz). It moves markers with `SetRenderTranslation` and sets `SetRenderOpacity`. Neither causes a per-frame layout pass.
- **Text and brushes** change only when the whole-metre value or the style changes.
- **Off screen or behind the camera:** the marker clamps to the screen edge (with `EdgeMargin`), and the arrow points toward the target.
- **Fade:** fully visible at `FadeNear` (300 cm), gone at half of that.
- **Destination:** comes from `AHVMissionMarker::GetCurrentTarget()`. It's live, so it also follows a walking target, and it's hidden while the clean gate blocks the step.

### A4: alerts
- The HUD draws `UHVAlertMarkerSubsystem::GetAlerts()` from the same pool: nearest first, at most `MaxVisibleAlerts` (6).
- The bridge maps a witness state to a style through `DA_ScreenMarkers.WitnessStateStyles`: Witnessed / RunningToPhone / Calling → "Alert". Any other state (Silenced, Reported, Holding, Cowering …) removes the alert.
- The CallBar is unchanged. The alert style's `WorldOffset` Z of 200 puts it above the call bar (Z 120).

### A5: friendly fire
- **Damage:** `HVHealthComponent` broadcasts `OnPlayerTeamHit` **before** it checks `bPlayerFriendlyFire`. The NPC runs `HandleFriendlyFire` first and then `RefreshPlayerFriendlyFire`, so the flag is correct for that very hit:
  - `bFriendlyFireDamage` (Bhai: also needs `!bBossInvulnerable`), **or**
  - "his gang AI is hunting the player". This keeps you able to fight back in a grudge or the war.
- **Only player-team hits are gated.** Cops still damage and down Bhai and the allies (raid constraint 3).
- **Gang member hit:**
  - one random bark from `FriendlyFireBarkRows`, with a 4 s cooldown per NPC
  - no grudge unless `bPersonalGrudgeOnFriendlyFire` is on
  - the flinch comes from the existing hit react
- **Bhai hit:** hits within 6 s are counted.
  - Hits 1–2: `Bhai_FriendlyFire` (with the cooldown).
  - Hit 3: `Bhai_FFWarning` (always plays).
  - Hit 4: the existing `ReportPlayerAttack` boss path, so the whole gang hunts the player.
- **Raid fail path (constraint 1):** in the raid, the war ends the run the same way as before.
  - The ally hunts you. Your death calls `FailMission()`, which calls `FailMissionWithReason(Died)`.
  - So the encounter's RestartOverride ("Adde se dobara") still restarts in place.
  - Bhai being downed by cops still calls `FailMissionWithReason(BhaiDied)` in `HVEncounterManager` (unchanged).
  - No new fail path was added.
- **Restart (constraint 2):** `AHVGangAIController::ResetForRestart()` calls `NPC->ResetFriendlyFireState()`. That clears the hit times and the bark cooldown and sets the damage flag back to the tuning value. The encounter calls it on Bhai and the ally at each raid restart.
- **Phase 1 Bhai:** he keeps his story controller. The state lives on `AHVNPCCharacter`, so the bark and count logic works there too.

## Lines for Ankush to approve

Drafts. They live only in the JSON and assets.

| Where | Row / field | Line |
|---|---|---|
| DA_MissionPhase1 (and any mission with a NextMission) | `NextMissionCountdownFormat` | `{Title} — {Time} mein` |
| DT_Barks_Gang | Gang_FriendlyFire_1 | Arre! Apne aadmi pe chala raha hai? |
| DT_Barks_Gang | Gang_FriendlyFire_2 | Dekh ke, bhai! Main tere saath hoon! |
| DT_Barks_Gang | Gang_FriendlyFire_3 | Haath sambhal ke! |
| DT_Barks_Gang | Bhai_FriendlyFire | Dimaag kharab hai kya? Dushman udhar hai! |
| DT_Barks_Gang | Bhai_FFWarning | Ek aur baar... phir dekh! |
| DA_ScreenMarkers | `DistanceFormat` (both styles) | `{Meters} M` |

## Art (needs approval)

- `DA_ScreenMarkers` icons are **empty**: no engine texture is a hexagon or a waypoint arrow.
- With no icon, the C++ draws a tinted placeholder: a round shape for the icon and a diamond for the edge arrow.
- For the reference look, approve or provide a white hexagon texture (about 64 px) and a white arrow (pointing right), then set `Icon` / `ArrowIcon` on the "Destination" and "Alert" styles. Nothing else changes.

## Editor steps

1. Close the editor, then build:
   `Build.bat GTAIndiaEditor Win64 Development -Project=... -WaitMutex -NoHotReload`
2. Run the setup script headless. It's re-runnable and doesn't overwrite your edited texts or styles unless `FORCE = True`:
   `UnrealEditor-Cmd.exe "D:\Naresh\UnrealProject\GTAIndia\GTAIndia.uproject" -run=pythonscript -script="D:\Naresh\UnrealProject\GTAIndia\Content\Main\Python\setup_improvements_hud.py" -unattended -nosplash -nullrhi`
3. The script does the following. Check its `HVIMPROVE` log lines.
   - Creates `/Game/Main/Data/DA_ScreenMarkers` and sets `BP_HVGameMode → Marker Styles`.
   - Sets `NextMissionCountdownFormat` on chained missions.
   - Sets `BossTargetId` on Gupta's fight step (`CollectHafta`, unless a dedicated fight step exists) = "Gupta", and on `DA_Mission_GangWar.EscortToVan` = "Bhai".
   - Re-imports `DT_Barks_Gang` and logs the `DA_GangTuning` friendly-fire values.
   - Checks that a character with marker id or tag "Gupta" / "Bhai" exists in L_Basti. The level is not saved.
4. **Caution:** `setup_raid_encounter.py` rebuilds the GangWar steps from scratch. If you run it again, run `setup_improvements_hud.py` afterwards, or `BossTargetId` on `EscortToVan` is lost.
5. Optional tuning:
   - `DA_ScreenMarkers`: colours, sizes, `FadeNear`, `UpdateInterval`, `MaxVisibleAlerts`
   - `DA_GangTuning → Friendly Fire`
   - `WBP` / HUD defaults: `bShowDestinationMarker`, `BossBar*`
6. Dev menu → **Mission → Markers** has these rows: "Screen destination marker", "Alert markers", "3D circle marker", "Markers drawn".

## In-engine test checklist

These are plan Verification items 1–5 and 9, plus the raid constraints.

1. **Countdown:**
   - After Mission 1 passes, "<Gang war title> — 1:2x mein" counts down at the top centre, and the objective is hidden while it shows.
   - It vanishes when the chain starts.
   - A mission with no `NextMission`, or an empty format, shows no bar.
2. **Boss bar:**
   - In the Gupta step, the wide top bar says "Gupta" with HP, in red. The small enemy bar doesn't double it.
   - In the raid escort, it shows "Bhai" in green and drops when he's hit.
   - When Bhai is downed, the bar hides and the BHAI MARA GAYA fail plays.
3. **Destination marker:**
   - The icon shows "N M" above it, and the number shrinks as you walk.
   - Turn away: it sticks to the screen edge and the arrow points to the target.
   - It fades out within ~3 m.
   - The dev-menu toggles hide the screen marker and the 3D circle separately.
   - It's hidden while the clean gate blocks the step.
4. **Alerts:**
   - A witness sees a crime → an orange pulsing icon over his head.
   - Several witnesses → several icons (at most 6, nearest first).
   - Intercept the runner → his icon goes. Reported → the icons go.
   - A late-spawned witness's icon may appear up to 1 s late.
5. **Friendly fire:**
   - Shoot or punch the ally: no HP loss, a flinch, at most one bark per 4 s, no grudge.
   - Hit Bhai: hits 1–2 bark `Bhai_FriendlyFire` (cooldown), hit 3 barks the warning, and a 4th within 6 s starts the Bhai war.
   - In the raid, the ally then hunts you and your death fails the run. Can you damage the hunting ally back? (You should.)
   - Turning `bFriendlyFireDamage` on brings damage back.
6. **Raid constraints:**
   - Cops still damage and down Bhai, even with friendly fire off.
   - After a Bhai-war fail, "Adde se dobara" restarts in place.
   - After the restart, hitting Bhai starts counting from 0 again: the first hit barks `Bhai_FriendlyFire`, not the warning.
7. **Phone perf (RMX3710):** 30 fps with 3+ alerts and the destination marker on screen. Note the `stat unit` Game and GPU numbers here.

## Status

**Build:** everything compiles.
- A1+A2: succeeded (89 s).
- A3 + the alert subsystem: succeeded (13 s).
- A4 + A5: compiled into `UnrealEditor-GTAIndia.dll` at 10:25:58, after the last source edit (10:20). The follow-up `Build.bat` run was up to date and succeeded.

**`setup_improvements_hud.py`:** ran headless on 2026-12-03 at 10:55. Result: 0 errors. The only warning is the `HVHapticEvent` Python name clash, which is in group (c)'s haptics files, not this work.
- `DA_ScreenMarkers` was created with the Destination and Alert styles. Witnessed, RunningToPhone and Calling map to Alert.
- `BP_HVGameMode.MarkerStyles` now points to `DA_ScreenMarkers`; the Blueprint compiled and saved.
- `DA_MissionPhase1.NextMissionCountdownFormat` is `{Title} — {Time} mein`, and its next mission is `DA_Mission_GangWar`.
- **BossTargetId `Gupta` → `DA_MissionPhase1.CollectHafta`.**
  - No step named `FightGupta`, `ShopFight` or `Fight` exists, so the script used its fallback.
  - Side effect: the boss bar appears as soon as CollectHafta starts, while you are still walking to the shop, not only during the fight.
  - If that looks wrong in the test, clear the id on CollectHafta and set it on a dedicated fight step later.
- **BossTargetId `Bhai` → `DA_Mission_GangWar.EscortToVan`.**
- `DT_Barks_Gang` re-imported with 16 rows, including the 5 new friendly-fire rows.
- `DA_GangTuning` friendly-fire values are the defaults: damage off, personal grudge off, 4 s cooldown, war after 4 hits within 6 s.
- In L_Basti, the id `Gupta` resolves to `HV_Shopkeeper` and `Bhai` resolves to `BP_MoneyBhai`. The level was not saved.

**Not done:** nothing has been tested in the editor or on the phone yet; run checklist items 1–7 above. Ankush still has to approve the 5 bark lines and the `{Title} — {Time} mein` format. Nothing is committed.
