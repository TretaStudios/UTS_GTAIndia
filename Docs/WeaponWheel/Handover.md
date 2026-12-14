# Weapon Wheel — Handover

Status 2026-11-26: **compiles clean (UE 5.6 Development Editor); both scripts ran headless and were read back** (DA_Weapons has Fists + Pistol, BP_HVPlayer/BP_HVPlayerController assigned, IA_WeaponWheel in IMC_HV, WeaponButton in WBP_HVTouchControls). **Not play-tested** (no editor session): first PIE may need layout tweaks. Python note: ALS enum is `unreal.ALS_OverlayState`.
GTA IV style: hold **Tab** (gamepad **LB**, touch **WEAPON** button) -> ring of slots -> aim -> release equips. Fists always slot 1 and equipped by default; collected weapons appear in the ring.

## Files (`Source/GTAIndia/Main/`)
| File | What |
|---|---|
| `Combat/HVWeaponData.h/.cpp` | `UHVWeaponDataAsset` (`DA_Weapons`): rows `FHVWeaponEntry {Id, DisplayName, Icon (soft, optional), Kind Melee/Ranged, OverlayState, MeleeData, MagazineSize, StartReserveAmmo, bHideAmmo}`. Row order = wheel order. `HVWeaponIds::Fists()/Pistol()` |
| `Combat/HVInventoryComponent.h/.cpp` | Owned weapons + ammo + equipped id. `AddWeapon / RemoveWeapon / Equip / HasWeapon / PrimaryAction`. Delegates `OnWeaponAdded/Removed`, `OnEquippedChanged`, **`OnPrimaryAction`** (the M3 fire hook). Equip sets the ALS overlay and (melee) the combo data, and cancels the current attack |
| `UI/HVWeaponWheelWidget.h/.cpp` | C++-built wheel (z-order 15). Direction: mouse delta (virtual cursor), right stick, or finger (touch). Optional icon per slot, ammo under the name, centre text = highlighted weapon |
| `Core/HVPlayerController.*` | `WeaponWheelAction`, `OpenWeaponWheel / CloseWeaponWheel / ToggleWeaponWheelTouch`, slow motion + look freeze while open |
| `Player/HVPlayerCharacter.*` | new `InventoryComponent`; `GivePistol()` now = `AddWeapon(Pistol)` (appears in wheel + auto-equips); `Punch()` -> `InventoryComponent->PrimaryAction()` (melee = combo, ranged = `OnPrimaryAction`) |
| `Player/HVPlayerDevMenu.cpp` | Dev menu **Combat > Weapons**: Equipped, Equip cycle, Open wheel, `Own: <weapon>` toggles per DA_Weapons row |
| `UI/HVTouchControlsWidget.*` | `WeaponButton` + `PressWeaponWheel()` |

**Assets / scripts** (`Content/Main/Python/`): `setup_weapon_wheel_assets.py` (IA_WeaponWheel + IMC_HV mapping, `DA_Weapons` [Fists, Pistol], assigns BP_HVPlayer + BP_HVPlayerController, writes `Saved/WeaponWheelSetup.txt`), `add_weapon_wheel_touch_button.py` (add-only `WeaponButton` in `WBP_HVTouchControls`).
Untouched: HVShopkeeper, HVMissionSubsystem, HVMissionTypes (the mission still calls `GivePistol()`).

## Tuning (all editable)
- Controller (BP_HVPlayerController, `Hafta|WeaponWheel`): `WheelTimeDilation` (0.1; 1 = no slow-mo), `bFreezeLookInWheel`, `WeaponWheelClass` (Widget BP child later).
- Wheel widget: `RingRadius`, `SlotSize`, `DeadZone`, `MouseSensitivity`, colours, `FontSize`, `HintText`.
- Inventory (BP_HVPlayer): `WeaponData`, `DefaultWeaponId`, `bAutoEquipOnPickup` (true = a collected weapon is equipped at once).
- Adding a weapon later: add a row in `DA_Weapons` (Id, name, overlay, kind, ammo, optional Icon texture) + call `AddWeapon(Id)` from a pickup/reward. No code.

## Editor steps
1. Close the editor, build, run `setup_weapon_wheel_assets.py` and `add_weapon_wheel_touch_button.py` (headless commands are in each script header), or from the open editor's Python console (close `WBP_HVTouchControls` tab first for the second).
2. Open `DA_Weapons`: confirm rows Fists, Pistol. Optionally drop textures into `Icon`.
3. `IMC_HV`: `IA_WeaponWheel` = Tab / Gamepad Left Shoulder (already mapped by the script).
4. `WBP_HVTouchControls`: move `WeaponButton` (top-right under the money text).
5. If `BP_HVPlayer` shows the pistol overlay at start or fists do nothing: check `InventoryComponent > WeaponData` = `DA_Weapons`.

## Controls
PC: hold **Tab**, move mouse toward a slot, release. Gamepad: hold **LB**, push right stick, release. Touch: tap **WEAPON**, drag/tap a slot and lift the finger on it; lift in the middle (or tap WEAPON again) cancels.
Attack: LMB / PUNCH. Fists = combo. Pistol equipped = does nothing yet (M3 binds `OnPrimaryAction`).

