# Character Hierarchy Refactor — PLAN (stage 1, awaiting approval)

Date 2026-11-26. Nothing is edited yet. Stage 2 starts only after the user says "approved".
Sources read: `HVPlayerCharacter`, `HVNPCCharacter`, `HVMissionNPC`, `HVShopkeeper`, `HVInteractable.h`, `HVInteractionComponent.cpp`, `HVHealth/CombatComponent.h`, `HVHUDWidget.cpp`, `HVMarkerPointComponent.h`, `HVMissionMarker.cpp`, `HVNPCDevMenu.cpp`, `HVMissionDevMenu.cpp`, `setup_mission_assets.py`.

---

## 1. Target

```
AALSCharacter
 └─ AHVCharacterBase        (Core/)  NEW
     │   Team + IGenericTeamAgentInterface, HealthComponent, CombatComponent, StimuliSource,
     │   shirt tint, DisplayName, virtual HandleDeath
     ├─ AHVPlayerCharacter  (Player/)  input-side game state: appearance/headgear, money, crime flag,
     │                                 interaction, inventory, pistol flag, punch
     └─ AHVNPCCharacter     (AI/)      mobile throttling, CombatStyle, plain AI controller, TeamColor
         └─ AHVShopkeeper   (Phase1/)  only the fight / surrender / go-home state machine

UActorComponent
 ├─ UHVDialogueComponent    (Phase1/) NEW — replaces AHVMissionNPC; implements IHVInteractable
 └─ UHVMarkerPointComponent (Phase1/) unchanged, added per NPC in the Blueprint
```
- `AHVMissionNPC` is **deleted**. No `AHVCop` / `AHVAlly` — they are Blueprint children of `AHVNPCCharacter` set up by data.
- 1 new character class + 1 new component. Net: −1 class (MissionNPC), no duplicated Team/stimuli/tint code.

## 2. What moves (every member)

### 2.1 → `AHVCharacterBase` (from both Player and NPC)
| Member | From | Notes |
|---|---|---|
| `EHVTeam Team` (`Hafta|Team`) | Player + NPC | **Default is set in each subclass ctor** (Player Gang, NPC Police, Shopkeeper Civilian), not in the header, so each BP's inherited default is unchanged. Base default = Civilian. |
| `GetGenericTeamId()` | both | + optional `GetTeamAttitudeTowards()`: Gang⟷Police hostile, Civilian neutral (default UE rule would make Civilian hostile to everyone; M5 needs this). |
| `HealthComponent`, `CombatComponent` (same subobject names) | Player + MissionNPC | Player ctor still sets `bRegenerates = true`; Shopkeeper ctor `MaxHealth = 60`. |
| `StimuliSource` + sight registration in `BeginPlay` | both | |
| `ShirtMaterialSlots`, `ShirtColorParameter`, `ShirtMaterials`, create-dynamic-materials code | both | New `SetShirtTint(FLinearColor)`. Player's `ApplyAppearance` and NPC's `ApplyTeamColor` both call it. Player keeps `ShirtColors` map + `Appearance`. NPC keeps `TeamColor` + `bApplyTeamColor`. |
| `FText DisplayName` | MissionNPC | HUD enemy bar casts to `AHVCharacterBase` instead of `AHVMissionNPC` (so cops/goons get names too). |
| `virtual void HandleDeath(AActor* Killer)` bound to `HealthComponent->OnDied` | Player (`HandleDied`) | Base: `CombatComponent->CancelAttack()`. Player override: + `RagdollStart()` + `FailMission()` (exact current code). NPC: no new behaviour now (ragdoll/death montage = M5; open question Q2). |

### 2.2 Stays on `AHVPlayerCharacter`
`Appearance`, `OnAppearanceChanged`, `Cycle*/Toggle*/SetAppearance`, `ShirtColors`, headgear/face-cover components + props, `HeadAttachBone`, `Money` + `OnMoneyChanged`, `StartMoney`, crime flag, `InteractionComponent`, `InventoryComponent`, `bHasPistol`/`GivePistol`/`OnPistolGiven`, `Punch()`, `HandleMeleeHit` (flags crime), dev-menu register, debug text, ALS-debug colour-reset rebinding.

### 2.3 Stays on `AHVNPCCharacter` (now `: AHVCharacterBase`)
`CombatStyle` + `SetCombatStyle`, all performance/throttle props + `Tick` override (skips `AALSCharacter::Tick`), `bApplyMobileOptimizations`, `bCastShadow`, `TeamColor`, `bApplyTeamColor`, AIController setup. **Removed** from it: `Team`, `StimuliSource`, `ShirtMaterialSlots`, `ShirtColorParameter`, `ShirtMaterials`, `GetGenericTeamId`.

