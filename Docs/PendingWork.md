# Pending Work — Hafta Vasooli vertical slice

> **Superseded by [Recap_2026-12-01.md](Recap_2026-12-01.md).** Kept for history.

Snapshot 2026-11-26. Sources: Plan v4, `Docs/Mission/*`, `Docs/PlayArea/v4/Handover.md`, and a Glob of `Source/GTAIndia/Main/`.
Who: **C** = Claude, **U** = User. Rule: one module at a time; each ends with a handover file + in-engine checklist.

---

## 1. Status at a glance

| Module | Status | Note |
|---|---|---|
| M0 Setup | **Done** | Passed on the RMX3710. Git not installed (see §6). |
| M1 Player + touch + perf gate | **Done** | Touch HUD works, ALS stripped. The perf gate was re-measured with NPCs only partly. |
| M2 Health + fists | **Done (mostly)** | Covered by the melee work: `HVHealthComponent`, `HVCombatComponent`, combo, hit-stop, soft lock. Missing: hit-react montages, KO/death montage for NPCs. |
| M3 Pistol + aim assist + crosshair + ammo | **Not started** | Only the `bHasPistol` flag and the ALS overlay pose exist. No `HVWeapon`, aim assist or crosshair. |
| M4 Soft cover | **Not started** | No `HVCoverComponent`. Regen already exists in `HVHealthComponent`. |
| M5 NPC shooter AI | **Not started** | `HVNPCCharacter` (ALS body) and `ABP_HVNPC` exist. No AI controller, cover points, tokens or team interface. |
| M6 Gang-war encounter | **Not started** | `GangWar` and `Complete` steps are stubs. |
| M7 Phase 1 core | **Done** | Passed 2026-11-26. Leftovers are in §2.1. |
| M8 Police memory | **Built, awaiting test** (2026-11-27) | Witnesses, booth, cop + strikes, bribe, arrest, wanted HUD, checkpoint save. Tea stall still open. See `Docs/Police/Handover.md`. |
| M9 Link + polish + device | **Not started** | |
| PlayArea map | **Partial** | The generated blockout v4 exists; the user is now building it by hand. It is the default map. |
| Widgets → WBP | **Not started** | The HUD, subtitle and end screen are C++-built. Convert after the user approves the look. |
| Git + LFS | **Not started** | Not installed (per the plan; re-check). |
| Ponytail skill | **Unverified** | Required for coding tasks (§0). Confirm it is installed. |
| BlueprintTools upgrade | **Done** | |

---

## 2. Phase 1 "Hafta" — pending

### 2.1 Leftovers (M7 / M2)
| Task | Who | Notes |
|---|---|---|
| Shop goons Chhotu + Raju (melee AI mode, 40 HP, melee token max 1) | C | Gupta's line already calls them. Needs `AHVNPCAIController` melee mode (shared with M5). Cut-list item #1. |
| Gupta pathing: NavMesh `MoveTo` instead of a straight line | C | Needs a NavMeshBoundsVolume in PlayArea. |
| Phase 1 checkpoint (after the hafta is collected) | C | Today, Restart reloads the whole level. Money and step state must survive. |
| Hit-react montages, assigned per attack / per NPC | U (anims), C (wire-up) | Slot `DefaultSlot` must exist in the victim's AnimBP. |
| NPC death / KO montage → ragdoll | C | Plan §6.2. |
| Confirm step texts: "Bhai se baat karo" and the stub texts | U | Not in the approved draft. Edit in `DA_MissionPhase1`. |
| Replace the `GangWar` / `Complete` stub steps with Hinglish text | C + U approves | Wired up in M6/M9. |
| Convert the HUD, subtitle and end screen to WBPs | U (polish), C (set classes) | After the user approves the look. |
| Place Bhai, Gupta and the shop in PlayArea (they are on L_Lane today) | U | Re-run or adapt `setup_mission_lane.py`. |

