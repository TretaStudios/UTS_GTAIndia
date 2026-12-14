# Plan — Gameplay improvements batch (2026-12-03)

Manager plan. After approval it is copied to `Docs/Plan_Improvements_2026-12-03.md`, and **3 Sonnet 5.5 worker sessions** implement it in groups that never touch the same files: **(a)** HUD + markers + friendly fire, **(b)** Gupta NavMesh chase, **(c)** haptics.

## Context
Ankush listed 7 improvements after Phase 1 and the Phase 2 raid code landed:
- a next-mission countdown
- a boss health bar
- friendly fire that does no damage
- a Sleeping Dogs-style destination marker
- the Gupta chase bug
- a generic alert-marker system
- haptics

The Phase 2 raid (`Docs/Mission/Handover_Phase2_Raid.md`) is **already implemented**, and its sessions are idle.
- None of their open work overlaps this batch.
- Group (a) appends to some files they edited: `Core/HVMissionTypes.h`, `Core/HVMissionSubsystem.*`, `Core/HVGameMode.h`, `Gangwar/HVGangAIController.*`, `Gangwar/HVGangTuning.h`, `Barks_Gang.json`.
- So **phase2-manager is told before group (a) starts**, and Phase 2 fixes on those files wait until (a) hands over.

## Decisions (Ankush, 2026-12-03)
| # | Decision |
|---|---|
| D1 | **Countdown:** data-driven and generic. It shows whenever the finished mission has a `NextMission`, and is hidden otherwise. |
| D2 | **Boss bar:** data-driven **per mission step**. The step names a boss actor; the bar shows that NPC's name and HP. Examples: Gupta in the hafta fight, Bhai in the raid escort. |
| D3 | **Friendly fire:** the player's shots and punches on gang members **never do damage**. The member flinches and barks, with a **4 s cooldown per NPC**. **The personal grudge is off.** Only **repeated hits on Bhai** (tunable, e.g. 4 hits in 6 s) start the old **Bhai war**, where the gang and the ally hunt the player. In the raid, that also fails the run (existing behaviour). |
| D4 | **Destination marker:** copies Sleeping Dogs: icon + **distance under it**, clamped to the **screen edge with an arrow** when off-screen, and **fades when close**. Ankush sends visual references to worker (a). It **coexists with the 3D mesh marker**, and each has an on/off tunable. |
| D5 | **Gupta with no path:** he walks the partial path as close as he can, faces the player and waits until a path exists again. |
| D6 | **Haptics:** Force Feedback Effect assets (one per event) in a data asset, plus a dev-menu on/off and strength setting saved in user settings. |

## Findings from the code (verified)
- **HUD** (`UI/HVHUDWidget`):
  - It's C++-built on a canvas and polls the mission subsystem every 0.1 s.
  - The top-centre column has the objective (y16), the enemy name (y54) and the enemy bar (y82). There's already an over-head witness `CallBar`.
  - The Phase 2 work didn't touch it.
- **Chain wait:**
  - `UHVMissionSubsystem::GetNextMissionWaitLeft()` returns the time left, or −1 when no wait is running.
  - `Data->NextMission` is a soft pointer, and the title comes from that asset's `StartBannerTitle` / `MissionTitle`.
  - The objective text is empty during the wait, so that slot is free.
- **Markers:**
  - `AHVMissionMarker` is a single world mesh. It has no screen widget, no distance, no edge arrow, and no public getter for the target's location.
  - Targets resolve through `UHVMarkerPointComponent::TargetId` or an actor tag, with a full world scan.
  - `FHVMissionStep::MarkerTargetId` already exists.
- **Witnesses:**
  - `UHVWitnessComponent::OnStateChanged(Witness, EHVWitnessState)` is public, and so is `UHVPoliceMemorySubsystem::GetWitnesses()`.
  - So a bridge can bind to them **without editing `Police/*`**.
  - There's no "witness registered" event, so the bridge re-scans cheaply.
