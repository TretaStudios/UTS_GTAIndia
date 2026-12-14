# Handover — Phase 1b "Heat" (M8 police memory + checkpoint save + BP-friendly widgets), 2026-11-27

Plan: `Plan.md` (+ `Plan_Save.md`, `Plan_Widgets.md`, `Lines_Draft.md`). Status: **built clean (editor closed), assets made and
L_Lane placed by script, all touched Blueprints compile. NOT play-tested in PIE or on the phone yet.**
Tea stall: out of scope (the F5/F6/F7 keys and SHIRT/HELMET/FACE buttons are the disguise for now).

## 1. What it does
- **Crime** = a punch that lands or any gunshot (`AHVPlayerCharacter::FlagCrimeOfType`). A gunshot is also *heard* within 30 m by witnesses / cop with a 60% chance each.
- **Witnesses (2):** the closest one who *saw* it cowers 1 s, shouts, runs to the PCO booth, calls for 5 s (orange bar over his head) and reports what he saw: < 8 m shirt + headgear + face, 8–15 m shirt + headgear, 15–25 m shirt. The other cowers, then flees.
  - Silenced: reach him (≤ 2 m) or swing a punch within 3 m of him while he runs / calls. A silenced witness never reports again.
- **HUD (top-right, under the money):** "WANTED" + eye + "Police ko pata hai: Laal shirt, bina helmet, chehra dekha hai", visible while a report exists. Eye: grey = report, yellow = a cop is onto you, red = takedown, blinking red = searching. Toasts on report / silence.
- **Havaldar:** at the chowki until a report → patrols (ping-pong over 4 points). Sees you with match ≥ 0.5 → "Ae, idhar aa!" → walks up → questioning dialogue: **Paise de do (₹500)** / **Kuch nahi kiya, saab** → watches you 5 s → warning → walks off (15 s cooldown).
  - **Strikes:** every encounter / violation = 1 strike. Violations: spotted matching again after a warning, a crime he sees / hears, running (> 4.5 m/s) while called or watched, walking off after "Ae, idhar aa".
  - Strike 2: 30% (50% on a full match) takedown, else last warning + more alert (sight × 1.3). Strike 3: takedown.
  - **Takedown:** runs at you, lathi swings (his fists for now, `DA_Melee_Cop`, 8 dmg), within 120 cm for 0.5 s = **arrest** → "Giraftaar!" end screen. Lose sight 6 s → searches the last-seen spot 8 s → patrol.
  - Bribe paid: ignores you 60 s. Too little money: "Jeb khaali hai?" and he watches you.
- **Checkpoint (disk):** "AfterHafta" is written after `Hafta_Collected` once no witness is mid-incident and no dialogue is open; "AfterPistol" after `Mission_HaftaComplete`. Police memory changes re-save it. Restart (arrest / death) reloads the level and restores: step, money, look, weapons, Gupta paid at home, police report, respawn at the checkpoint actor. Strikes reset. A packaged game continues from it on launch; a **new PIE session starts clean** (`BP_HVGameMode.bContinueFromSaveInEditor`).
- **Health bar:** top-left, green, 24 px padding (HUD `HealthBarPadding / Size / Color / BackColor`). Enemy bar stays top-centre.

