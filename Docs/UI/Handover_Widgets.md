# Handover — Game widgets as Widget Blueprints (2026-11-30)

**Status:**
- Built: `setup_game_widgets.py` ran, all 5 Widget Blueprints compile OK, and they're assigned on `BP_HVPlayerController`.
- **No C++ changed** (the C++ was already Blueprint-ready).
- **Not play-tested yet.** Use the checklist below.

## What you have now
Every in-game widget is a normal Widget Blueprint in `Content/Main/Blueprint/UI/`, like `WBP_HVTouchControls`.
- **Edit the layout:** open the Widget Blueprint → Designer → move, resize, restyle, add art.
- **Change behaviour:** Graph → override an `On…` event. Call **Parent** to keep the default behaviour.
- **Tuning:** Class Defaults (Details) → `Hafta|…` categories.

| Widget Blueprint | Parent (C++) | Controller slot |
|---|---|---|
| `WBP_HVHUD` | `HVHUDWidget` | `HUDClass` |
| `WBP_HVWanted` (inside the HUD as `Wanted`) | `HVWantedWidget` | `WantedWidgetClass` |
| `WBP_HVSubtitle` | `HVSubtitleWidget` | `SubtitleClass` |
| `WBP_HVEndScreen` | `HVEndScreenWidget` | `EndScreenClass` |
| `WBP_HVWeaponWheel` | `HVWeaponWheelWidget` | `WeaponWheelClass` |
| `WBP_HVTouchControls` (unchanged) | `HVTouchControlsWidget` | `TouchControlsClass` |

`HVDevMenuWidget` stays C++. It's a debug tool and its rows are created at runtime.

## The rules that keep it from breaking
1. **Names matter.** The C++ finds parts by **exact name and type** (table below).
   - Rename one → that feature silently stops (e.g. the money no longer updates). Nothing crashes.
   - Delete one → that feature is gone. Nothing crashes.
   - Wrap a part in a box, border or overlay freely. Only its name and type matter.
2. **Type matters.** The Widget Blueprint won't compile if a named part has the wrong type (e.g. `HealthBar` must be a Progress Bar). It shows a clear error.
3. **`CallBar` stays a direct child of a Canvas Panel.** The HUD moves it over the witness's head.
4. **Code-made parts:**
   - Weapon wheel slot boxes are created inside `SlotLayer` (a Canvas Panel) each time the wheel opens.
   - Dialogue choice buttons are created inside `ChoiceRow` (any Horizontal or Vertical Box).
   - Style those parts with the class defaults (`SlotColor`, `SlotSize`, `FontSize`…), not the Designer.
5. **Designer wins for looks.** With a Designer layout, the C++ layout values (`HealthBarColor`, `HealthBarSize`, `WantedOffset`, HUD `FontSize`…) are no longer used. Change them in the Designer instead.
   - Values the code applies at runtime still count:
     - Wanted: `EyeBrush`, `EyeSize`, eye colours
     - Subtitle: `TapHintText`, choice `FontSize`
     - End screen: fail titles from the mission data
     - Weapon wheel: `HintText`
6. **Start hidden.** Parts that pop up (prompt, toast, enemy bar, ammo, aim dot, call bar) start **Collapsed**. The code shows them when needed, so keep them Collapsed in the Designer.
7. **Buttons:** `Catcher` (subtitle) and `RestartButton` have **Is Focusable off**, so WASD and gamepad keep working. Keep it off on any button you add.
8. **Revert:** clear a slot on `BP_HVPlayerController` and the built-in C++ layout comes back. To regenerate a Widget Blueprint, delete it and re-run the script.

## Named parts and events
| Widget | Named parts (type) | Events (override; call Parent) |
|---|---|---|
| HUD | HealthBar (ProgressBar), ObjectiveText, MoneyText, PromptText, ToastText, EnemyNameText, AmmoText, FireModeText (Text), EnemyBar, CallBar (ProgressBar), AimDot (Image), Wanted (WBP_HVWanted) | OnHealthChanged, OnObjectiveChanged, OnMoneyChanged, OnPromptChanged, OnToast, OnEnemyChanged, OnCallProgress |
| Wanted | EyeImage (Image), HeadingText, DescriptionText (Text) | OnWantedStateChanged, OnProfileChanged |
| Subtitle | Catcher (Button), Panel, BarkPanel (any widget), SpeakerText, LineText, HintText, BarkSpeakerText, BarkLineText (Text), ChoiceRow (Horizontal/Vertical Box) | OnLineShown, OnDialogueEnded, OnBarkShown, OnBarkEnded. Callable: AdvanceDialogue, PickChoice |
| End screen | TitleLabel, RestartLabel (Text), RestartButton (Button) | OnMissionFailed. Callable: Restart |
| Weapon wheel | SlotLayer (Canvas Panel), CenterName, CenterAmmo, Hint (Text), CloseButton (Button) | OnWheelOpened, OnWheelClosed, OnHighlightChanged (no Parent needed) |

## Files
- `Content/Main/Python/setup_game_widgets.py`
  - Never overwrites an existing Widget Blueprint.
  - Fills a controller slot only when it's empty.
  - Skips assigning any widget whose build reported an error.
  - Run it with the editor open (Remote Execution, see the file header) or headless.
- Assets: the five `WBP_HV*` above, and `BP_HVPlayerController` (5 class slots set).

## Test checklist (L_Lane / PlayArea, PIE)
- [ ] Output Log: no errors on Play. Everything looks like it did before (same positions and colours).
- [ ] HUD:
  - [ ] green health bar top-left drops when hit
  - [ ] objective top-centre
  - [ ] money top-right changes on hafta
  - [ ] TALK prompt appears near Bhai
- [ ] Fight: the enemy name and bar appear under the objective, then hide about 5 s after the last hit.
- [ ] Gun:
  - [ ] the ammo "12 / 60" and the mode show under the WEAPON button
  - [ ] the white dot shows only while AIM is held
  - [ ] "RELOADING" shows during a reload
- [ ] Pistol given → the "Pistol received" toast.
- [ ] Witness calls → the orange bar follows his head. Report → the wanted block appears top-right: eye, heading, "Police ko pata hai: …".
- [ ] Cop suspicious → the eye turns yellow. Chase → red. Searching → blinking red.
- [ ] Dialogue with Bhai:
  - [ ] the bottom box shows speaker and line
  - [ ] a tap anywhere advances
  - [ ] Gupta's choice buttons work
  - [ ] WASD still works after the dialogue
- [ ] Barks (witness or cop shout) appear in the small box above, with no input lock.
- [ ] Get arrested → "Mission Failed" (or the arrest title) and Restart reloads. Restart works with touch and the mouse.
- [ ] Weapon wheel (Tab / WEAPON button):
  - [ ] the ring shows
  - [ ] the centre name and ammo show
  - [ ] X closes it
  - [ ] tapping a slot equips it
- [ ] **Edit test:** in `WBP_HVHUD`, move `MoneyText` and change its colour, then Play: the money still updates at the new spot.
- [ ] **Revert test:** clear `HUDClass` on `BP_HVPlayerController`, then Play: the C++ HUD shows. Set it back.
