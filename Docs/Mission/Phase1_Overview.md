# Phase 1 "Hafta" — Overview

Complete description of the finished Phase 1 mission. Details: `Handover.md` (files, test lists), `Architecture.md` (classes), `Plan.md` (decisions).
Test map: `L_Lane`. Game mode: `BP_HVGameMode` (holds `MissionData` = `DA_MissionPhase1`).

---

## 1. Story + player experience

| # | Beat | What the player sees / does |
|---|---|---|
| 1 | **Start** | HUD: objective "Bhai se baat karo", health bar, `₹ 300`. Walk to Bhai → prompt "Baat karo". |
| 2 | **Bhai briefs you** | Move/look locked, tap to advance. Objective → "Kirana dukaan se hafta vasool karo". |
| 3 | **Gupta's shop** | Talk to Gupta → choice: **Pyaar se maango** / **Dhamkao**. |
| 4 | **He refuses (both ways)** | Dialogue closes, Gupta walks at you and attacks. |
| 5 | **Fist fight** | Punch combo (3 hits). Orange "Gupta" bar under yours. Gupta hits back (5 dmg). |
| 6 | **Surrender** | At ≤ 30% HP he stops, says his line, **+₹2000** (₹ 2300). Objective → "Bhai ke paas wapas jao". He walks home. |
| 7 | **Back to Bhai** | 3 lines, toast "Pistol received", pistol pose on. Objective → "Raat ka intezaar karo". |

**Dialogue (approved, `Dialogue_Phase1.json`)**

1. *Bhai (3 lines, `Bhai_01–03`; tag `Mission_AcceptHafta`)*
   - Bhai: "Aa gaya, Bihari? Kaam ki baat sun."
   - Bhai: "Kirana wala Gupta do hafte se hafta nahi de raha."
   - Bhai: "Jaa, ₹2000 leke aa. Pyaar se de toh theek… warna tu samajhdaar hai."
   - Bhai (idle, step 2): "Abhi tak yahin hai? Jaa, Gupta ke paas!"
2. *Gupta* (`Shop_01`)
   - Gupta: "Haan bhai, kya chahiye?" → choices *Pyaar se maango* / *Dhamkao*.
   - Polite → Tu: "Gupta ji, Bhai ka hafta de do. Jhanjhat kyun karna?" → Gupta: "Kaunsa Bhai? Ek paisa nahi milega. Nikal!"
   - Threaten → Tu: "Hafta nikaal, warna dukaan nahi bachegi!" → Gupta: "Dhamki deta hai? Chhotu, Raju — maaro isko!"
   - Both end with tag `Shop_Refused` → fight starts.
3. *Surrender* (`Shop_Surrender`, tag `Hafta_Collected`)
   - Gupta: "Bas, bas! Mat maar… le, ₹2000."
   - Gupta (afterwards): "Aur kya chahiye ab? Jaa yahan se…"
4. *Return to Bhai* (`Bhai_R1–R3`, tag `Mission_HaftaComplete`)
   - Bhai: "Shabaash. Pehla kaam, saaf kaam."
   - Bhai: "Ye rakh — ab iski zaroorat padegi."
   - Bhai: "Aaj raat kuch bada hone wala hai."

---

## 2. Mission steps (`DA_MissionPhase1`)

| StepId | Objective text | Completes on event | Next |
|---|---|---|---|
| `TalkToBhai` | Bhai se baat karo | `Mission_AcceptHafta` | `CollectHafta` |
| `CollectHafta` | Kirana dukaan se hafta vasool karo | `Hafta_Collected` | `ReturnToBhai` |
| `ReturnToBhai` | Bhai ke paas wapas jao | `Mission_HaftaComplete` | `WaitForNight` |
| `WaitForNight` | Raat ka intezaar karo | `Raid_Start` | `GangWar` |
| `GangWar` *(stub)* | Gang war (Phase 2 - coming later) | `Raid_Complete` | `Complete` |
| `Complete` *(stub)* | Mission complete | — | — |
| `Failed` | Mission failed | — | — |

`Shop_Refused` is posted too, but no step waits on it: it starts Gupta's fight.

---

## 3. Systems

