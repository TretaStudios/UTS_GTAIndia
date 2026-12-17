# Player Character
_GTAIndia designer guide · classes, components, input, camera, tuning_

## Overview
The player is built on the **ALS** (Advanced Locomotion System) plugin. C++ handles all mechanics; designers tune through data assets and BP defaults.

```flow
AALSCharacter (plugin) -> AHVCharacterBase -> AHVPlayerCharacter -> BP_HVPlayer -> BP_HVPlayer_Child
| BP_HVPlayer_Child is the pawn the game spawns: hidden ALS mesh drives a retargeted SK_Hero body
```
Path: `Content/Main/Blueprint/Character/Player/`. Controller: `Blueprint/Data/PlayerController/BP_HVPlayerController`.

## Components
| Component | Job | Data asset |
|---|---|---|
| Health | HP, regen, death | – |
| Combat | Melee combo | DA_Melee_Player |
| HitReact | Flinch / stagger | – |
| Interaction | Finds talkable things (200 cm) | – |
| Inventory | Weapons + ammo | DA_Weapons |
| PlayerCover | Take cover | DA_CoverTuning |
| AimAssist | Snap / friction / magnet | C++ defaults |
| Finisher | Takedown moves | DA_Finishers |
| CameraRig + SpringArm | Camera profiles | DA_CameraProfiles |
| Headgear / FaceCover | Appearance on head bone | – |
| Haptics (on controller) | Rumble | DA_Haptics |

## Input
```flow
IMC_Default (ALS, prio 1) -> IMC_HV (prio 2) -> Code contexts (prio 3+) -> Touch widget
| Higher priority wins on the same key
```
| Layer | Actions | Where to edit |
|---|---|---|
| IMC_Default | Move, look, jump, sprint, aim, stance | ALS plugin asset |
| IMC_HV | Interact, Punch, Weapon wheel, Cycle shirt/headgear, Face cover | `Blueprint/Data/Input/IMC/IMC_HV` |
| Code | Reload (R), Fire mode (B), Shoulder (Z), Finisher (F/V), Close wheel (Esc) | C++ only |
| Touch | All buttons by name in `WBP_HVTouchControls` | Widget |

### Add an input action
1. Create an `IA_` asset and map a key in `IMC_HV`.
2. C++: add a `UInputAction*` on the controller and bind it (after `Super::SetupInputComponent`).
3. Assign the asset in `BP_HVPlayerController`.
4. Touch: add a Button with the right name in the widget.

## Camera
Profiles live in `Blueprint/Data/DataAssets/Camera/DA_CameraProfiles`.

| Profile | Arm length | FOV | Notes |
|---|---|---|---|
| Default | 300 | 90 | Blend 0.25 s |
| Aim | 120 | 70 | Look x0.6, blend 0.2 s |
| Death | 450 | – | Blend 0.8 s |

Each profile: ArmLength, SocketOffset (Y = shoulder), TargetOffset, FOV, Lag, ProbeSize, LookSensitivityScale, BlendTime. A gun can override Aim (`bOverrideAimCamera` in its gun DA). Set-level: PitchMin/Max -70/60, ShoulderSwapTime 0.2.

> TIP: Tune live in dev menu → Camera tab, then copy numbers into the DA. Live edits are not saved.

## Key tunables
| Area | Setting | Default | Where |
|---|---|---|---|
| Movement | Walk/Run/Sprint speeds | ALS values | ALS `MovementModelTable` row (shared with NPCs!) |
| Look | LookUpDown / LeftRight rate | 1.25 | BP_HVPlayer |
| Touch | LookSensitivity / joystick DeadZone | 0.15 / 0.12 | Touch widget |
| Touch | Sprint is toggle | true | Touch widget |
| Health | MaxHealth / regen delay / regen rate | 100 / 4 s / 25 HP/s | Health component |
| Aim assist | SnapCone / FrictionCone / MagnetCone / MaxRange | 15 / 3 / 6 / 3000 | `HVAimAssistTuning.h` |
| Aim | Aim mode | Toggle | Player settings (saved per user) |
| Guns | Damage / hip spread / aim spread | 25 / 4° / 0.8° | Gun data assets |
| Haptics | Fire, hit, death strength + time | see DA | DA_Haptics |

## How to
### Change run speed
Duplicate the ALS MovementModel row, edit RunSpeed, point `BP_HVPlayer.MovementModel` at the copy. Don't edit the shared row — NPCs use it too.

### Swap the character mesh
Set the Body mesh on `BP_HVPlayer_Child` and point the retargeter at it. Follow `Docs/Characters/Handover_MixamoHandIK.md`. Bone scale must be 1. Guns stay on the hidden ALS mesh.

### New camera state
Needs C++: add a profile to the set and a branch in `GetTargetProfile`.

## Dev menu
Home key or DEV button. Tabs: Player, Combat, Weapons, Camera, System.

## Watch out
> WARN: Cover has no keyboard/gamepad key — touch only.

> WARN: ALS blocks sprint while aiming. Legacy mappings in DefaultInput.ini do nothing.

> NOTE: There is no DA_AimAssist asset; C++ defaults are live. `CharacterHierarchy.md` misses newer components.