### 2.2 M8 Police memory (§6.10)
| # | Task | Who |
|---|---|---|
| 1 | `HVTypes.h`: `FHVSuspectProfile`, `MatchRatio()`, `DescribeProfile()` ("Laal shirt, bina helmet…"). Headgear is already an `FName` id. | C |
| 2 | `UHVPoliceMemorySubsystem`: `bHasReport`, `Profile`, `Heat`, `ReportCrime`, `OnReportFiled`, `OnProfileUpdated` | C |
| 3 | Player `bIsCommittingCrime` flag (set while punching or fighting in view) | C |
| 4 | `UHVWitnessComponent` on civilians: Idle → Witnessed (cower 1 s) → RunningToPhone → Calling (5 s) → Reported / Silenced. The runner's snapshot is built by distance (<8 m / 8–15 m / 15–25 m). | C |
| 5 | Witness sight: perception sight, radius 2500. A civilian NPC type (`EHVTeam::Civilian`) with a team interface. | C |
| 6 | Silence rules: player within 200 cm, or a punch near him. Others cower and flee. | C |
| 7 | `AHVPhoneBooth` (the call spot, the progress bar above his head) | C |
| 8 | Place 2–3 witnesses, the phone booth and the chowki in the map | U |
| 9 | `AHVCopAIController` + a cop BP (uses `AHVNPCCharacter`): AtChowki → Patrol → Suspicious (question 5 s, "Ae, idhar aa!") → Chase (arrest at 120 cm) → Search (6 s no LOS → last seen → 8 s look) → Bribed (60 s) | C |
| 10 | Bribe ₹500 (interact on the suspicious cop) via `TrySpend` | C |
| 11 | Arrest → `FailMission()` → Phase 1 checkpoint restart | C |
| 12 | `AHVTeaStall` (₹50: cycle shirt / headgear / gamchha). Shirt is a material parameter and headgear comes from `DA_Headgear`. | C |
| 13 | Gamchha mesh/socket and the shirt colour parameter on the mannequin material. Check they exist. | U / C |
| 14 | Wanted HUD: "Police ko pata hai: …" text + eye icon (grey / yellow / red / blinking) | C (C++ first) |
| 15 | Dev menu **Police** tab (force report, profile, heat, cop state) | C |
| 16 | Patrol points + a chowki barricade in the map | U |
| 17 | Hinglish lines for the cop and witnesses (approve first) | C drafts, U approves |
| 18 | Test checklist: the 8 tests in plan §8 M8 | U |

---

## 3. Phase 2 "Gang War" — pending

### M3 Pistol (do first)
| Task | Who |
|---|---|
| `AHVWeapon`: hitscan, camera → aim point → muzzle trace, damage 25, headshot ×2 (bone check in the health component), 12/60 ammo, reload 1.5 s, auto-reload on empty, spread (hip 4° / aim 0.8°) | C |
| Equip: replace the `GivePistol` flag with a spawned weapon, `SetOverlayState(PistolOneHanded)`, aim = `RotationMode Aiming` | C |
| Fire + reload montages on the verified upper-body slot (`Arm R` / `Spine`…) | U supplies anims, C wires them |
| Muzzle flash, impact FX (pooled, ≤ 3 flashes), fire SFX | U supplies, C wires |
| `UHVAimAssistComponent`: 15° snap on Aim, 50% friction, 2°/s magnetism, on/off toggle | C |
| Crosshair widget (gap = spread, red over an enemy, hit marker) | C (C++ first) |
| Ammo HUD `12 / 60`; touch buttons **Fire** (hold = auto), **Reload** | C + U (layout) |
| Fire / Punch swap on touch (Phase 1 vs 2 context) | C |
| Dev menu: Combat tab pistol rows | C |
| Phone test: 30 fps while firing, aim assist feel | U |

### M4 Soft cover
| Task | Who |
|---|---|
| `UHVCoverComponent`: a 0.1 s trace at knee + chest height, obstacle 60–130 cm within 80 cm | C |
| Auto-crouch when not aiming; stand/peek when aiming; crouch on release | C |
| COVER icon on the HUD | C |
| Check regen (4 s / 25 per s) with the cover loop | C |
| Test: PlayArea has 26 cover props with correct heights | U |

### M5 NPC shooter AI
| Task | Who |
|---|---|
| Team interface (`IGenericTeamAgentInterface`, id = `EHVTeam`) on the player and NPCs; sight perception | C |
| `AHVNPCAIController`: Idle / MoveToCover / Engage / Reposition / Follow / Down / Dead, 10 Hz timers, melee + shooter modes | C |
| `AHVCoverPoint` (Side, ZoneIndex). Generated `Cover.Gang\|Police.Z<n>` markers in PlayArea can seed them. | C (script) + U (check) |
| `UHVTeamTokenSubsystem`: peek tokens (2 per team) + melee token (1) | C |
| NPCs use `UHVCombatComponent` / `AHVWeapon`: spread by distance, first-shot grace, burst of 3 | C |
| Targeting: nearest hostile with LOS, re-evaluated every 0.5 s; cops pick the player 60% of the time | C |
| Allies: follow the player, ×0.5 damage, go Down, revive after 10 s | C |
| Health component on all `AHVNPCCharacter`s; death montage + ragdoll | C |
| `BP_Cop`, `BP_Ally` (mannequin, shirt tint, weapon) | U + C (script) |
| NavMesh: bounds cover PlayArea; the 1.6 m chicane gap is OK | U |
| Dev menu **AI** tab: spawn cop/ally, state readout | C |
| **Perf check on the RMX3710**: 2 allies + 4 cops at 30 fps (see risks) | U |

### M6 Gang-war encounter
| Task | Who |
|---|---|
| `AHVEncounterManager` + `FHVZone` (spawns, cover, counts 2/3/4 clean, 3/4/5 report) | C |
| `AHVZoneTrigger` ×3, OnZoneActivated / Cleared / EncounterComplete | C |
| Reinforcement queue over the active-AI cap | C |
| Checkpoints per zone: fade → respawn, full HP, ≥ 1 mag, allies revived, zone reset | C |
| `AHVGetawayVan` (interact → win), end card Win / Fail | C |
| Mission steps `GangWar` → `Complete` wired (`Raid_Start`, `Raid_Complete`) | C |
| Dev menu **Encounter** tab | C |
| Place zone triggers, spawn markers, van; the PlayArea markers can feed this | U (+ C script) |
| Night-lit zones with 1–2 cheap point lights | U |

