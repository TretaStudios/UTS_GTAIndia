# Mission — classes + assets

All code in `Source/GTAIndia/Main/`. Every tunable = `UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hafta|<System>")`. Teaching comments with BP equivalents (rule 9). Verify ALS names in source (rule 11). Ponytail skill for coding if installed.

## Core
- **`Core/HVMissionTypes.h`**
  - `FHVMissionStep` { `FName StepId`; `FText ObjectiveText`; `FName CompleteOnEvent`; `FName NextStepId` }.
  - `UHVMissionDataAsset : UPrimaryDataAsset` { `TArray<FHVMissionStep> Steps`; `FName FirstStepId`; `int32 StartMoney=300`; `int32 HaftaAmount=2000`; `float SurrenderHealthFraction=0.3`; `UDataTable* DialogueTable` }.
- **`Core/HVMissionSubsystem`** (UWorldSubsystem). BP equivalent: a manager actor with Event Dispatchers.
  - Loads the data asset from `AHVGameMode::MissionData`.
  - `PostEvent(FName)` → if it matches the current step's `CompleteOnEvent`, advance. `OnStepChanged`, `OnEventPosted`.
  - Money: `GetMoney`, `AddMoney`, `TrySpend`, `OnMoneyChanged`.
  - `FailMission()` → step `Failed`; `RestartLevel()`.
- **`AHVGameMode`**: add `TObjectPtr<UHVMissionDataAsset> MissionData`.

## Interaction (`Phase1/`, `Player/`)
- **`IHVInteractable`** (UInterface, BlueprintNativeEvent): `CanInteract(Pawn)`, `Interact(Pawn)`, `GetPromptText()`.
- **`UHVInteractionComponent`** on the player: sphere overlap every 0.1 s (timer), radius 200 cm, picks the nearest valid target in front. `OnFocusChanged` drives the HUD prompt + touch Interact button. `TryInteract()` bound to `IA_Interact` (E / gamepad bottom face / touch).

## Dialogue (`Phase1/`)
- **`HVDialogueTypes.h`**: `FHVDialogueChoice` { `FText Text`; `FName NextRow` }; `FHVDialogueLine : FTableRowBase` { `FText Speaker`; `FText Line`; `float Duration`(0 = tap only); `FName NextRow`; `TArray<FHVDialogueChoice> Choices`; `FName EventTag`; `TSoftObjectPtr<USoundBase> Voice` }.
- **`UHVDialogueSubsystem`** (UWorldSubsystem): `StartDialogue(Table, RowName)`, `Advance()`, `Choose(int)`, `OnLineShown`, `OnDialogueEnded`. Posts `EventTag` to the mission subsystem. Locks player move/look input while active.
- Data: `Content/Main/Data/Dialogue_Phase1.json` → `DT_Dialogue_Phase1` (lines from `Dialogue_Draft.md`, UTF-8).

## NPCs (`Phase1/`)
- **`AHVMissionNPC : AHVNPCCharacter`, implements `IHVInteractable`**. Per-step dialogue map: `TMap<FName StepId, FName StartRow>` + `IdleRow`. Designer-editable.
- **`AHVShopkeeper : AHVMissionNPC`**: states Idle → Refused → Fighting → Surrendered → Paid.
  - On `Shop_Refused` → Fighting: faces the player, walks up (simple MoveTo / AddMovementInput), stub punch every `AttackInterval` 1.5 s within 150 cm for `Damage` 5.
  - At health ≤ `SurrenderHealthFraction` → Surrendered: stops, plays the surrender line, posts `Hafta_Collected`, mission adds ₹2000.
- **BPs** (via `Content/Main/Python/setup_mission_assets.py`, BlueprintTools): `BP_Bhai`, `BP_Shopkeeper` from BP_NPC setup, under `Content/Main/Blueprint/Character/NPC/`. Use existing mannequin + team tint (no new art).

## Combat stub (`Combat/`)
- **`UHVHealthComponent`** — real §6.2: MaxHealth, Health, Team, bIsDead, regen (delay 4 s, 25/s for player), no friendly fire, `OnHealthChanged`, `OnDied`, headshot bone check stubbed. Added to player + NPCs.
- **Player stub punch** (`AHVPlayerCharacter::StubPunch`, clearly marked `// STUB — replaced by UHVCombatComponent in M2`): `IA_Punch` (LMB / touch Punch), 0.4 s cooldown, sphere overlap 120 cm in front, 15 damage via `ApplyDamage`, small camera shake optional. No anims.
- Player death → `UHVMissionSubsystem::FailMission()`.

## Pistol flag
- `AHVPlayerCharacter::bHasPistol` + `GivePistol()` → `SetOverlayState(EALSOverlayState::PistolOneHanded)` (verify enum name) + HUD toast. Triggered by `Mission_HaftaComplete`.

## UI (C++ first, converted to WBP after approval)
- **`UI/HVHUDWidget`** (built in C++ WidgetTree, like the dev menu): objective line (top-left), money `₹ 300` (top-right), health bar, interact prompt, toast line.
- **`UI/HVSubtitleWidget`**: speaker + line box (bottom), choice row (2 buttons), tap anywhere to advance.
- **`UI/HVEndScreenWidget`**: "Mission Failed" + Restart button.
- Touch: add **Interact** (contextual) + **Punch** buttons to `WBP_HVTouchControls` via a new add-only script `add_mission_touch_buttons.py` (does NOT regenerate the WBP). Bind by name in `HVTouchControlsWidget`.
- Input: `IA_Interact`, `IA_Punch` in `Content/Main/Blueprint/Data/`, added to `IMC_HV`.

## Dev menu — new **Mission** tab
Current step (info), jump to step (cycle), post event (buttons for each tag), +₹500, force Gupta surrender, give pistol, fail mission.

## Level placement
`Content/Main/Python/setup_mission_lane.py`: in L_Lane, spawns BP_Bhai near PlayerStart (X 0–5) and BP_Shopkeeper at the kirana (X≈45, left side), tagged `HVMission`; re-runnable (deletes only that tag). Sets `MissionData` on the GameMode BP. Does not touch PlayArea.

## Done =
Compiles clean (no new warnings) · assets created · L_Lane set up · `Docs/Mission/Handover.md` written with files, editor steps, in-engine checklist · plan v4 §0/§8 note that M7-core ran before M2.