- **Mission:** `UHVMissionSubsystem` (world subsystem) runs the steps from `UHVMissionDataAsset` (`HVMissionTypes.h`). `PostEvent(tag)` advances when the tag matches the current step. Also holds money (`AddMoney`, `TrySpend`), `FailMission()`, `RestartLevel()`. Fires `OnStepChanged`, `OnEventPosted`, `OnMoneyChanged`. `AHVGameMode` starts it in `StartPlay`.
- **Interaction:** `IHVInteractable` (`CanInteract`, `Interact`, `GetPromptText`). `UHVInteractionComponent` on the player scans every 0.1 s (200 cm), picks the nearest target in front, drives the HUD prompt and the touch TALK button.
- **Dialogue:** `UHVDialogueSubsystem` plays `DT_Dialogue_Phase1` (rows `FHVDialogueLine`). Supports choices, tap-to-advance, event tags posted to the mission. Locks move/look while open.
- **NPCs:** `AHVMissionNPC` (interactable; per-step `StepId → start row` map + idle row). `BP_Bhai` is a plain mission NPC. `AHVShopkeeper` (`BP_Shopkeeper`, "Gupta") states: **Idle → Refused → Fighting → Surrendered → Paid**. In Fighting he walks straight at you and attacks through the combat component. At ≤ `SurrenderHealthFraction` he surrenders (stops, line, `Hafta_Collected`, +₹2000), then returns home and restores his facing.
- **Health:** `UHVHealthComponent`: team, no friendly fire, regen (4 s delay, 25/s on the player), `OnHealthChanged`, `OnDied`. On the player and the mission NPCs. Player death → `FailMission()`.
- **Melee combat:** `UHVCombatComponent` + `UHVMeleeDataAsset` (`HVMeleeData.h`).
  - 3-hit combo from montages; 0.3 s input buffer; combo resets after 0.6 s idle.
  - Timed hit sphere (no anim notifies: `HitTime`/`Reach`/`Radius` per attack).
  - Soft lock-on (turns toward the nearest enemy in a cone).
  - Hit-stop (brief time dilation), knockback shove, stagger (cancels the victim's swing), per-attack `VictimHitReact`.
  - Code-made camera shake: swing / landing / being hit. Only the player's camera shakes.
  - Enemy health bar on the HUD (name + bar, 5 s).
  - `AHVPlayerCharacter::Punch()`; Gupta uses the same component with `DA_Melee_Gupta`.
- **Money:** lives on the player pawn; the mission subsystem forwards to it. Start ₹300, hafta +₹2000.
- **Pistol flag:** `bHasPistol` + `GivePistol()` → ALS overlay `PistolOneHanded` + HUD toast. Triggered by `Mission_HaftaComplete`. No weapon yet.
- **Fail / restart:** death → `Failed` step → ragdoll → end screen "Mission Failed" + Restart → level reloads, mission restarts at step 1.
- **UI (C++-built widgets):** `UHVHUDWidget` (objective, money, health bar, enemy bar, interact prompt, toast), `UHVSubtitleWidget` (speaker + line + 2 choice buttons), `UHVEndScreenWidget` (fail + Restart). Set `HUDClass`/`SubtitleClass`/`EndScreenClass` on the controller to swap in WBPs later.
- **Touch:** `WBP_HVTouchControls` has `PunchButton` (always) and `InteractButton` (TALK, only near an NPC). Tap anywhere advances a dialogue line.
- **Dev menu (Home):**
  - **Mission** tab: current step, jump step, post events, +₹500, force surrender, give pistol, fail.
  - **Combat** tab: draw hit sphere, hit-stop toggle, Punch, live combo/attacking/staggered state.
- **Headgear data:** `DA_Headgear` rows `{Id, DisplayName, Mesh, Offset}`, assigned to `BP_HVPlayer.HeadgearSet`. A new row joins the F6 / HELMET cycle with no code. `FHVAppearance.Headgear` is an `FName` id.

---

## 4. Designer tunables

| Asset / property | What it does | Default |
|---|---|---|
| `DA_MissionPhase1` > `Steps` | Step ids, objective text, complete-event, next | table in §2 |
| `DA_MissionPhase1` > `StartMoney` / `HaftaAmount` | Starting cash / reward | 300 / 2000 |
| `DA_MissionPhase1` > `SurrenderHealthFraction` | HP fraction for the surrender | 0.3 |
| `BP_Bhai` / `BP_Shopkeeper` > dialogue map + `IdleRow` | Which row plays at which step | see `setup_mission_assets.py` |
| `BP_Shopkeeper` > `AttackInterval` | Gupta's attack pacing | 1.5 s |
| `BP_Shopkeeper` > `AttackRange` / `TurnSpeed` | Reach / turn rate | 170 cm / 8 |
| `BP_Shopkeeper` > `bReturnHomeAfterPaying` / `HomeTolerance` / `ReturnTimeout` | Walk home after paying | true / 60 cm / 12 s |
| `DA_Melee_*` > `Attacks[i]`: `Montage`, `PlayRate`, `Damage` | Per-attack montage, speed, damage | player 15/15/20; Gupta 5 (2 attacks, rate 0.9) |
| `Attacks[i]` > `HitTime` | Seconds into the montage when the hit lands | 0.3 (struct default; user-tuned in `DA_Melee_Player`) |
| `Attacks[i]` > `ChainOpenTime` | When the next attack may start | 0.45 s |
| `Attacks[i]` > `Radius` / `Reach` | Hit sphere size / distance | 90 / 100 cm (`Reach` user-tuned) |
| `Attacks[i]` > `KnockbackImpulse` | Shove on the victim | 250 |
| `Attacks[i]` > `VictimHitReact` | Victim montage for this attack (empty = victim's own) | none |
| `DA_Melee_*` > `BufferTime` / `ComboResetTime` | Input buffer / combo reset | 0.3 s / 0.6 s |
| `DA_Melee_*` > `StaggerTime` + `HitReactMontage` | Stagger length / default react | 0.3 s / none |
| `DA_Melee_*` > `HitStopTime` / `HitStopDilation` | Hit-stop length / time scale | 0.06 s / 0.05 |
| `DA_Melee_*` > `SoftLockRange` / `SoftLockHalfAngle` | Lock-on reach / cone | 300 cm / 60° |
| `DA_Melee_*` > `bLockMovementWhileAttacking` | No walking mid-punch | true |
| `DA_Melee_*` > Camera: `AttackShake` / `HitShake` / `DamageShake` + `…Scale` | Shake classes and strength (0 = off) | code-made shakes, Scale 1 |
| `DA_Headgear` rows | Hats in the cycle | Helmet, Cap |
| `UHVHUDWidget` > `EnemyBarSeconds` / `MoneyPrefix` / `FontSize` | Enemy bar time, ₹ prefix, font | 5 s / `₹ ` / 22 |
| `UHVHealthComponent` (BP) | Max HP, regen delay / rate | player 100, 4 s, 25/s |

---

## 5. Controls

| Action | Keyboard / mouse | Gamepad | Touch |
|---|---|---|---|
| Interact / advance dialogue | **F** | Bottom face | TALK button (near NPC); tap anywhere to advance |
| Punch | **Left mouse** | Right face | PUNCH button |
| Move / look | WASD / mouse | Sticks | Left joystick / drag right side |
| Jump, crouch, sprint, aim | as ALS | as ALS | JUMP / CROUCH / SPRINT / AIM buttons |
| Appearance debug | F5 shirt, F6 headgear, F7 gamchha | — | SHIRT / HELMET / FACE buttons |
| Dev menu | **Home** | Special Right | DEV button (top-right) |

---

## 6. Status

**User play-tested and passed 2026-11-26, including the manual DefaultSlot step and HitTime/Reach tuning.**

Known placeholders:
- **No goons.** Gupta fights alone (his line still calls Chhotu and Raju).
- **Straight-line chase.** Gupta uses no navmesh.
- **No checkpoint.** Restart reloads the level.
- **Pistol is a flag only.** Overlay pose and toast, no weapon.
- **`GangWar` / `Complete` are stub steps.** English text; nothing completes them. The dev menu can post `Raid_Start`.
- **Step 1 text** "Bhai se baat karo" (and the stub texts) were not in the approved draft.
- No hit-react montages assigned yet; widgets are still C++-built (no WBPs).

---

## 7. What comes next

- **M3 Pistol:** real weapon, aim assist, crosshair, ammo HUD (replaces the pistol flag).
- **M4 Cover:** soft cover, regen tuning, cover icon.
- **M5 AI:** shooter-mode cops and allies, cover points, peek tokens; melee AI for goons.
- **M6 Gang war:** encounter manager, zones, checkpoints, getaway van, end card.
- **M7 leftovers:** shop goons, checkpoint after the hafta, Phase 1 polish.
- **M8 Police memory:** witnesses, phone booth, cop AI, tea stall, wanted HUD.
- **M9 Link + polish:** heat → raid size and Bhai's intro line, night switch, device pass, APK.