### 2.4 `AHVMissionNPC` → `UHVDialogueComponent`
| Old (MissionNPC) | New |
|---|---|
| `StepDialogueRows`, `IdleRow`, `PromptText`, `DialogueTableOverride`, `bFacePlayerOnInteract` | same names on `UHVDialogueComponent` |
| `CanInteract/Interact/GetPromptText` | component implements `IHVInteractable`; `Interact` turns the **owner** toward the player |
| `PickDialogueRow()` virtual, `IsInteractionBlocked()` virtual | replaced by two setters the owner calls: `SetRowOverride(FName)` and `SetTalkBlocked(bool)` (no subclassing needed) |
| `DisplayName` | → `AHVCharacterBase` |
| `MarkerTargetId` + `PostInitializeComponents` copy | **dropped**; `UHVMarkerPointComponent::TargetId` is the single source |
| `MarkerPoint` native subobject | becomes a Blueprint-added component named `MarkerPoint` on BP_Bhai / BP_Shopkeeper (same name, TargetId and relative location copied) |
| `HealthComponent`, `CombatComponent` | base class |

**Interaction scan change** (`HVInteractionComponent.cpp:60`, `:64`, `:81`, `:113`, `:117`): the scan currently needs the *actor* to implement `IHVInteractable`. New helper `IHVInteractable::Find(AActor*)` returns the actor itself or any of its components implementing the interface. Scan/`TryInteract` call `Execute_*` on that `UObject*`. Van and tea stall can still be plain actors. Focus stays `AActor*`.

### 2.5 `AHVShopkeeper` (now `: AHVNPCCharacter`)
- Ctor: `Team = Civilian`, `MaxHealth = 60`.
- `PickDialogueRow()` override → in `BeginPlay`/state changes: `DialogueComponent->SetRowOverride(PaidIdleRow)` when `Paid`, cleared otherwise.
- `IsInteractionBlocked()` override → `SetTalkBlocked(State is Refused/Fighting/Surrendered)` on state change.
- Uses `FindComponentByClass<UHVDialogueComponent>()` for `GetDialogueTable()` (Surrender row start).
- Everything else (fight, surrender, return home) unchanged.

### 2.6 Other call sites
| File | Change |
|---|---|
| `HVHUDWidget.cpp:124` | `Cast<AHVMissionNPC>` → `Cast<AHVCharacterBase>` (`DisplayName`) |
| `HVNPCDevMenu.cpp` | none (`TActorIterator<AHVNPCCharacter>` already includes Bhai/Gupta) |
| `HVMissionDevMenu.cpp` | none |
| `HVMissionSubsystem`, `HVPlayerController`, touch widget | none (still `AHVPlayerCharacter`) |
| `HVHealthComponent.cpp:21` | none (still casts the owner to `IGenericTeamAgentInterface`) |

New files: `Core/HVCharacterBase.{h,cpp}`, `Phase1/HVDialogueComponent.{h,cpp}`. Deleted: `Phase1/HVMissionNPC.{h,cpp}`. Teaching comments with BP equivalents on every class.

## 3. Blueprint migration

Assets: `BP_HVPlayer`, `BP_NPC`, `BP_Bhai`, `BP_Shopkeeper` (+ placed `HV_Bhai`, `HV_Shopkeeper` in `L_Lane`).

**Why it is mostly safe:** `BP_HVPlayer` and `BP_NPC` keep their C++ parents (`AHVPlayerCharacter`, `AHVNPCCharacter`). Property/component names are unchanged and serialization is by name, so values survive a move to a base class. Component subobject names stay `HealthComponent`, `CombatComponent`, `StimuliSource`. Only the two mission BPs need work.

Order matters because the old properties vanish once `AHVMissionNPC` is gone:

0. **Snapshot first** (editor closed): copy `Content/Main/Blueprint/**` + the level to `Saved/PreHierarchySnapshot/` (no git). Script `Content/Main/Python/export_character_state.py` dumps CDO values to `Saved/PreHierarchySnapshot/state.json`: BP_HVPlayer, BP_NPC, BP_Bhai, BP_Shopkeeper (all properties on the plan's lists + MaxHealth, MeleeData, RegenDelay, Team, TeamColor, StepDialogueRows, IdleRow, PromptText, DisplayName, DialogueTableOverride, bFacePlayerOnInteract, MarkerTargetId, MarkerPoint TargetId/location, shop props) **and** per-instance overrides of the placed Bhai/Shopkeeper.
1. **Build** (editor closed, plan v4 §4 command).
2. **CoreRedirect** in `Config/DefaultEngine.ini` so `BP_Bhai` still loads (this is the only renamed/removed class):
   ```
   [CoreRedirects]
   +ClassRedirects=(OldName="/Script/GTAIndia.HVMissionNPC",NewName="/Script/GTAIndia.HVNPCCharacter")
   ```
   `BP_Shopkeeper` needs no redirect (its parent `AHVShopkeeper` survives).
3. **`Content/Main/Python/migrate_character_hierarchy.py`** (BlueprintTools; headless, editor closed). Idempotent. For `BP_Bhai` and `BP_Shopkeeper`:
   - confirm `reparent_blueprint` target (Bhai → `/Script/GTAIndia.HVNPCCharacter`; Shopkeeper stays `HVShopkeeper`),
   - `add_component` `DialogueComponent` (`HVDialogueComponent`) and `MarkerPoint` (`HVMarkerPointComponent`),
   - apply the snapshot values (`StepDialogueRows` text format as in `setup_mission_assets.py`; `DisplayName` to the NPC; `TargetId` to the marker),
   - `compile_and_save`.
   For `BP_HVPlayer`, `BP_NPC`: no edit; just load + `compile_and_save` to re-serialize against the new base.
4. **Verify** (same script, `--verify`): read every snapshot value back from the compiled CDO and diff against `state.json`; also the placed level instances. Print a table; any diff = stop.
5. Resave the map; delete the redirect later only after all assets are resaved (keep it; it is harmless).

Anything the tools can't do (e.g. instance overrides that don't survive) → exact editor steps in the handover.

