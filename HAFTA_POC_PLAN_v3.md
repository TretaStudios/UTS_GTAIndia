# Hafta Vasooli — Vertical Slice Plan v3 (mobile-first, combat-first)

> Loaded every session via `CLAUDE.md` (`@HAFTA_POC_PLAN_v3.md`). The older v2 plan lives at `D:\Naresh\Assets\HAFTA_POC_PLAN.md` for reference only. **v3 wins wherever they disagree.**
>
> **v3 changes vs v2**
> - Target is now **Android low-end first**: 4 GB RAM, Android 10–12, locked 30 fps. PC PIE is used for iteration only.
> - The locomotion plugin is the one already in the project: **ALS-Community** (`ALSV4_CPP`, the C++ port of ALS v4). It is **not** ALS-Refactored. We **strip** it (see §3).
> - The focus is **beating + shooting**: melee (fists), pistol, reload, soft cover, and a **gang war**: **AI gang allies** fight beside you against **police shooters**.
> - Witnesses, police memory and disguise are **cut to stretch** (open question Q1). The heat number stays as a fixed value.
> - **Touch controls + aim assist** are an early module, not polish.
> - Work in **blockout + dummy characters** (ALS mannequin, grey boxes). Art comes later.

---

## 0. Rules for Claude Code

User: **Ankush** — an experienced UE Blueprint developer who is learning C++ and has used ALS before.

**Division of labour**
- **Claude Code:** all gameplay C++, compiling, fixing errors, stripping the ALS C++, data files (dialogue JSON), and exact editor steps.
- **User:** asset downloads, Blueprint child classes, mesh/anim/material assignment, AnimBP edits (including trimming the ALS AnimBP), UMG layouts, level blockout, device testing.

**Hard rules**
1. **One module at a time** (§8). Never start the next module until the user says the current one **passed**.
2. After writing code, **compile** (§4). Fix every error and warning you introduced.
3. When a module compiles, hand over: (a) the files changed, (b) numbered editor steps with exact class names, (c) the test checklist. Then stop.
4. **ALS plugin:** the user has authorised stripping its **C++**. Rules:
   - Delete only whole unused classes or functions. Never delete or reorder **UENUM entries** or **UPROPERTYs** that assets use; the serialized `.uasset`s depend on them. Unused enum values stay.
   - Before each strip, list what will be removed and why. Compile after each strip.
   - Claude Code **cannot edit `.uasset`s** (AnimBP, Blueprints, curves). Trimming the ALS AnimBP happens in the editor: give the user exact steps.
   - Keep the MIT licence file (`Plugins/ALS-Community-main/LICENSE`) in the shipped build credits.
