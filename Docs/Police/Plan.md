# Phase 1b "Heat" — Plan (M8 police memory + widget refactor)

Status: **approved and built 2026-11-27 — see `Handover.md`** (not play-tested yet). Lines: `Lines_Draft.md`. Widget refactor: `Plan_Widgets.md`. Checkpoint + save: `Plan_Save.md`.

## 0. User decisions (2026-11-27) — these override the sections below
| # | Decision |
|---|---|
| Map | **L_Lane**, the 8 placed test NPCs **stay** (perf risk accepted; the phone test will tell). |
| Arrest / death | Respawn at the **AfterHafta checkpoint**, saved to **disk** (see `Plan_Save.md`). |
| Crime | Any landed punch + any gunshot. Gunshots are **heard** within `GunshotHearRadius` (no LOS) and each witness / cop notices with `GunshotNoticeChance` (default 0.6). |
| Witnesses | **2**: one runner to the phone, one cowers then flees. |
| Bribe | **Dialogue choice** (subtitle): "Paise de do (₹500)" / "Kuch nahi kiya, saab". Questioning timer pauses while it's open. |
| Questioning | **Warning strikes** (§2.3), not an instant chase. |
| Takedown | Lathi **melee** (combat component, like Gupta) + arrest when close. Happens on the **3rd** violation, or on the **2nd** by chance (`EarlyTakedownChance`, default 0.3). |
| Wanted HUD | RDR2-style **text block, top-right** (under money/ammo), visible while a report exists. |
| Eye icon | Code-drawn placeholder, but an **`EyeBrush` (Slate Brush) property** lets you set any texture/material in the editor. |
| Defaults kept | Enemy bar stays top-centre; a missed punch within 3 m also scares the runner. |
Scope: witnesses, phone booth, police memory, havaldar AI, bribe, arrest, wanted HUD, BP-friendly widgets, green health bar.
**Out:** tea stall (later). Until then the **debug appearance keys** (F5/F6/F7, SHIRT/HELMET/FACE buttons) are the stand-in disguise.

---

## 1. Flow

```
Player punches Gupta (FlagCrime, already called on melee hit + gunshot)
  └─► UHVPoliceMemorySubsystem::NotifyCrime(Location)          (new; FlagCrime calls it)
        ├─ each registered UHVWitnessComponent: in sight? (dist ≤ 25 m, FOV, 1 line trace)
        │     yes → Witnessed (cower 1 s) → pick ONE runner (closest witness who saw it)
        │           runner snapshot = traits by distance (<8 / 8–15 / 15–25 m)
        │           runner: RunningToPhone (NavMesh) → Calling 5 s (bar over head) → Reported
        │           others: Cower → Flee (walk away from player, then idle)
        │     player within 200 cm of runner, or a punch lands within ScareRadius → Silenced
        └─ each cop: crime seen live? → Chase
  Reported → Subsystem.ReportCrime(Profile) → OnReportFiled
        → HUD "Police ko pata hai: …"  + eye grey
        → Havaldar: AtChowki → Patrol
```

Crime = `FlagCrime()` (any punch that **lands**, any gunshot). Question Q4 asks whether only Gupta counts.

---

## 2. Classes