---

## 4. Linking + polish (M9)

| Task | Who |
|---|---|
| Heat → raid size 3/4/5 (read `UHVPoliceMemorySubsystem.Heat` at raid start) | C |
| Bhai's intro line variant (report filed vs clean): new DataTable rows, user approves | C drafts, U approves |
| Disguise mismatch → Zone 1 cops get `FirstShotGrace` 3 s and target allies first | C |
| Day → night switch on `Raid_Start` (recolour the directional, enable the raid actors) | C + U (look) |
| Ally barks (cut-list: early) | C drafts lines, U approves |
| Hit markers, camera-shake tuning, tuning pass (§7 table) | C + U |
| Final profiling: `stat unit/fps/anim`, `memreport`, 30 fps, < 1.5 GB, < 300 draw calls | U (device) |
| Android package + APK (command in plan §10) | U (C gives the exact command) |
| Credits: ALS MIT licence file shipped | C |
| **Full run, twice:** clean vs reported; the raid size and intro line must differ; video | U |
| Git commit suggestions `M<n>: <name> working` after each pass | C |

---

## 5. Assets the user must supply or approve

| Asset | Source / licence | Needed for |
|---|---|---|
| Pistol mesh | Military Weapons Dark / Silver (Fab, Standard licence; the user confirms) | M3 |
| Shooting + reload anims | Animation Starter Pack (Fab, UE4 skeleton) or Mixamo (Adobe terms OK) | M3 / M5 |
| Hit-react + death anims | Combat variant or ASP, retargeted via `batch_retarget.py` | M2 leftovers, M5 |
| Muzzle / impact FX, SFX | Tutorial MEGA links: **⚠ no licence stated, prototype only, replace before release** | M3 |
| Gamchha mesh + shirt material parameter | Make a simple one, or ask Claude to propose (art needs approval) | M8 |
| Civilian / cop / ally meshes | Mannequins with a shirt tint (decided). The Indian Citizens pack is later. | M5, M8 |
| Hinglish lines (cop, witness, barks, Bhai variants) | Claude drafts, **user approves** | M8, M9 |
| Phone booth, chowki, van | Blockout shapes, or the city packs later | M6, M8 |
| HUD textures (wanted eye, cover icon, crosshair) | The user's `Content/Main/Texture`, or code-drawn | M3, M4, M8 |

Rule: ask approval before Claude creates or modifies any art asset.

---

## 6. Open risks / decisions

| Item | Risk / question | Fallback |
|---|---|---|
| NPC cap of 6 on the RMX3710 | ALS-based NPCs are heavy: the first test gave 15–18 fps with 12 NPCs. | Trim `ABP_HVNPC`, or a simple AnimBP for cops. |
| Slice map | PlayArea (default, 120×100 m, hand-built) vs `L_Lane`. Mission actors live on L_Lane. Decide and migrate. | Keep L_Lane as the perf map. |
| Git not installed | No commits or rollback; only `Saved/PreM0Snapshot`. | Install Git for Windows + LFS, then `git init`. |
| ALS DebugComponent / foot IK | Off on the player. Re-measure the fps with the final scene on the phone. | Lite locomotion. |
| M5 two-team AI | The biggest code risk. | Allies as "follow + shoot from fixed cover". |
| ~1-week deadline | Unfinished modules (M3–M6, M8, M9) remain. | Use the cut order (shop goons → zone 3 → barks → night → bribe → dialogue choice). |
| Checkpoint design | The mission state, money and police memory must survive a respawn (no persistence across level reloads). | Reset the zone in place instead of reloading. |
| Widgets → WBP | The user needs to approve the look first; the C++ stays the base. | None; low risk. |
| Licences | The MEGA FX/SFX are unlicensed. | Replace before any release. |

---

## 7. Suggested order

1. **M3 Pistol:** the weapon, the aim-assist and crosshair, and the ammo HUD. This is the core Phase 2 loop and Phase 1's reward.
2. **M4 Cover:** small, and it makes M3 feel right.
3. **M5 NPC AI:** includes the melee mode, so it unblocks the shop goons. Do the perf test early.
4. **M6 Encounter:** zones, checkpoints, the van, and the end card. After this, Phase 2 is playable.
5. **Phase 1 leftovers:** Gupta NavMesh, the checkpoint, and the goons (the AI from M5 is reusable).
6. **M8 Police memory:** witnesses, subsystem, cop, tea stall, HUD. This is the heat source for M9.
7. **M9 Link + polish:** heat → raid, night, barks, device pass, APK, and the double run.
8. **Side tasks, any time:** install Git, choose the slice map, convert the WBPs.