5. **Never** edit `.uasset`/`.umap`, Engine source, or `Content/` except files you are told to create (e.g. `Content/Data/Import/*.json`).
6. Every tuning value is `UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hafta|<System>")`.
7. **No Hindi or Hinglish text in C++.** All lines live in DataTables (UTF-8 JSON import).
8. AI is plain C++: an enum state machine plus timers. **No Behavior Trees, StateTree or GAS.**
9. **Teaching comments:** at the top of each class and on non-obvious lines, give the BP equivalent (e.g. `// BP equivalent: Event Dispatcher`).
10. After each passing module, suggest a commit: `M<n>: <name> working`.
11. Verify names in source before using them (§3.2 lists what's already verified). Never guess ALS names.
12. **Third-party assets:** the user downloads them into `Content/ThirdParty/<Pack>/`. Claude Code checks the licence or readme and flags anything unclear (§2.2).
13. **Mobile budget is a rule, not a wish** (§5). Any feature that breaks it gets cut or simplified. Say so instead of shipping it.

---

## 1. Game design (vertical slice, ~6–8 min)

**Premise:** A migrant from Bihar in a Mumbai-like city gets pulled into Bhai's gang.
**Feel goals:** punchy fists, readable cover shooting, allies who feel useful, **smooth and simple, not overdone**.

### Phase 1 — "Hafta" (2–3 min) — melee
1. **Talk to Bhai** (short subtitle dialogue) → objective: collect hafta from the kirana shop.
2. **Shopkeeper:** one choice, *Ask politely* / *Threaten* → he refuses either way.
3. **Fist fight:** the shopkeeper plus **1–2 shop goons** fight back with melee. Light-attack combo, hit reacts, knockdown. The shopkeeper surrenders at low health → **take ₹2000**.
4. **Return to Bhai** → he gives you the **pistol**: "Aaj raat kuch bada hone wala hai."

### Phase 2 — "Gang War at the Adda" (4–5 min) — shooting
1. Night. Police raid Bhai's adda. Objective: **reach the getaway van** at the far end of the lane.
2. **2 AI gang allies** fight beside you: they take cover, shoot cops, follow you zone to zone, and call out lines (barks).
3. The lane has **3 zones** with low cover and police in cover. You aim, shoot, reload, crouch behind cover, and regen health out of fire.
4. Zone 3 ends at the van → interact → **end card**.

**Never cut:** fist fight feel, cover + pistol + reload loop, allies vs cops, touch controls + aim assist, 30 fps on the target phone.
**Cut order if behind schedule:** Phase 1 dialogue choice → shop goons (shopkeeper only) → zone 3 → ally barks → night lighting (keep day).
**Stretch (only if everything above passes):** witnesses → police memory → disguise at the tea stall → heat scaling (the v2 Phase 1 hook).

---

## 2. Project facts (verified 2026-11-23)

| Item | Value |
|---|---|
| Engine | **UE 5.6** (`EngineAssociation: 5.6`). 5.8 is also installed; don't upgrade mid-slice. |
| Project / module | `GTAIndia` → API macro `GTAINDIA_API` |
| Current C++ | Only `Source/GTAIndia/Main/Extra/Placeable.*` |
| Locomotion | `Plugins/ALS-Community-main/` → module **`ALSV4_CPP`**, VersionName 4.26.0, EngineVersion 5.4.0, **MIT**. **Not yet listed in `.uproject` Plugins.** It ships prebuilt `Binaries/` and `Intermediate/` from 5.4, so delete them before building. |
| ALS content | `ALS_AnimBP`, `ALS_Mannequin_Skeleton` (UE4-mannequin-style skeleton) in `AdvancedLocomotionV4/CharacterAssets/MannequinSkeleton/` |
| Environment | `Content/Marketplace/City/`: **Indian Street – Modular City** and **Indian Citizens – City NPCs Pack**. **Each pack exists twice** (en-dash and underscore names, ~2.4 GB total). The user picks one copy of each and deletes the other in the editor (Fix Up Redirectors first). |
| NPC pack skeletons | Per-character skeletons (e.g. `Indian_woman_4_Skeleton`), so they are **not** the UE mannequin and need IK retargeting. Not needed for the blockout. |
| Broken config | `GameDefaultMap` / `GlobalDefaultGameMode` point to `/Game/ThirdPerson/...`, which **doesn't exist**. Fixed in M0. |
| Plugins enabled | `GameplayStateTree` is enabled but unused (rule 8). Disable it in M0. |
| Renderer config | PC settings (Lumen, VSM, ray tracing, DX12/SM6, distance fields) → replaced in M0 (§5). |
| Source control | **No git.** M0 runs `git init` with a UE `.gitignore` (Git LFS for `*.uasset`/`*.umap`). |
| Test device | **Q2 — unknown** |

### 2.1 Build.cs (target)
```csharp
PublicDependencyModuleNames.AddRange(new string[] {
    "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
    "AIModule", "NavigationSystem", "GameplayTasks",
    "PhysicsCore", "Niagara", "UMG", "Slate", "SlateCore",
    "ALSV4_CPP"
});
```

### 2.2 Asset sources and licences
| Asset | Source | Licence status |
|---|---|---|
| Locomotion | ALS-Community (in project) | MIT ✅ |
| Fist / melee anims | **"UE 5.6 melee demo"** — presumably the **Combat variant of the 5.6 Third Person template** (Q3) | Epic content, usable in UE projects ✅. It's on the **UE5 Manny** skeleton, so it must be **retargeted to the ALS skeleton** (IK Retargeter). |
| Pistol mesh | Tutorial series ("Legend" channel, ALSv4 playlist) points to **Military Weapons Dark / Silver** (Epic, Fab) | Fab Standard licence — the user confirms on Fab when adding ✅ |
| Shooting anims | The same tutorials point to the **Animation Starter Pack** (Epic, Fab; UE4 skeleton, close to ALS) and **Mixamo** | ASP ✅ / Mixamo: Adobe terms allow game use ✅ |
| Tutorial extras (impact FX, SFX) | MEGA links in the tutorial descriptions | ⚠️ **No licence stated.** OK for the prototype, but replace before any release. |
| Tutorial "project file" | Patreon (paid) | Not used. We write our own C++. |
| MrWhiz TPS starter pack | Google Drive, request-gated | ⚠️ No licence stated. Avoid unless the author confirms. |

The playlist's **Blueprint logic is not used**. We take only assets (meshes, anims, sounds), and our C++ replaces the logic.

---

## 3. ALS v4 (ALS-Community) — keep / strip

### 3.1 Keep
`AALSBaseCharacter` / `AALSCharacter`, `UALSCharacterMovementComponent`, `UALSCharacterAnimInstance`, `AALSPlayerCameraManager` + `UALSPlayerCameraBehavior`, `AALSPlayerController` (as a reference or base for input), the anim notifies used by the AnimBP (footstep, overlay override, early blend-out, movement action), and the libraries (`ALSMathLibrary`, struct/enum libraries).

### 3.2 Verified API (from `ALSBaseCharacter.h` / `ALSCharacterEnumLibrary.h`)
- `SetOverlayState(EALSOverlayState, bool bForce=false)`: we use `Default` (fists) and `PistolOneHanded` or `PistolTwoHanded`.
- `SetRotationMode(EALSRotationMode)` / `SetDesiredRotationMode`: `VelocityDirection`, `LookingDirection`, `Aiming`.
- `SetStance(EALSStance)` / `SetDesiredStance`: `Standing`, `Crouching` (used by soft cover).
- `SetGait` / `SetDesiredGait`: `Walking`, `Running`, `Sprinting`.
- `RagdollStart()` / `RagdollEnd()`: used for player death.
- `Replicated_PlayMontage(UAnimMontage*, float)` exists. We play montages locally (single-player).
- **AnimBP slot names: still unverified.** Check in M1 by opening `ALS_AnimBP` (user screenshot) before wiring the fire, reload and punch montages.

### 3.3 Strip (C++, in M1, one compile per step)
| Remove | Why |
|---|---|
| `ALSAIController`, `ALS_BTTask_*` | We use our own AI, with no BTs. NPCs don't use ALS at all. |
| `ALSDebugComponent` (or compile it out of Shipping) | Debug drawing; costs ticks |
| `ALSMantleComponent` and the mantle calls | No climbing in the slice; saves traces and anim cost |
| First-person view mode paths | Third-person only |
| Network RPC wrappers (`Server_*`, `Multicast_*`) | Single-player. Strip only if it's a clean removal; harmless otherwise. |
| Unused overlay *logic* (Bow, Torch, Binoculars, Box, Barrel, Rifle, Injured, HandsTied, Feminine) | **The enum values stay** (asset serialization). Only the C++ branches go. |

### 3.4 Strip in the AnimBP (user, in the editor, with Claude Code's steps)
Foot IK and foot locking (biggest CPU cost), unused overlay layers, mantle, rolling and get-up (if ragdoll get-up isn't needed), and hand IK for overlays other than pistol. Enable **URO** (update rate optimisation) and skeletal LODs. Keep: grounded locomotion, crouch, aiming, pistol overlay, the upper-body slot.

**Profile gate (end of M1):** the stripped ALS player, alone in the blockout lane on the target phone, must hold **30 fps** with headroom (game thread < 20 ms). If not, switch the player to a **lite locomotion setup** (a plain AnimBP: blendspace + crouch + aim offset + the same overlay idea) and keep the C++ API the same, so later modules don't change.

---

## 4. Build & compile

Compile with the editor **closed**:
```bat
"C:\Program Files\Epic Games\UE_5.6\Engine\Build\BatchFiles\Build.bat" GTAIndiaEditor Win64 Development -Project="D:\Naresh\UnrealProject\GTAIndia\GTAIndia.uproject" -WaitMutex -NoHotReload
```
- **`.cpp`-only changes with the editor open:** Live Coding (Ctrl+Alt+F11).
- **Header or UPROPERTY changes:** close the editor and do a full build.
- **Android packaging:** from M1's profile gate onward, the user packages with the editor's Platforms → Android (ASTC) menu. Claude Code gives the exact SDK/NDK versions UE 5.6 expects (from `Engine/Config/Android/AndroidSDK...` / docs) in M0.

**Folder layout**
```
Source/GTAIndia/
  Core/        HVGameMode, HVPlayerController, HVTypes.h (EHVTeam, helpers)
  Player/      HVPlayerCharacter (: AALSCharacter), HVCoverComponent, HVInteractionComponent
  Input/       HVTouchInputWidget (virtual stick + buttons), HVAimAssistComponent
  Combat/      HVHealthComponent, HVCombatComponent (melee + gun), HVWeapon
  AI/          HVNPCBase, HVNPCAIController (shared state machine), HVCoverPoint, HVTeamTokenSubsystem
  Gangwar/     HVEncounterManager, HVZoneTrigger, HVGetawayVan
  Phase1/      HVBhai, HVShopkeeper, HVInteractable (interface)
  Dialogue/    HVDialogueTypes.h, HVDialogueSubsystem
  Mission/     HVMissionSubsystem
  UI/          HVHUDWidget, HVCrosshairWidget, HVSubtitleWidget, HVEndScreenWidget
Content/Data/Import/   (dialogue JSON written by Claude Code)
Content/ThirdParty/    (downloaded packs — never edited by Claude Code)
```

---

## 5. Mobile performance budget (target: 4 GB, Android 10–12, Adreno 610 / Mali-G52 class)

| Item | Budget / setting |
|---|---|
| Frame rate | Locked **30 fps**. Game thread < 20 ms, GPU < 28 ms. |
| Rendering | Mobile renderer, **Vulkan** with **ES3.1** fallback, min SDK 29 (Android 10). **Off:** Lumen, Nanite, VSM, ray tracing, distance fields, SSR, motion blur, bloom (or cheap). Mobile forward shading. Screen percentage 70–80 (tunable). MSAA off or 2×. |
| Lighting | 1 movable directional (**1 CSM cascade**, short distance) + skylight. Night = recoloured directional + 1–2 cheap point lights without shadows. No dynamic shadows from point lights. |
| Memory | Peak < **1.5 GB** process. Textures max 1024 (characters ≤ 1024, props ≤ 512), ASTC, texture streaming on. |
| Draw calls / tris | < **300** draw calls, < **200k** tris on screen. Merge or instance blockout and lane props. HLOD or cull distances. |
| Characters | Player ≤ 15k tris. NPCs ≤ 8k tris with 2–3 LODs. **Max 8 animated characters active** (player + 2 allies + ≤ 4 cops + 1 spare). |
| AI | Tick at 10 Hz (timers), not every frame. Perception sight only. Max 2 peeking per team. |
| Anim | URO on all NPCs, `VisibilityBasedAnimTickOption = OnlyTickPoseWhenRendered`, no foot IK on NPCs. NPC AnimBP is a simple blendspace + aim offset + crouch. |
| FX / audio | Pooled impact FX, ≤ 3 active muzzle flashes, no dismemberment, decals capped at 20. Audio is compressed, with ≤ 16 voices. |
| Package | APK + OBB < 1 GB. Cook only the slice map (Primary Asset Labels or a cook list). |

**Profiling routine (every module from M1):** `stat unit`, `stat fps`, `stat anim`, and `memreport` on device. Note the numbers in the module hand-over.

---

## 6. Architecture

```
Player (AHVPlayerCharacter : AALSCharacter)
 ├─ CombatComponent ── melee combo (fists) / AHVWeapon pistol hitscan ──► HealthComponent
 ├─ CoverComponent (soft cover: auto-crouch near low cover, stand to aim)
 ├─ AimAssistComponent (target selection, friction, snap on aim)
 ├─ HealthComponent (Team = Gang, regen)
 └─ InteractionComponent ──► IHVInteractable (Bhai, Shopkeeper, Van)

AHVNPCBase (ACharacter, simple AnimBP — NOT ALS)
 ├─ HealthComponent (Team = Gang | Police | Civilian)
 ├─ CombatComponent (same component as the player: melee or gun)
 └─ AHVNPCAIController (one state machine, team-aware, mode Melee or Shooter)
        ▲ TeamTokenSubsystem (peek tokens per team)
        ▲ HVCoverPoint (Side = Gang | Police, ZoneIndex)

EncounterManager (zones, spawns, checkpoints) ──► Mission ──► HUD / end card
```
Communication is through **delegates** (BP: Event Dispatchers). There are no hard references between NPCs.

### 6.1 Teams — `HVTypes.h`
`enum class EHVTeam : uint8 { Gang, Police, Civilian };` Hostility: Gang ⟷ Police are hostile. Civilians are hostile to no one, and nobody targets them. **No friendly fire:** `HealthComponent` ignores damage from the same team. Perception uses `IGenericTeamAgentInterface` (team id = `EHVTeam`) so sight filtering is free.

### 6.2 Health — `UHVHealthComponent`
`MaxHealth`, `Health`, `Team`, `bIsDead`, `bRegenerates` / `RegenDelay` / `RegenRate`. It hooks `OnTakeAnyDamage` and `OnTakePointDamage` (headshot = bone name check), and fires `OnHealthChanged` and `OnDied`. On death: the player uses `RagdollStart()`; NPCs play a death montage, then ragdoll and disable collision. Allies **don't die permanently**: they go down, then revive after 10 s (keeps the slice forgiving; tunable).

### 6.3 Combat — `UHVCombatComponent`
- **Melee (fists):**
  - A 3-hit light combo from the 5.6 Combat-variant anims (retargeted).
  - Input buffer of 0.3 s.
  - Sphere overlap at an anim-notify or timer hit frame.
  - Hit-react montage on the victim, plus a tiny hit-stop (0.05 s time dilation on both) and camera shake. This is what makes it feel punchy.
  - Soft lock-on: rotate toward the nearest enemy in a 60° cone.
- **Pistol — `AHVWeapon`:** Damage 25, Headshot ×2, FireInterval 0.25, Mag 12, Reserve 60, Reload 1.5 s, Range 5000, HipSpread 4°, AimSpread 0.8°.
  - **Trace path:** trace from the camera through the screen centre to get the aim point, then trace from the muzzle to that point. Cover blocks shots, and the trace ignores the owner and the weapon.
  - **Overlay and aim:** `SetOverlayState(PistolOneHanded)` on equip; `SetRotationMode(Aiming)` on aim.
  - **FX:** fire and reload montages on the verified upper-body slot, pooled muzzle and impact FX, sound, and an auto-reload on an empty mag (mobile-friendly).
- NPCs use the **same component**, with a spread curve by distance and a first-shot grace.

### 6.4 Touch controls + aim assist (mobile)
- **Layout:** left side is a virtual joystick (floating). Right side is drag-to-look. Buttons: **Fire** (hold = auto-fire at the weapon rate), **Aim**, **Punch** (Phase 1, swaps with Fire), **Reload**, **Crouch**, **Interact** (contextual, shows only when available).
- **Implementation:** a UMG widget feeding Enhanced Input (`IA_Move`, `IA_Look`, `IA_Fire`, `IA_Aim`, `IA_Reload`, `IA_Crouch`, `IA_Interact`, `IA_Punch`). Keyboard and mouse still work in PIE.
- **Aim assist:**
  - On Aim press, snap to the best target in a 15° cone within range, favouring the chest.
  - While the crosshair is over an enemy, look sensitivity drops to 50% ("friction").
  - Gentle magnetism of 2°/s.
  - All values are tunable, and you can switch it off.

### 6.5 Soft cover — `UHVCoverComponent`
- **Detection:** every 0.1 s, traces at knee and chest height find an obstacle 60–130 cm high within 80 cm.
- **Not aiming:** `SetDesiredStance(Crouching)` and `bInCover = true`. The HUD shows a "COVER" icon.
- **Aiming in cover:** stand (peek). Releasing aim crouches again.
- Cover is real geometry and blocks traces. There's no fake damage reduction.

### 6.6 NPC AI — `AHVNPCAIController` (one class, two modes)
| State | Shooter mode (cops, allies) | Melee mode (shop goons, shopkeeper) |
|---|---|---|
| `Idle` | Wait for the zone to activate | Wait for the fight to start |
| `MoveToCover` | Pick a free cover point on **its side**, in the active zone, with LOS to the target from standing height, ≥ `MinEngageDistance` 600 → reserve → MoveTo | — |
| `Engage` | `InCover` (1.5–3 s) → `PeekAndShoot` (needs a team **peek token**, max 2) → burst of 3 → back to cover | Approach → circle at 200 cm → attack when a **melee token** is free (max 1 attacker at a time, Arkham-style) |
| `Reposition` | After 3 bursts, or when the target is flanked (no LOS) | — |
| `Follow` (allies) | When the player moves ahead > 15 m or enters the next zone → move to cover points of the next zone | — |
| `Down` / `Dead` | Release cover, notify the encounter | Surrender (shopkeeper at ≤ 30% HP) / KO |

- **Targeting:** the nearest perceived hostile with LOS, re-evaluated every 0.5 s. Cops target the player 60% of the time, and allies when allies are closer.
- **Ally damage is reduced** (×0.5) so allies help but the player gets the kills. Tunable.

### 6.7 Encounter — `AHVEncounterManager`
- `TArray<FHVZone>`: spawn points (police), cover points (both sides), ally spawn or follow points, police count, and an `AHVZoneTrigger`.
- Zone cleared → objective "Aage badho!". Pushing early is allowed.
- **Checkpoint** at each zone start: on death, fade → respawn with full health, ≥ 1 mag, allies revived, and the zone reset.
- Police per zone are 2 / 3 / 4, and `Heat` is a fixed tunable (police memory is cut).
- Delegates: `OnZoneActivated`, `OnZoneCleared`, `OnEncounterComplete`. `AHVGetawayVan` is interactable once zone 3 is cleared or reached → win.

### 6.8 Phase 1 pieces (minimal)
- **Interaction:** `IHVInteractable` (BlueprintNativeEvent `CanInteract`, `Interact`, `GetPromptText`) + a sphere trace every 0.1 s.
- **Dialogue:**
  - `FHVDialogueLine : FTableRowBase` holds `{Speaker, Line, Duration, NextRow, Choices[], EventTag}`. Voice (`TSoftObjectPtr<USoundBase>`) is optional.
  - Subtitle UI only. Tap to advance.
  - Event tags: `Mission_AcceptHafta`, `Shop_Refused`, `Mission_HaftaComplete` (gives the pistol), `Raid_Start`.
- **Shopkeeper:** Idle → Refused → Fighting (melee mode + goons) → Surrendered → Paid (₹2000).
- **Mission:** `UHVMissionSubsystem` steps are `TalkToBhai → CollectHafta → ReturnToBhai → GangWar → Complete` (+ `Failed`), with `OnStepChanged` and the objective text.
- **Phase 1 → 2:** the **same level**. Lighting is switched to night and the raid actors are enabled (no level load, no persistence).

### 6.9 UI (simple)
- **HUD:** health bar, money, objective line, ammo `12 / 60`, cover icon, interact prompt, crosshair (gap = spread, red over an enemy, hit marker).
- **Other widgets:** subtitle box with an optional choice row, end card (Win / Fail + Restart), and the touch controls.
- **Style:** one font. Hindi in **Roman (Hinglish)** by default, so no Devanagari font is needed. If Devanagari is wanted, import Noto Sans Devanagari as a composite font.

---

## 7. Default tuning
| Value | Default |
|---|---|
| Player HP / RegenDelay / RegenRate | 100 / 4 s / 25 per s |
| Melee damage / combo window / hit-stop | 15 / 0.3 s / 0.05 s |
| Shopkeeper HP / surrender at / goon HP | 60 / 30% / 40 |
| Pistol (see §6.3) | 25 dmg, ×2 head, 0.25 s, 12/60, 1.5 s |
| Cop HP / dmg per hit / burst / spread | 60 / 8 / 3 / 3° + 1° per 10 m |
| Ally HP / dmg multiplier / revive | 100 / 0.5 / 10 s |
| Peek tokens per team / melee tokens | 2 / 1 |
| Police per zone | 2 / 3 / 4 |
| Cover detect min / max / distance | 60 / 130 / 80 cm |
| Aim assist cone / friction / magnetism | 15° / 0.5 / 2°/s |
| Sight radius / lose / FOV | 1500 / 1800 / 75° |

---

## 8. Modules (each ends with a user test)

**M0 — Setup (Claude Code + user)**
- `git init` + `.gitignore` + LFS.
- Delete the ALS plugin's `Binaries/` and `Intermediate/`, add `ALSV4_CPP` to the `.uproject`, disable `GameplayStateTree`, update Build.cs, and **compile on 5.6** (fix 5.4 → 5.6 API breaks).
- Fix `GameDefaultMap` and `GlobalDefaultGameMode`. Switch to mobile renderer settings (§5).
- List the Android SDK/NDK requirements.
- *Test:* the project opens, the ALS demo map runs in PIE, and an empty map packages and runs on the phone.

**M1 — Player on stripped ALS + touch controls + PROFILE GATE**
- `AHVPlayerCharacter : AALSCharacter`, `AHVGameMode`, `AHVPlayerController`, `HVTypes.h`, the ALS C++ strip (§3.3), the touch widget and input actions.
- The user does the AnimBP trim (§3.4), creates `BP_HVPlayer` (ALS mannequin), and blocks out the lane in grey boxes (§9).
- *Test:* walk, run, sprint, crouch, jump on keyboard and touch, plus **30 fps on the phone** in the lane. Fail → lite locomotion, decided before M2.

**M2 — Health + fists**
- `UHVHealthComponent`, `UHVCombatComponent` (melee), and a test dummy `AHVNPCBase`.
- The user retargets the 5.6 Combat-variant punches to the ALS skeleton.
- *Test:* 3-hit combo, buffer, hit-stop, hit react, KO, soft lock-on; feels good on touch.

**M3 — Pistol + aim assist + crosshair + ammo HUD**
- *Test:*
  - The pistol overlay pose shows, and aiming narrows the camera.
  - Fire gives flash, sound and impact. Headshot ×2.
  - Reload and auto-reload on empty work.
  - Cover in front of the muzzle blocks shots.
  - Aim assist snaps or helps on the phone.

**M4 — Soft cover + regen + cover icon**
- *Test:* near a crate you auto-crouch; aim → peek; release → crouch; regen starts 4 s after the last hit.

**M5 — NPC AI (shooter mode): cops + allies**
- `AHVNPCAIController`, `AHVCoverPoint`, `UHVTeamTokenSubsystem`, team interface.
- The user makes `BP_Cop` and `BP_Ally` (mannequin + simple AnimBP + weapon) and places 6 cover points.
- *Test:*
  - Both sides take cover, peek and shoot each other.
  - At most 2 peek per team. No friendly fire.
  - Hiding fully protects the player.
  - Flanking causes a reposition.
  - Allies follow you and go down and revive.
  - 30 fps with 2 allies + 4 cops on the phone.

**M6 — Gang-war encounter**
- `AHVEncounterManager`, zone triggers, checkpoints, `AHVGetawayVan`, end card.
- The user places the zones (§9).
- *Test:* zones activate in order; death → checkpoint with the zone reset; the van gives the win screen.

**M7 — Phase 1: interaction, dialogue, Bhai, shopkeeper + goons (melee mode), mission flow**
- Claude Code writes the dialogue JSON after the user approves the lines.
- *Test:* Bhai → shop → choice → fist fight → surrender → money → Bhai gives the pistol.

**M8 — Hook + polish + device pass**
- Phase 1 → night → gang war in one run, barks, camera shake, hit markers, tuning, final profiling, APK.
- *Test:* one continuous run on the phone at 30 fps. The user records a video.

**Riskiest:** M0 (ALS 5.4 → 5.6 compile), M1 (perf gate + touch feel), M5 (two-team AI). Each has a fallback: fix the compile errors, use lite locomotion, and drop allies to "follow + shoot from fixed cover", respectively.

---

## 9. Blockout layout (one lane, both phases)
The lane is about 80 m along +X and about 12 m wide, in grey boxes. Real Indian Street pieces are used only at hero spots, later.

| Spot | X | Phase 1 | Phase 2 |
|---|---|---|---|
| Bhai's adda / PlayerStart | 0–5 | Mission giver | Raid start, checkpoint 1, allies spawn |
| Tea stall | 20 L | Dressing | Low cover |
| Kirana shop | 45 L | Hafta fight | Zone 2 start, checkpoint 2 |
| Chowki corner | 65 | — | Zone 3 police spawn |
| Van | 78 | — | Goal |

- **Low cover:** every 6–10 m, alternating sides, 80–110 cm high, with flanking routes.
- **Zone triggers:** X 15 / 45 / 62.
- **Cover points:** 3–4 per side per zone.
- **NavMesh:** a NavMeshBoundsVolume over the whole lane. Gaps must be ≥ 1 m.

---

## 10. Open questions (answer before or at M0)
1. **Witnesses, police memory and disguise:** cut to stretch, as in this plan? (Recommended — it keeps the slice on beating and shooting.)
2. **Target test phone(s):** model and chipset (e.g. Redmi 9 / Helio G80, Samsung A12)? The perf gate needs a real device.
3. **"UE 5.6 melee demo"** = the **Combat variant of the UE 5.6 Third Person template**? Or a different sample (link)?
4. **Dialogue:** the Patil lines were for a different game. Should Claude Code draft short Mumbai-street Hinglish placeholder lines (Bhai, shopkeeper, raid, ally barks) for your approval, or will you write them? Voice audio: subtitles only for now?
5. **Deadline:** how many days? (Sets whether stretch items are even considered.)
6. **Player dummy:** use the ALS mannequin for all of blockout (recommended) and retarget an Indian Citizens character later?
7. **Duplicate city packs:** OK to delete one copy of each in the editor (saves ~1.2 GB)? Which copy do your maps reference?

## 11. Known gotchas
- **ALS-Community targets 5.4.** Expect deprecation and API errors on 5.6; fix them in M0, one by one.
- **Never remove enum or UPROPERTY values from ALS C++.** Assets will fail to load.
- **Melee anims are on the UE5 Manny skeleton and ALS uses a UE4-style skeleton.** Use the IK Retargeter. Root-motion punches need "Enable Root Motion" kept consistent with ALS.
- **AI can't see** → the stimuli source isn't registered for Sight, the team attitude is wrong, or `AutoPossessAI` isn't `PlacedInWorldOrSpawned`.
- **MoveTo does nothing** → no NavMesh, or gaps narrower than the capsule.
- **Shots hit the shooter or pass through cover** → check trace channels and ignore lists.
- **Mobile:** a material that renders on PC can break on ES3.1/Vulkan (too many samplers). Test on device every module.
- **Pack meshes may be Nanite-only** → enable a fallback mesh or disable Nanite on them for mobile.