## 2. Files
| File | Change |
|---|---|
| `Police/HVPoliceTuning.*` | **new** `UHVPoliceTuning` (DA_PoliceTuning): every §7 police value, strikes, gunshot, text pieces, bark rows; `DescribeProfile` |
| `Police/HVPoliceMemorySubsystem.*` | **new**: report / profile / heat / wanted state, crime + threat routing, runner pick, registry, save refresh |
| `Police/HVWitnessComponent.*` | **new**: witness state machine (10 Hz timer only during an incident) |
| `Police/HVPhoneBooth.*` | **new**: booth actor (engine cube, sign, CallPoint) |
| `Police/HVCop.*`, `Police/HVCopAIController.*` | **new**: cop pawn (patrol points, chowki) + enum state machine at 10 Hz |
| `Police/HVPoliceDevMenu.*` | **new**: dev menu **Police** tab |
| `Core/HVSaveGame.h`, `Core/HVSaveSubsystem.*`, `Core/HVCheckpoint.*` | **new**: checkpoint save / load (GameInstance subsystem, async write) |
| `Core/HVTypes.h` | + `EHVWantedState`, `EHVCrimeType` |
| `Core/HVGameMode.*` | + `PoliceTuning`, `bEnableCheckpoints`, `CheckpointEvents`, `bContinueFromSaveInEditor`; restore in `StartPlay` |
| `Core/HVMissionSubsystem.*`, `Core/HVMissionTypes.h` | + `FailMissionWithReason`, `GetFailReason`, `HVMissionFail`; data asset `FailTitles`, `RestartFromCheckpointText` |
| `Core/HVPlayerController.*` | + `WantedWidgetClass`, widget getters, Police tab registration |
| `Player/HVPlayerCharacter.*` | `FlagCrimeOfType` → police; punch swing → threat; `RestoreFromCheckpoint`. Weapon / ragdoll logic **unchanged** |
| `Phase1/HVShopkeeper.*` | + `RestorePaid()` |
| `Phase1/HVDialogueSubsystem.*` | + barks: `PlayBark`, `OnBarkShown`, `OnBarkEnded` (no input lock) |
| `UI/HVHUDWidget.*` | rewritten BP-friendly: BindWidgetOptional slots, `On…` BlueprintNativeEvents, getters, top-left green bar, wanted block, call bar |
| `UI/HVWantedWidget.*` | **new** wanted block (`EyeBrush` editable) |
| `UI/HVSubtitleWidget.*`, `UI/HVEndScreenWidget.*` | rewritten BP-friendly (+ barks; fail-reason title, checkpoint caption) |
| `UI/HVWeaponWheelWidget.*`, `UI/HVTouchControlsWidget.*`, `DevMenu/HVDevMenuWidget.*` | + BindWidgetOptional slots / BP hooks only; behaviour and `WBP_HVTouchControls` names unchanged |
| `Content/Main/Data/Barks_Police.json` | **new** lines (approved + 3 "Tu"/deny rows, see §5) |
| `Content/Main/Python/setup_police_assets.py` | **new** assets + L_Lane placement (re-runnable, tag `HVPolice`) |

## 3. Assets (made by `setup_police_assets.py`)
`/Game/Main/Data/DT_Barks_Police`, `/Game/Main/Data/DA_PoliceTuning`, `…/Mission/DA_Melee_Cop`, `NPC/BP_Cop`, `NPC/BP_Witness`, `/Game/Main/Blueprint/Police/BP_HVPhoneBooth`;
`BP_HVGameMode.PoliceTuning` set; `DA_MissionPhase1.FailTitles = {Arrested: "Giraftaar!"}`, `RestartFromCheckpointText = "Checkpoint se shuru karo"`.
**L_Lane:** `HV_Witness_1` (4150,-120), `HV_Witness_2` (4950,420), `HV_PhoneBooth` (3000,560), `HV_Havaldar` (6500,320) + `HV_CopPatrol_1..4`, `HV_Checkpoint_AfterHafta` (4300,0), `HV_Checkpoint_AfterPistol` (on the PlayerStart). The 8 test `BP_NPC*` stay (your decision).

## 4. Editor steps (you)
1. Open the project. Open **L_Lane**. Check the placed actors above sit on the floor and not inside props; nudge them (witnesses should face Gupta's shop, the booth's CallPoint (+X) should face the lane).
2. **Build → Build Paths** (NavMesh) once, so the runner / cop paths include the new spots.
3. Optional: select `HV_Havaldar` → Details → **Patrol Points** / **Loop Patrol** to change the route.
4. Optional art later: `BP_HVPhoneBooth` mesh, an eye texture in the HUD/Wanted `EyeBrush` (make a `WBP_` child of `HVWantedWidget` and set `WantedWidgetClass` on `BP_HVPlayerController`).
5. Tuning: `DA_PoliceTuning` (all numbers + texts), `BP_HVGameMode` (checkpoints), HUD bar values on a WBP child of `HVHUDWidget`.

## 5. Notes / caveats
- New lines not in the approved draft (please check): `Cop_BribeOffer` (Tu) "Saab, ye lo… ₹500. Chai-paani ke liye.", `Cop_DenyAnswer` (Tu) "Kuch nahi kiya, saab. Bas ghoom raha tha.", HUD `UnknownLookText` "hulia pata nahi", heading **"WANTED"** (alternative "Police ki nazar mein" — change `WantedHeading` in DA_PoliceTuning), witness DisplayName "Raahgir".
- Cower = ALS crouch; no cower / phone / lathi animations or meshes (art not made).
- Cop and witnesses use the existing ALS NPC body (`BP_NPC` / `BP_NPC_Civ` copies). Speed limits come from ALS gaits.
- With the 8 test NPCs kept, L_Lane has 13 animated characters (budget 8). If the phone drops below 30 fps, hide those first.
- If the player dies **before** the AfterHafta checkpoint, Restart is a full restart (same as before).
- The questioning dialogue uses the normal dialogue system (input locked while the choice is open). The two choices post `Police_Bribe` / `Police_Deny` as mission events.
- Not done: tea stall, gamchha mesh check, PlayArea placement, Phase 2 heat link (M9).