| File (`Source/GTAIndia/Main/…`) | What | BP equivalent |
|---|---|---|
| `Core/HVTypes.h/.cpp` | **Exists:** `FHVSuspectProfile`, `MatchRatio`. **Add:** `UHVTypesLibrary::DescribeProfile(Profile, Tuning)` → FText built from the tuning asset's text pieces (no Hinglish in C++). `EHVWantedState { None, Reported, Suspicious, Chase, Searching }`. | Function library |
| `Police/HVPoliceTuning.h` | `UHVPoliceTuning : UPrimaryDataAsset` — every §7 police value + the description text pieces + bark row names (§4). Asset `DA_PoliceTuning`. | Data Asset |
| `Police/HVPoliceMemorySubsystem.h/.cpp` | World subsystem. `bHasReport`, `Profile`, `Heat` (0/1), `WantedState` (highest of all cops), `ReportCrime`, `UpdateProfileFromSighting(Appearance, Location)`, `NotifyCrime(Location)`, `RegisterWitness/Cop`. Delegates `OnReportFiled`, `OnProfileUpdated`, `OnWantedStateChanged`, `OnCrimeCommitted`. Tuning comes from `AHVGameMode::PoliceTuning`. | Manager actor + Event Dispatchers |
| `Player/HVPlayerCharacter` | `FlagCrime()` also calls `NotifyCrime`. **No change** to weapon/ragdoll code. | — |
| `Police/HVWitnessComponent.h/.cpp` | On a civilian NPC. States `Idle, Witnessed, RunningToPhone, Calling, Reported, Silenced, Cowering, Fleeing`. 10 Hz timer only while active (idle = no tick). Uses the owner's `AAIController::MoveToLocation`. Cower = ALS `SetDesiredStance(Crouching)` (no anim needed). `GetCallProgress()` for the bar. | Actor Component with a state enum + timers |
| `Police/HVPhoneBooth.h/.cpp` | Actor: blockout mesh + `CallPoint` scene component (where the runner stands). Runner picks the **nearest** booth. | Actor BP |
| `Police/HVCopAIController.h/.cpp` | `AAIController`. Enum state machine on a **10 Hz** timer: `AtChowki, Patrol, Suspicious, Chase, Search, Bribed, Arresting`. Sight = cone (FOV 75°, 1500/1800 cm) + one line trace per tick. Patrol points = `TArray<AActor*>` (Target Points) set on the cop. No BT/StateTree/GAS. | AI Controller BP with an enum + Switch on a looping timer |
| `Police/HVCop.h/.cpp` | `AHVCop : AHVNPCCharacter`, implements `IHVInteractable` (bribe). Holds `PatrolPoints`, `ChowkiPoint` (its placed spot), `AIControllerClass = AHVCopAIController`. Team = Police, khaki tint (existing). | Character BP |
| Blueprint `BP_Cop` | Child of `AHVCop`, made by script from the `BP_NPC` setup (mesh, `ABP_HVNPC`). | — |
| Blueprint `BP_Witness` | Child of `BP_NPC_Civ` (`Team = Civilian`) + `HVWitnessComponent`. Script-made. | — |
| `Police/HVPoliceDevMenu.h/.cpp` | Dev menu **Police** tab (§6). | — |
| `UI/HVWantedWidget.h/.cpp` | Eye icon + "Police ko pata hai: …" + the witness call bar (projected above the runner's head, no WidgetComponent). C++ base with BindWidgetOptional slots. | Widget BP |
| `UI/*` (existing) | BP-friendly refactor, see `Plan_Widgets.md`. | — |
| `Phase1/HVDialogueSubsystem` | **Add `PlayBark(Table, Row, Speaker actor)`**: a subtitle line that does **not** lock input or show the tap catcher, auto-hides after its `Duration`. Cop/witness lines use it. | — |
| `Core/HVGameMode` | `PoliceTuning` property; subsystem reads it at StartPlay. | — |

### 2.1 Cop state machine (10 Hz)

| State | Enter | Does | Exit |
|---|---|---|---|
| AtChowki | start | stands at its placed spot | `OnReportFiled` → Patrol (bark `Cop_LeaveChowki`) |
| Patrol | | walks `PatrolPoints` in a loop (NavMesh, walk gait); each tick: sees player? → `MatchRatio` | ratio ≥ 0.99 → Chase · ≥ 0.5 → Suspicious · crime seen → Chase |
| Suspicious | bark "Ae, idhar aa!" | walks to the player, stops at 200 cm, faces him, `QuestionTime` 5 s; bribe prompt shown | player sprints / runs (speed > `RunSpeedThreshold`) → Chase · bribe paid → Bribed · player leaves `CalmWalkAwayDistance` walking → see **Q7** · timer ends → see **Q7** |
| Chase | bark "Ruk! Ruk ja!" | runs to the player (MoveToActor, re-issued 2×/s); while in sight: `UpdateProfileFromSighting` | ≤ 120 cm → Arresting · no LOS 6 s → Search |
| Search | bark | goes to `LastSeenLocation`, looks around 8 s (turns in place) | sees player + ratio ≥ 0.5 → Chase · timer → Patrol (bark "Bhaag gaya…") |
| Bribed | bark | ignores the player 60 s, keeps patrolling | timer → Patrol |
| Arresting | bark "Chal, thane chal!" | stops player input | → `FailMission()` (see **Q3**) |

### 2.3 Warning strikes (user decision — replaces "partial/full match → Chase" above)
- First encounter (ratio ≥ 0.5): "Ae, idhar aa!" → questioning (bribe choice) → **warning** line → he walks off. `WarningLevel` = 0.
- **Violation** = any of: spotted again matching after a warning · a crime he sees/hears · running (sprint) from questioning · ignoring "Ae, idhar aa" (walking away before he reaches you / before questioning ends).
- Violation at level 0 → level 1: warns again, **more alert** (sight radius × `AlertSightMultiplier` 1.3, re-engages sooner) and leaves.
- Violation at level 1 → **takedown** with chance `EarlyTakedownChance` (0.3), else level 2 + last warning.
- Violation at level 2 → **takedown** = Chase with lathi attacks; arrest within `ArrestRadius` 120 cm (after `ArrestHoldTime` 0.5 s). If you break LOS 6 s → Search 8 s → Patrol (level stays).
- Bribe: ignores you 60 s, level unchanged. Respawn at the checkpoint resets the level to 0.
- Tunables: `AlertSightMultiplier`, `EarlyTakedownChance`, `MaxWarnings` (2), `ArrestHoldTime`, `CopMeleeData` (DA_Melee_Cop).

`WantedState` for the HUD = the "highest" state among cops: Chase > Searching > Suspicious > Reported > None.

### 2.2 Witness rules
- Only the **runner's** snapshot is reported (plan §6.10). Runner = the witness closest to the crime who saw it.
- Traits: `< CloseRange 800` shirt+headgear+face · `< MidRange 1500` shirt+headgear · `≤ SightRange 2500` shirt.
- **Silenced**: player within `InterceptRadius 200` of the runner while RunningToPhone/Calling, or a player punch (hit **or** swing) within `ScareRadius 300` (Q-check). Bark, then he cowers. No report.
- A punch that **lands** on a witness is itself a new crime (other witnesses may report).
- One report per playthrough (later crimes while a report exists only refresh `LastSeenLocation` if a cop sees it).

---

## 3. `UHVPoliceTuning` (DA_PoliceTuning) — every value tunable

| Group | Values (default) |
|---|---|
| Witness | CloseRange 800, MidRange 1500, SightRange 2500, SightHalfAngle 80°, CowerTime 1 s, PhoneCallDuration 5 s, InterceptRadius 200, ScareRadius 300, FleeDistance 1500, RunnerSpeed (ALS Running) |
| Cop sight | SightRadius 1500, LoseSightRadius 1800, FOV 75° |
| Cop match | SuspiciousRatio 0.5, ChaseRatio 0.99 |
| Cop timing | QuestionTime 5 s, ArrestRadius 120, LoseSightTime 6 s, SearchTime 8 s, BribeIgnoreTime 60 s, QuestionStopDistance 200, RunSpeedThreshold 350 cm/s, CalmWalkAwayDistance 600 |
| Money | BribeCost 500 |
| AI | TickInterval 0.1 s (10 Hz) |
| Text (data, not C++) | `HUDPrefix` "Police ko pata hai: ", `ShirtNames` map Red→"Laal shirt"…, `HeadgearKnownNames` map (Helmet→"helmet pehna tha", Cap→"topi pehni thi", None→"bina helmet"), `FaceOpenText`, `FaceCoveredText`, `Separator` ", ", `NoReportText` (empty) |
| Lines | `BarkTable` (DT_Barks_Police) + row names per event |

Phase 2 values (raid size, FirstShotGrace) stay for M9.

---

## 4. Dialogue
- New table `DT_Barks_Police` from `Content/Main/Data/Barks_Police.json` (UTF-8, `FHVDialogueLine` rows). Lines: `Lines_Draft.md`.
- Barks use `PlayBark` (non-blocking). Only the arrest uses the end screen.

## 5. HUD
- **Health bar:** top-left, green `(0.15, 0.8, 0.2)`, padding `(24, 24)`, size `(320, 18)` — all tunable on `UHVHUDWidget` (`HealthBarPadding`, `HealthBarSize`, `HealthBarColor`).
- **Wanted widget** (under the health bar, top-left): eye + description text.
  - Eye: grey = no report or report-but-unnoticed, yellow = Suspicious, red = Chase, red blinking = Searching. Placeholder eye = code-drawn rounded brush (no art) unless you give a texture (**Q9**).
  - Text: "Police ko pata hai: Laal shirt, bina helmet" from `DescribeProfile`. Persistence: **Q8**.
  - Witness call bar: small bar above the runner's head, projected each frame by the widget.

## 6. Dev menu — Police tab
Info: report y/n, profile text, current match ratio, heat, each cop's state, witness states. Buttons: Force report (full/mid/far profile), Clear report, Silence runner, Cop → Patrol/Suspicious/Chase/Search, Bribe now, Toggle "ignore player" (god mode for police), Draw sight cones (non-Shipping).

---

## 7. Level (Python, `Content/Main/Python/setup_police_level.py`)
Map: **Q2**. Places (tagged `HVPolice`, re-runnable): 2–3 `BP_Witness` near the shop, 1 `BP_HVPhoneBooth` (blockout box + "PCO" TextRender), 1 `BP_Cop` at a chowki spot with a barricade blockout, 4–6 `TargetPoint`s as patrol points linked to the cop. NavMesh: both maps already have a NavMeshBoundsVolume; the script rebuilds nav and checks path from booth to witnesses.

## 8. Perf (§5)
- Animated characters in Phase 1: player + Bhai + Gupta + 3 witnesses + 1 cop = **7 ≤ 8**. ⚠ L_Lane still has **8 placed `BP_NPC*` test NPCs**; the script hides/removes them only with your OK (**Q2**).
- AI: one 10 Hz timer per cop; witnesses tick only while active; sight = 1 line trace per cop per tick, witnesses trace only on a crime. **No AIPerception** (cheaper; perception stays for M5 shooters).
- Witnesses/cop reuse `AHVNPCCharacter` throttling (URO, off-screen ticking, no shadows).
- Call bar: drawn by the HUD widget (no extra WidgetComponent render target).

## 9. Risks
| Risk | Mitigation |
|---|---|
| ALS NPCs walking via `MoveTo` look odd (gait/rotation) | Gupta's return-home path already works with nav + ALS; reuse his settings (rotation mode, walk gait). |
| Cop catches you too easily / never | Arrest radius, speeds in tuning; dev menu "ignore player". |
| Witness bark + cop bark overlap | `PlayBark` drops a bark while another one is showing (newest wins only for higher priority). |
| Arrest with no checkpoint = full restart of Phase 1 | **Q3**. |
| Widget refactor breaks `WBP_HVTouchControls` | Names/types of its slots unchanged; only additions. |
| Saved Blueprints referencing renamed C++ members | No renames; only additions. |
| 30 fps on RMX3710 with 7 ALS characters | Test step in the checklist; fallback: 2 witnesses. |

## 10. Assets (all by script, no art)
| Asset | Path |
|---|---|
| `DA_PoliceTuning` | `Content/Main/Data/` |
| `DT_Barks_Police` + `Barks_Police.json` | `Content/Main/Data/` |
| `BP_Cop`, `BP_Witness` | `Content/Main/Blueprint/Character/NPC/` |
| `BP_HVPhoneBooth` (engine cube + TextRender) | `Content/Main/Blueprint/Police/` (new folder) |
| Eye icon | none (code-drawn) unless you supply one |

## 11. Stage 2 order
1. Types + tuning + subsystem + `PlayBark` → build.
2. Witness + booth → build. 3. Cop + controller + bribe/arrest → build.
4. Wanted widget + HUD health bar + widget refactor → build.
5. Dev menu tab → build. 6. Python assets + level → run headless. 7. `Handover.md` + checklist.