- **Gupta bug (root cause confirmed):** `AHVShopkeeper::Tick`, Fighting state (`Phase1/HVShopkeeper.cpp:349-371`) chases with `AddMovementInput(ToPlayer)` in a straight line, with no pathfinding. The header and `PendingWork.md:38` already note this.
  - Secondary 1: the counter in front of the kirana leaves a 26–30 cm gap, which is smaller than the 34 cm agent radius.
  - Secondary 2: `Marker.Shopkeeper` sits inside the shop block.
  - Secondary 3: `SetActorRotation` every tick will fight path following.
  - The other melee NPCs already use `MoveToActorThrottled` (NavMesh).
- **Friendly fire today:**
  - `HVNPCCharacter` BeginPlay sets `bPlayerFriendlyFire = true` for non-boss gang members, so they take real damage.
  - `HandlePlayerTeamHit` calls `AHVGangAIController::ReportPlayerAttack`, which starts a grudge (non-boss) or the Bhai war (boss).
  - Flinch and hit react already run on zero-damage hits, for both melee and gun.
  - Bhai is invulnerable, so no `OnHealthChanged` fires for player hits on him.
- **Haptics (UE 5.6 Android):**
  - `APlayerController::ClientPlayForceFeedback` goes through `FAndroidInputInterface` to `Vibrator.createOneShot`.
  - **The `VIBRATE` permission is already in UE's default manifest** (`UEDeployAndroid.cs:3194`), so no UPL change is needed.
  - The phone vibrates when no gamepad with motors is connected.
  - **`Android.VibrationThreshold` defaults to 0.3 and binarises strength** (below 0.3 = off, at or above = full). It must be set to **0** for the strength slider to work.
  - Phones without amplitude control vibrate on/off only.
  - Strength = `PC->ForceFeedbackScale`, and on/off = `PC->bForceFeedbackEnabled`.
  - The project has no force-feedback code yet.

## Group (a) — HUD + markers + friendly fire (worker A)
**Files:**
- `UI/HVHUDWidget.*`
- new `UI/HVScreenMarkerWidget.*`, `UI/HVScreenMarkerTypes.h` (style data asset), `UI/HVAlertMarkerSubsystem.*`, `UI/HVWitnessAlertBridge.*`
- new `Phase1/HVMarkerLookup.h/.cpp` (shared lookup by TargetId or tag)
- `Phase1/HVMissionMarker.*` (public getter + `bShowWorldMesh`)
- `Core/HVMissionTypes.h`, `Core/HVMissionSubsystem.*`, `Core/HVGameMode.h` (append `MarkerStyles` slot)
- `AI/HVNPCCharacter.*`, `Gangwar/HVGangAIController.*`, `Gangwar/HVGangTuning.h`
- `Content/Main/Data/Barks_Gang.json`
- new `Content/Main/Python/setup_improvements_hud.py`

Order: A1 → A5. Compile after each.

**A1. Next-mission countdown**
- `UHVMissionSubsystem::GetNextMissionPreviewTitle()` loads `NextMission`'s `StartBannerTitle`, falling back to `MissionTitle`. The load is cached once per wait.
- Append `NextMissionCountdownFormat` (FText, `{Title}` / `{Time}` tokens) to `UHVMissionDataAsset`.
- The HUD polls `GetNextMissionWaitLeft()` and shows a top-centre bar in the objective slot, formatted as `m:ss`.
- It's hidden when the wait is below 0.

