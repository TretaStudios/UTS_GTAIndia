# Handover — Character hierarchy refactor (2026-11-26)

Plan: `CharacterHierarchy.md`. Status: **built (editor closed, clean), assets migrated, value diff = 0. Not yet play-tested in the editor.**
Decisions applied: Q1 marker = Blueprint component, Q2 NPC death = no new behaviour, Q3 team-attitude override included.

## What changed
```
AALSCharacter → AHVCharacterBase (Core/, Abstract) → AHVPlayerCharacter
                                                   → AHVNPCCharacter → AHVShopkeeper
UHVDialogueComponent (Phase1/)  replaces AHVMissionNPC (deleted)
```
| File | Change |
|---|---|
| `Core/HVCharacterBase.{h,cpp}` | **new**: `Team`, `IGenericTeamAgentInterface` (+ `GetTeamAttitudeTowards`: Gang⟷Police hostile, Civilian neutral), `HealthComponent`, `CombatComponent`, `StimuliSource`, `ShirtMaterialSlots/ShirtColorParameter`, `SetShirtTint`, `DisplayName`, virtual `HandleDeath` bound to `OnDied` |
| `Player/HVPlayerCharacter.*` | derives the base; Team/Health/Combat/Stimuli/shirt code removed; `HandleDeath` override = cancel attack + `RagdollStart` + `FailMission` (same as before); `ApplyAppearance` calls `SetShirtTint` |
| `AI/HVNPCCharacter.*` | derives the base; Team/Stimuli/shirt code removed; ctor sets `Team = Police`; tint via `SetShirtTint(TeamColor)` |
| `Phase1/HVDialogueComponent.*` | **new**: `StepDialogueRows`, `IdleRow`, `PromptText`, `DialogueTableOverride`, `bFacePlayerOnInteract`, `SetRowOverride`, `SetTalkBlocked`; implements `IHVInteractable` |
| `Phase1/HVShopkeeper.*` | derives `AHVNPCCharacter`; talk state pushed to the dialogue component by `SetState()`; only fight/surrender/home logic left |
| `Phase1/HVInteractable.*` | `IHVInteractable::Find(AActor*)` (actor itself, else a component that implements it) |
| `Player/HVInteractionComponent.cpp` | scan + `TryInteract` use `Find` |
| `UI/HVHUDWidget.cpp` | enemy name read from `AHVCharacterBase::DisplayName` |
| `Phase1/HVMissionNPC.*` | **deleted** |
| `Config/DefaultEngine.ini` | `[CoreRedirects]` `HVMissionNPC → HVNPCCharacter` |
| `Content/Main/Python/` | `export_character_state.py`, `migrate_character_hierarchy.py`, `verify_character_state.py` (new); `setup_mission_assets.py`, `setup_mission_markers.py` patched for the component layout |

## Assets
- `BP_Bhai`: parent now `AHVNPCCharacter`; added `DialogueComponent` + `MarkerPoint` (values carried over); **`Team = Gang` stored explicitly** (the old C++ ctor default was never saved in the BP).
- `BP_Shopkeeper`: parent `AHVShopkeeper`; same two components added.
- `BP_HVPlayer`, `BP_NPC`, `BP_NPC_Action`, `_Action_Police`, `_Civ`, `_Gang`: re-saved only.
- `L_Lane` re-saved (placed `HV_Bhai`, `HV_Shopkeeper`, 8 `BP_NPC*` unchanged).
- Verified: `Saved/PreHierarchySnapshot/state.json` (before) vs `state_after.json` → `verify_character_state.py` → **DIFFS: 0** for 8 Blueprints + 10 placed instances (Team, health, melee data, regen, inventory/interaction, appearance, marker, dialogue maps, shop tuning).
- Backup of Blueprint/Maps/Config/Source before the change: `Saved/PreHierarchySnapshot/`. Rollback = copy `Blueprint`, `Maps` back to `Content/Main/`, `Config`, `Source` back, rebuild.

## Notes / caveats
- The Blueprint component named `DialogueComponent` clashed with a private C++ UPROPERTY of the same name on the shopkeeper (BP got `DialogueComponent1`). Fixed: C++ member is `TalkComponent` (non-UPROPERTY); the stray component was removed by the script. If you see `DialogueComponent1` anywhere, tell me.
- `BP_Bhai`'s *Interact* now comes from the component; the actor no longer implements `IHVInteractable`.
- Every `BP_NPC`-derived character now has Health + Combat (inert, no tick). NPCs do **nothing** extra on death yet (M5 adds montage/ragdoll).
- `Docs/Mission/Architecture.md` / `Handover.md` still describe `AHVMissionNPC`; this file supersedes them.
- Keep the CoreRedirect in `DefaultEngine.ini`.
- Not run: Android/Shipping build, PIE play-through (needs the editor).

## In-engine test checklist (L_Lane)
1. Open the project: no load errors / red Blueprints for BP_HVPlayer, BP_NPC*, BP_Bhai, BP_Shopkeeper. Open `BP_Bhai` / `BP_Shopkeeper`: Components panel shows `DialogueComponent` and `MarkerPoint` (no `DialogueComponent1`).
2. Full Phase 1: talk to Bhai → shop → choice → fight → surrender → ₹2000 → Gupta walks home → back to Bhai → pistol.
3. Interact prompt "Baat karo" appears for Bhai/Gupta only when allowed; it disappears during Gupta's fight and during any dialogue; after he paid, Gupta says his idle line.
4. Gupta: attacks after refusing, surrenders at ~30%, takes no more damage. HUD enemy bar shows **"Gupta"** (and "Bhai" if you hit him).
5. Player death (dev menu → Mission "Fail" is not death; use the dev menu damage/kill or let Gupta kill you): ragdoll + fail screen; Restart works.
6. No friendly fire: player and Bhai (both Gang) can't hurt each other; two same-team test NPCs can't either.
7. Mission marker follows Bhai, then Gupta, then Bhai.
8. Dev menu **AI** tab (counts, throttle/shadows, spawn +1/+5, weapon pose, wander) and **Mission** tab (steps, events, surrender, pistol, fail) work.
9. Spawned `BP_NPC`: shirt tint, weapon pose and throttling unchanged; they can now be punched.
10. Player shirt (F5 / SHIRT button) still changes colour, also after toggling ALS debug colours.
11. Optional phone check: 30 fps unchanged with the AI-tab NPC stress test.

## Follow-ups (not done)
- NPC death behaviour (montage + ragdoll) in M5; `AHVCop` / `AHVAlly` remain Blueprint children of `BP_NPC` set by data.
- Suggest commit (once git exists): `Refactor: AHVCharacterBase + UHVDialogueComponent`.