## In-engine test checklist (PIE in L_Lane)
1. Start: pistol not owned. Hold Tab: wheel shows one slot "Fists", camera frozen, world slow-mo; release: nothing breaks, look/time return to normal.
2. Fists equipped: LMB punches (combo as before).
3. Dev menu > Combat > Weapons > Own: Pistol = ON: wheel now has Fists (top) + Pistol with "12 / 60" under it; pistol auto-equips (ALS pistol pose).
4. Hold Tab, move mouse toward Fists, release: pose back to fists, punching works. Pick Pistol again: pistol pose; LMB does not punch.
5. Aim at a slot, then move back to the centre (dead zone): highlight stays; release equips the highlighted one. Cancel is by choosing the already-equipped slot.
6. Finish Phase 1 (or Mission tab > post `Mission_HaftaComplete`): pistol toast + pistol appears in the wheel (goes through the inventory).
7. Mid-punch open the wheel: attack is cancelled, no walking-lock stuck after closing.
8. Remove pistol via the toggle while it is equipped: falls back to fists with fists pose.
9. Open the wheel in dialogue / after Fail: it refuses.
10. Gamepad (if available): LB + right stick works.
11. Touch (PIE mouse-as-touch or phone): WEAPON opens; slots highlight under finger; lift on slot equips; lift in centre cancels; 30 fps with the wheel open.
12. Quit PIE with the wheel open: next PIE runs at normal speed.

## Update 2 (mobile + empty slots) - written, NOT yet compiled by me (user builds)
- Ring = one fixed slot per `DA_Weapons` row (empty "+" box until collected) padded to `MinSlots` (6). New props on the wheel widget: `MinSlots`, `EmptySlotColor`, `EmptySlotText`, `TouchScale` (1.3), `TapOutsideCloses` (1.8).
- Touch: WEAPON -> tap a slot = equip + close. Tap middle / far outside = close. Tap an empty slot = nothing.
- New `UHVInventoryComponent::GetAllWeaponIdsInWheelOrder()`.
- Extra checks: empty slots show "+" and don't equip; touch tap on Pistol slot equips in one tap; slots are bigger on touch; owned weapon keeps its slot position when another is added.

## Update 3 (2026-11-26): wheel stays open - no auto-close on release. Compiles clean.
**Behaviour now (touch, mouse and keyboard are the same):**
- Open: WEAPON button (touch) or **press Tab** (gamepad LB). It STAYS open after you lift the finger / release the key.
- Close: **X button top-left** (110 px, `CloseButtonSize`), **Esc** (gamepad B), press **Tab again**, or tap the middle / far outside the ring. Tapping/clicking an owned weapon slot equips it and closes. Empty slots do nothing.
- Mouse: real cursor shows, hover highlights a slot, left click selects. Gamepad: push right stick to aim, press LB again to equip.
- While open: look and move are ignored, a click can't punch, cursor shown, input mode Game-and-UI. On close everything is restored (look, move, cursor, input mode, time speed, Esc mapping).
- Removed: hold-to-open and the virtual mouse cursor (`MouseSensitivity`).

**Files:** `UI/HVWeaponWheelWidget.*` (close button, mouse/touch tap handling, `ConfirmPointer`), `Core/HVPlayerController.*` (toggle on Tab, `OnWheelClosePressed`, runtime Esc/B context, ignore move, `SetMissionUIMode`). No asset changes, no new scripts.

**Test checklist (keyboard)**
- [ ] Press Tab: wheel opens, mouse cursor visible. Release Tab: wheel stays open.
- [ ] WASD and mouse-look do nothing while open; LMB does not punch.
- [ ] Hover a slot: it highlights. Click Pistol (after Dev menu > Combat > Own: Pistol): equips + wheel closes, cursor gone, WASD/look work again.
- [ ] Open, press Tab again: closes, nothing changed. Open, click X: closes. Open, click an empty "+" slot: nothing, still open.
- [ ] Esc: closes in a packaged build (in PIE Esc stops the play session; use X or Tab).
- [ ] After closing, world speed is normal and nothing is stuck (walk, punch).

**Test checklist (touch / phone, or PIE mouse-as-touch)**
- [ ] Tap WEAPON: wheel opens and stays after you lift the finger.
- [ ] Top-left red X is easy to hit and closes it.
- [ ] Tap a weapon: equips and closes. Tap an empty slot: nothing. Tap the middle or far outside: closes.
- [ ] The joystick/look area don't react while the wheel is open; after closing they work (no stuck movement).
- [ ] Phone: 30 fps with the wheel open.

Note: if the left thumb is already holding the move joystick when the wheel opens, release it once after closing.

## Known notes
- The mouse virtual cursor reads raw mouse delta; if it does not move the highlight under Enhanced Input, tell me (fallback: bind IA_Look).
- Time dilation and the Dev menu "Game speed" both use global dilation: don't change speed while the wheel is open.
- Firing, reload, ammo consumption and aim assist are M3. `AmmoInMag/AmmoReserve` are only stored and shown for now.
- Weapon art: slots are plain text boxes until you supply icons.