**A2. Boss bar**
- Append `BossTargetId` (FName) and `BossNameOverride` (FText) to `FHVMissionStep`.
- On `OnStepChanged`, the HUD resolves the actor through `HVMarkerLookup`, then shows a wide top bar with the name (override → `DisplayName`) and HP from `UHVHealthComponent`.
- Colour: enemy red, ally/escortee green.
- It hides on dead or downed (Bhai's raid "death" is the downed state).
- The old enemy bar hides while it targets the same actor.
- The script sets `BossTargetId` on Gupta's fight step and on the raid's `EscortToVan` step. The worker verifies the ids.

**A3. Screen marker layer + destination marker**
- `UHVScreenMarkerWidget` (C++-built: icon, distance text, edge arrow) is pooled inside the HUD canvas.
- Each frame it projects the world point. On screen: icon + distance. Off-screen or behind the camera: clamped to a safe-area edge, with an arrow rotated toward the target. Alpha fades between `FadeNear` start and end.
- Style data asset `UHVScreenMarkerStyleSet` (`DA_ScreenMarkers`, on the `BP_HVGameMode` slot): `StyleId → {Icon, Tint, Size, bShowDistance, DistanceFormat, bClampToEdge, ArrowIcon, FadeNear, MaxDistance, WorldOffset, Pulse}`.
- Destination source: `AHVMissionMarker::GetCurrentTarget(FVector&)` (new, public).
- Toggles: `HUD.bShowDestinationMarker` and `MissionMarker.bShowWorldMesh`, plus dev-menu rows.
- Icons use placeholder engine textures until Ankush approves art.
- **Reference received (2026-12-03, Ankush's screenshot via the Mission 1 session):**
  - Small green hexagon/shield icon with a flat solid fill, floating above the destination point (`WorldOffset`).
  - Distance in small bold white text **directly above** the icon: "19 M" (whole metres, capital M). The format comes from the asset's `DistanceFormat`, never from C++.
  - Constant screen size: it doesn't scale with distance. No arrow trail, no beam.
  - Add a style field `bDistanceAboveIcon` (default **true**, matching the shot). D4 said "under", so Ankush can flip it.
  - Edge clamp + arrow and the close fade stay as in D4. Suggested `FadeNear` is about 3 m.
  - Update the projection at about 20–30 Hz (tunable `UpdateInterval`), not every frame, for mobile. The target comes from `UHVMarkerPointComponent` / the step's `MarkerTargetId`.

**A4. Alert markers (generic)**
- `UHVAlertMarkerSubsystem` (World Subsystem, BlueprintCallable):
  - `AddAlert(Target, StyleId) → Handle`
  - `RemoveAlert(Handle)`
  - `RemoveAlertsFor(Target)`
- Many alerts can be active at once. They're weak-pointer targets, auto-removed when the target is destroyed.
- The HUD layer draws them with the same widget pool. Cap: `MaxVisibleAlerts` 6, nearest first.
- `UHVWitnessAlertBridge` (World Subsystem, outside `Police/`) binds each witness's `OnStateChanged`, and re-scans `GetWitnesses()` every 1 s.
  - Data map `WitnessStateStyles` (in `DA_ScreenMarkers`): Witnessed / RunningToPhone / Calling → "Alert". Any other state (Silenced, Reported, Fleeing, Idle…) → remove.
  - Result: chase and stop the runner → his marker disappears.
- **No edits to `Police/*`.** The existing CallBar stays.

**A5. Friendly fire**
- New tunables in `UHVGangTuning` (all appended):
  - `bFriendlyFireDamage` false
  - `bPersonalGrudgeOnFriendlyFire` false
  - `FriendlyFireBarkCooldown` 4 s
  - `FriendlyFireBarkRows[]`
  - `BhaiFriendlyFireBarkRow`, `BhaiWarningBarkRow`
  - `BhaiWarHitCount` 4, `BhaiWarHitWindow` 6 s
- `HVNPCCharacter` BeginPlay sets `bPlayerFriendlyFire = bFriendlyFireDamage`. `HVHealthComponent` is unchanged: it already returns after `OnPlayerTeamHit` when that flag is off.
- New handler (gang controller static/public): a random bark with a per-NPC cooldown, so it also works for Bhai's story controller in Phase 1.
  - Non-boss: no grudge unless the tunable is on.
  - Boss: count hits in the window. At N−1 → the warning bark. At N → the existing Bhai-war path.
- The flinch already happens. No changes to combat, weapon or hit-react files.

**Draft lines (Roman Hinglish, they go into the assets; Ankush approves)**
| Key | Draft (English) |
|---|---|
| Countdown format | `{Title} — {Time} mein` (`<Title>` in `<Time>`) |
| Gang_FriendlyFire_1 | Arre! Apne aadmi pe chala raha hai? (Hey! You're hitting your own man?) |
| Gang_FriendlyFire_2 | Dekh ke, bhai! Main tere saath hoon! (Watch it, brother! I'm on your side!) |
| Gang_FriendlyFire_3 | Haath sambhal ke! (Control your hands!) |
| Bhai_FriendlyFire | Dimaag kharab hai kya? Dushman udhar hai! (Have you lost your mind? The enemy is over there!) |
| Bhai_FFWarning | Ek aur baar... phir dekh! (One more time... and then you'll see!) |

Handover: `Docs/UI/Handover_Improvements_HUD_Markers_FF.md` + checklist.

## Group (b) — Gupta NavMesh chase (worker B)
**Files:** `Phase1/HVShopkeeper.h/.cpp` only (plus level placement steps for Ankush).
- **Fighting state:**
  - Out of range: `AI->MoveToActor(Player, AttackRange*0.8, bStopOnOverlap, bUsePathfinding=true, bCanStrafe=false, nullptr, bAllowPartialPath=true)`. Re-issued at most every `ChaseRepathInterval` (0.5 s), and only when not moving or when the target moved > X.
  - In range: `StopMovement` → face the player with `RInterpTo` → swing. **No `AddMovementInput` and no per-tick `SetActorRotation` while pathing.** It mirrors the existing `AHVNPCAIController::DefenseTick` pattern (moving style vs facing style).
- **No path / partial path (D5):** when the path end is more than `AttackRange` from the player, stop at the end, face the player and re-try every `NoPathRetryInterval` 1 s. An optional "wait" bark is skipped (no new lines).
- **Return home:** `MoveToLocation(..., bProjectDestinationToNavigation=true)`. It's currently false. Also fix the wrong comment.
- Keep `bUseNavMeshForChase` (default true) as an A/B toggle, plus a dev-menu Mission-tab info row: chase mode, path status.
- **Level (Ankush, editor steps):** check that Gupta's placed spot on L_Basti is on the green NavMesh (`P` key). Either move him in front of the counter, or widen the counter gap to ≥ 70 cm so he can come around it. Rebuild paths.
- **Follow-up, not in this batch:** `AI/HVNPCRouteComponent.cpp:109` passes `bProjectDestination=false`, despite its comment.

Handover: `Docs/Mission/Handover_GuptaNavChase.md` + checklist.

## Group (c) — Haptics (worker C)
**Files:**
- new `Player/HVHapticsComponent.*` and `Player/HVHapticsData.h` (data asset)
- `Core/HVPlayerController.*` (creates the component and rebinds it on possess)
- `Core/HVPlayerSettings.h/.cpp` (`bVibrationEnabled`, `VibrationStrength`, config-saved)
- `Config/DefaultEngine.ini` (`[ConsoleVariables] Android.VibrationThreshold=0`)
- new `Content/Main/Python/setup_haptics.py`

**The data asset `DA_Haptics` holds, per event:** `UForceFeedbackEffect*`, `Scale`, `MinInterval`.
- **Fire:** `FFE_Fire`, a 0.08 s short punch. Bound to the player inventory's `OnShotFired`. Rate-limited, because auto-fire repeats.
- **MeleeHitTaken:** `FFE_MeleeHit`, 0.15 s. Bound to the player `CombatComponent->OnHitReceived`. An optional `BulletHitTaken` slot is left empty by default.
- **Death:** `FFE_Death`, about 1.2 s with a smooth ramp-down curve. Bound to `HealthComponent->OnDied`, and plays with `bPlayWhilePaused`.

**Settings and wiring:**
- `PC->bForceFeedbackEnabled` and `ForceFeedbackScale` come from `UHVPlayerSettings`.
- Dev menu, System tab: a "Vibration" toggle and a "Strength" cycle (0–100 % in 10 % steps), saved.
- **The script creates the 3 FFE assets in `Content/Main/Data/Haptics/`** (curves are editable in the editor) and sets `DA_Haptics` on `BP_HVPlayerController`.
- **No `HVPlayerCharacter` or `Combat/*` edits:** it binds delegates only.
- **Android:** no UPL change (VIBRATE is already in the default manifest).

Handover: `Docs/Player/Handover_Haptics.md` + checklist. **New folder `Docs/Player/`.**

## Risks
1. **Three workers compile one project.** One group's half-finished code can break another group's build.
   - Workers build with `-WaitMutex`. A failure in another group's files means wait and retry: **never edit another group's file.**
   - Headless Python scripts run one at a time.
   - Ankush must keep the editor **closed** during full builds (header changes in all 3 groups).
2. **Mobile cost of screen markers:** ≤ 7 projections plus widget moves per frame. Use a pooled widget and `SetRenderTranslation`, with no layout invalidation per frame. Measure `stat unit` on the RMX3710.
3. **Boss bar:** Bhai's raid "death" is the downed state. The bar must treat downed as dead.
4. **Bhai war in the raid** still fails the run, now only after 4 deliberate hits. The worker confirms that `HVEncounterManager` reacts as before.
5. **Gupta's placement:** if his spot is off the NavMesh, `MoveToActor` fails. The handover lists the placement steps.
6. **Vibration strength** only scales on phones with amplitude control, and needs `VibrationThreshold=0`. Verify on the RMX3710.
7. **Late witnesses** (spawned by the police spawner) are found by the 1 s re-scan, so an icon can appear up to 1 s late. That's acceptable.

## Rules for all workers
- Plan §0 applies:
  - tunables are `UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hafta|<System>")`
  - enums and UPROPERTYs are append-only
  - no Hinglish in C++ (lines go in the JSON/DataTables above)
  - C++-built UI first
  - teaching comments with BP equivalents
  - Ponytail skill
  - compile with the editor closed for header changes
  - **no commits**
  - **never open or save `BT_Cop`**, and **no edits to `Police/*`**
- Stay strictly inside your group's file list. Ask the manager before touching anything else.
- Each worker ends with its handover doc + in-engine test checklist in `Docs/`.

## Verification (in-engine)
**(a)**
1. After Mission 1 passes, "<Gang war title> — 1:2x mein" counts down at the top and vanishes when the chain starts. A mission with no `NextMission` → no bar.
2. In the Gupta fight, the top bar says "Gupta" with HP, red. In the raid escort it shows "Bhai", green, and drops when he's hit. Bhai downed → it hides and the fail plays.
3. The destination icon shows the distance and shrinks it as you walk. Turn away → the edge arrow points to the target. It fades inside the near radius. Toggles hide the screen marker or the 3D mesh separately.
4. A witness sees a crime → an alert icon over his head. Several witnesses → several icons. Intercept the runner → his icon goes. Reported → icons go.
5. Shoot or punch the ally → no HP loss, a flinch, one bark per 4 s, no grudge. Hit Bhai 3× → warning bark. A 4th within 6 s → Bhai war (raid → fail).

**(b)**
6. Start the fight with a counter or crate between you and Gupta → he walks around it. On a roof → he goes as close as he can and waits. Come down → he resumes. Walk home works.

**(c)**
7. PC with a gamepad: fire, getting punched and death each give distinct rumble. Dev menu off → none.
8. RMX3710: phone vibrates on each shot (not a continuous buzz on auto-fire), on melee hits and a long fade on death. Strength 30 % vs 100 % feels different (if the phone supports amplitude).
9. Phone perf: 30 fps with 3+ alerts and the destination marker on screen (`stat unit`).

## After approval (manager)
1. Copy this plan to `Docs/Plan_Improvements_2026-12-03.md`.
2. Message phase2-manager: the list of files group (a) will append to, and a request to hold edits on them until (a)'s handover.
3. Start 3 fresh Sonnet 5.5 worker sessions, with the same folder (no git, so no worktrees). Each brief points to the doc and its group, and requires a handover + checklist and no commits.