## 6. In-engine test checklist (L_Lane, PIE then phone)
Tip: dev menu (Home) → **Police** tab shows report / profile / match ratio / wanted state / cop state + strikes / witness states / checkpoint.

**M8 tests (plan §8)**
1. **No report → cop stays at the chowki.** Start, walk around without fighting: `HV_Havaldar` stands at his spot, no wanted block.
2. **Distance → description.** Fight Gupta standing near `HV_Witness_1` (< 8 m): HUD after the call shows shirt + headgear + face. Dev menu *Clear report* + *Clear save + restart*, then fight so the witness sees it from 15–25 m: shirt only. (Or use *Force report close / mid / far*.)
3. **Intercept the runner → no report.** Fight; run to the runner and touch him (≤ 2 m) before the bar fills: "Nahi bhai…" + toast "Gawah chup ho gaya.", no wanted block. Repeat with a punch swing near him instead: "Maaf karo bhai…".
4. **Report → HUD + patrol.** Let the call finish: toast, wanted block top-right (grey eye), cop says "Phone aaya hai…" and patrols the 4 points.
5. **Full match → takedown → arrest → fail → restart.** Get 3 strikes (or *Cop → Takedown chase*): red eye, lathi hits, arrest at 120 cm → "Chal, thane chal!" → **"Giraftaar!"** screen, button "Checkpoint se shuru karo" → respawn outside the shop with the ₹2000, Gupta paid, report still on the HUD.
6. **Partial match → suspicious → bribe.** Change one trait (F5 shirt) so the ratio is ~0.5–0.67: yellow eye, "Ae, idhar aa!", he walks up, dialogue → *Paise de do* → ₹500 gone, "Aaj maine kuch nahi dekha", he ignores you 60 s. With < ₹500: "Jeb khaali hai?".
7. **Changed shirt + headgear → ignored.** Change every known trait (ratio < 0.5 in the Police tab): he walks past you.
8. **Lose sight 6 s → search → patrol.** During a takedown break line of sight (around a building) for 6 s: blinking red eye, "Kahan gaya…", he goes to the last-seen spot, turns around 8 s, "Bhaag gaya…", back to patrol.

**Warning strikes (user rules)**
9. 1st encounter: question → deny → stand still or walk away calmly → "Chal, jaa…" (Warn1), cop leaves. Police tab: strikes 1.
10. Get spotted again after 15 s: strike 2 → either an early takedown (~30%) or questioning + "Phir se tu?…" (Warn2). Strike 3 → always takedown.
11. Sprint away while he walks up ("Ae! Sunai nahi deta kya?") or while he watches you → counts as a violation.
12. Punch someone in front of the cop → "Police! Ruk wahin!" + a strike (report filed by him even with no witness).
13. Gunshot (pistol) out of his sight but within 30 m: sometimes (60%) he hears it and searches the spot; witnesses sometimes shout "Goli chali!".

**Checkpoint / save**
14. Collect the hafta; Police tab → *Saved checkpoint* shows `AfterHafta` only after the witness incident ended. Die (let Gupta / the cop kill you) → Restart → respawn at the shop checkpoint, step "Bhai ke paas wapas jao", money kept.
15. After Bhai gives the pistol → checkpoint `AfterPistol` (pistol kept after a restart).
16. Stop PIE, press Play again: clean start from step 1 (PIE rule). *Clear save + restart* also gives a clean start.
17. Packaged build: quit the app after AfterHafta, relaunch → continues at the checkpoint.

**Widgets**
18. Health bar top-left, green, padded; change `HealthBarColor` / `HealthBarPadding` on a WBP child of `HVHUDWidget` (set it as `HUDClass` on `BP_HVPlayerController`) → it applies.
19. Make a WBP child of `HVHUDWidget` with a Designer layout containing a Progress Bar named `HealthBar` and a Text named `MoneyText`: they update; missing names don't crash.
20. Override `OnHealthChanged` / `OnWantedStateChanged` in a WBP child: the event fires (Print String).
21. `WBP_HVTouchControls`: all buttons still work (move, look, jump, crouch, sprint, aim, punch, TALK, gun buttons, weapon wheel).
22. Subtitles: Bhai / Gupta dialogue unchanged (tap to advance, choices); barks show as a small line above and never block touches.
23. Weapon wheel, end screen and dev menu still open / close normally.

**Phone (RMX3710)**
24. With both witnesses + the cop active (and the 8 test NPCs), `stat unit`: game < 20 ms / 30 fps during the fight, the call and a takedown chase. Note the numbers here.
