# Widget refactor — Blueprint-friendly C++ bases (part of Phase 1b)

Goal: every C++ widget can be replaced by a Widget Blueprint child **without code**, and still works with **no** WBP assigned.

## Pattern (same for every widget)
```
RebuildWidget():
   if the WBP Designer has a root widget  → use it; BindWidgetOptional members are filled by name
   else                                   → BuildDefaultLayout() (today's C++ layout), assigning the same members
NativeConstruct(): bind delegates; every update goes through one function that:
   1. updates the bound widget if present (C++ default behaviour)
   2. calls a BlueprintNativeEvent "On…" (BP can override; call Parent to keep the default)
```
This is exactly how `UHVTouchControlsWidget` already works, so `WBP_HVTouchControls` keeps working (its slot names/types are untouched).

- Members change from private `UPROPERTY(Transient)` to `UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional))` with the **same names** (`HealthBar`, `ObjectiveText`, `MoneyText`…).
- Style values: `EditAnywhere, BlueprintReadWrite, Category="Hafta|UI"` (fonts, colours, sizes, padding).
- Getters: `BlueprintPure` (e.g. `GetHealthFraction`, `GetMoney`, `GetObjective`, `GetWantedState`, `GetProfileText`).

## Per widget
| Widget | Named slots (BindWidgetOptional) | BP hooks (BlueprintNativeEvent) | Notes |
|---|---|---|---|
| `UHVHUDWidget` | HealthBar, ObjectiveText, MoneyText, PromptText, ToastText, EnemyNameText, EnemyBar, AmmoText, FireModeText, AimDot | OnHealthChanged(Fraction), OnObjectiveChanged(Text), OnMoneyChanged(Amount), OnPromptChanged(Text, bVisible), OnToast(Text), OnEnemyChanged(Name, Fraction, bVisible), OnWeaponUIChanged(...), OnAimDotVisible(bool) | Health bar top-left green (`HealthBarPadding`, `HealthBarSize`, `HealthBarColor`, `HealthBarBackColor`). Hosts a `WantedWidget` slot (named `Wanted`, class `WantedWidgetClass`). |
| `UHVWantedWidget` (new) | EyeImage, EyeText(optional), DescriptionText, CallBar | OnWantedStateChanged(State), OnProfileChanged(Text), OnCallProgress(Witness, Progress) | Eye colours, blink rate, icon brush tunable. |
| `UHVSubtitleWidget` | Panel, SpeakerText, LineText, HintText, ChoiceRow, Catcher | OnLineShown(Line, bIsBark), OnDialogueEnded, OnChoicesShown(Choices) | `ChoiceButtonClass` tunable; bark mode hides Catcher/Hint. |
| `UHVEndScreenWidget` | TitleText, RestartButton | OnMissionFailed(Reason) | `ArrestTitleText` vs `DeathTitleText` (see Q3). |
| `UHVWeaponWheelWidget` | SlotLayer, CenterName, CenterAmmo, Hint, CloseButton | OnWheelOpened, OnWheelClosed, OnHighlightChanged(WeaponId) | Slot visuals stay code-built (dynamic count); `SlotWidgetClass` optional later. Logic untouched. |
| `UHVTouchControlsWidget` | already done | add OnGunButtonsShown(bool), OnInteractShown(bool) | no renames. |
| `UHVDevMenuWidget` | — (rows are dynamic) | — | Style props only (font size, colours, panel width). Kept C++. |

## Assignable classes
`AHVPlayerController` already has `HUDClass`, `SubtitleClass`, `EndScreenClass`, `WeaponWheelClass`, `TouchControlsClass`, `DevMenuClass`. Add **`WantedWidgetClass`** (passed to the HUD, which creates it in its slot when the WBP has no `Wanted` child). All under `Category="Hafta|UI"` (old categories kept for the existing ones so saved values stay).