## 4. Risks

| # | Risk | Mitigation |
|---|---|---|
| 1 | Header/UPROPERTY change → editor must be closed; **two other sessions edit nearby files** (weapon-wheel: `HVPlayerCharacter`, inventory, UI; mission-marker: `HVMissionMarker`, `HVMarkerPointComponent`). Merge clash. | Stage 2 does not start until both report done. I will re-read the files then. |
| 2 | `BP_Bhai` fails to load after `AHVMissionNPC` is removed (missing parent). | Snapshot (step 0) + CoreRedirect + backup copy. Fallback: restore the copy, reparent first, then delete the class. |
| 3 | Values lost when properties leave the class (e.g. `StepDialogueRows`). | Snapshot JSON + read-back diff. |
| 4 | Placed instance overrides on the old native `MarkerPoint` not matching the new BP component. | Check in the verify step; fix by script or one editor step. |
| 5 | Same-name inherited component moved to a base class loses the BP's overrides. | Same subobject name + same outer (the BP CDO) so overrides persist; verified in the diff (`MeleeData`, `MaxHealth`, regen). |
| 6 | Subclass default `Team` changing silently. | Defaults stay in subclass ctors; diff checks `Team` on all four BPs and the placed instances. |
| 7 | Interaction scan regressions (prompts for Bhai/Gupta). | Checklist below; the scan keeps radius/facing rules. |
| 8 | Every NPC (incl. BP_NPC test spawns) now has health + combat. | Cost: 2 inert components, no tick (regen is a timer). Within the NPC perf budget; re-check with the dev-menu AI tab. |
| 9 | Player death regressions (RagdollStart / FailMission order). | Moved verbatim into the `AHVPlayerCharacter::HandleDeath` override. |
| 10 | Component implementing a UINTERFACE: `ImplementsInterface` on the *actor* is now false for Bhai. Any other code testing the actor? | Only `HVInteractionComponent` does (grep verified). |

## 5. Test checklist (in-engine, also goes in the handover)
1. Project opens, no load errors for BP_HVPlayer / BP_NPC / BP_Bhai / BP_Shopkeeper; `L_Lane` loads.
2. Snapshot diff report shows **0 differences** (player, NPC, Bhai, Gupta + level instances).
3. Full Phase 1: talk to Bhai → shop → choice → fight → surrender → ₹2000 → Gupta walks home → return to Bhai → pistol.
4. Interact prompt shows for Bhai/Gupta only when allowed; hidden during Gupta's fight and during any dialogue.
5. Gupta: fight starts after refusing, hits you, surrenders at 30%, no further damage.
6. Hit bar shows **"Gupta"** (DisplayName) when you punch him; test NPC shows its own/empty name.
7. No friendly fire: Bhai (Gang) and the player do not damage each other; a spawned Police NPC and Gang NPC don't hurt their own team.
8. Player death (dev menu: damage/kill) → ragdoll + fail screen, same as before; Restart works.
9. Mission marker still follows Bhai/Gupta.
10. Dev menu: **AI** tab (counts, throttle/shadow toggles, spawn +1/+5, weapon pose, wander) and **Mission** tab (steps, events, surrender, pistol, fail) all work.
11. `BP_NPC` spawned test NPCs: shirt tint, weapon pose, throttling unchanged; they can now be punched (health).
12. Shirt tint on the player (F5) still works, including after toggling the ALS debug colours.
13. Packaged phone build: 30 fps unchanged (NPC count test from the dev menu).

## 6. Open questions
- **Q1** Marker: OK to make `MarkerPoint` a Blueprint-added component (not C++-created) on the two NPCs? (Needs the mission-marker session to be finished first.)
- **Q2** NPC death: leave "no behaviour" now (recommended; M5 adds death montage/ragdoll), or add `RagdollStart()` for NPCs now?
- **Q3** Include the `GetTeamAttitudeTowards` override (Gang⟷Police hostile, Civilian neutral) in the base now? Recommended yes — tiny, needed by M5/M8.
- **Q4** Confirm the weapon-wheel and mission-marker sessions are finished before stage 2 starts.
