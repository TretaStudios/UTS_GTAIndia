# M3b — Own camera + gun-held stance + montage-driven gun

> **Status 2026-11-26: built.** The user's answers replaced §2.2 "always aim stance" with **pure GTA V**:
> - not aiming: centred camera + free running
> - AIM: over the shoulder + facing the camera
> - hip fire: faces the shot for 1 s
> - the dot is shown only while aiming
>
> Final decisions and the test checklist: `Handover.md`. §4 below is the original question list (all answered).

Builds on `Plan.md` + `Handover.md` (M3 gun core **already built clean, not play-tested**). The task text said "no code written": wrong, the core exists (`HVWeaponBase/Pickup/GunData`, inventory, HUD, touch buttons, `DA_Weapon_Pistol`, `BP_Weapon_Pistol`). This doc is the **delta**.

## 1. What I found (verified in source / editor, 2026-11-26)

### 1.1 ALS camera today
- `BP_HVPlayerController` has `PlayerCameraManagerClass = ALS_PlayerCameraManager` (stored value, read via Python). `AALSPlayerController::OnPossess → SetupCamera()` casts to `AALSPlayerCameraManager` and calls `OnPossess(Char)`; the cast is **guarded** (`ALSPlayerController.cpp:115-123`), so a plain `APlayerCameraManager` is safe.
- `AALSPlayerCameraManager::UpdateViewTargetInternal` runs only for `AALSBaseCharacter` targets, builds the view from the **CameraBehavior AnimBP curves** (`CameraOffset_*`, `PivotLagSpeed_*`, `RotationLagSpeed`, `Weight_FirstPerson`), `GetCameraParameters` (`ThirdPersonFOV`, `FirstPersonFOV`, `bRightShoulder`), `GetThirdPersonPivotTarget` (mid of `Head`/`root`) and a sphere trace from socket `TP_CameraTrace_R/L` on `ECC_Camera`.
- **The ALS character AnimBP does NOT read camera data** (no "Camera" reference in `ALSCharacterAnimInstance.cpp`). Camera state flows **character → CameraBehavior AnimBP** (`CameraBehavior->MovementState/Gait/Stance/RotationMode/bRightShoulder/ViewMode`), every write is `if (CameraBehavior)`-guarded (`ALSBaseCharacter.cpp:626-877`). Null behaviour = no crash.
- Aiming rotation comes from the **control rotation** (`AimingRotation`, `ALSBaseCharacter.cpp:955-967`), not from the camera, so a SpringArm camera that follows control rotation gives the same aim.
- Look input path: touch `LookArea` → `HVTouchControlsWidget.cpp:270` → `Character->CameraRightAction/CameraUpAction` → `AddControllerYaw/PitchInput(LookLeftRightRate/LookUpDownRate × v)` (`ALSBaseCharacter.cpp:1230-1237`). **Independent of the camera manager**; both are `BlueprintNativeEvent`, so we can override `_Implementation` to scale sensitivity per camera profile.
- Defaults on `BP_HVPlayer`: `ThirdPersonFOV 90`, `LookRate 1.25`, `ViewMode ThirdPerson`, `DesiredRotationMode LookingDirection`, `bRightShoulder true`.
- Controller/BP inputs from ALS's own IMC may still trigger **camera tap = shoulder swap, camera hold = view-mode (first person)**. First person needs the ALS camera, so it must be locked out (override `ViewModeAction` / `SetViewMode(ThirdPerson)`; verify exact names in Stage 2).
- ALS debug component (camera debug view) is **off** on the player; its manager uses are null-guarded.
- NPCs: never possessed by a player controller, so no camera. Nothing to do.

### 1.2 ALS held object (what must be disabled)
- `AALSCharacter` ctor creates `HeldObjectRoot + SkeletalMesh + StaticMesh` components. `OnOverlayStateChanged`, `BeginPlay`, `RagdollEnd` and the mantle component all call the BP event `UpdateHeldObject()`; `Tick` calls `UpdateHeldObjectAnimations()` (Bow only).
- In `BP_HVPlayer` the function graph `OnUpdateHeldObject` is a Switch on overlay → `AttachToHand(M9 …)` for **both** pistol states with `Left Hand=false`, `Offset 0` (bone `VB RHS_ik_hand_gun`, `ALSCharacter.cpp:56-61`). That bone is where the ALS pistol grip is authored, so **our weapon should attach there with zero offset first** (`hand_r` would need hand-tuned offsets).
- Plan: **BlueprintTools edit** of `OnUpdateHeldObject` (and `OnUpdateHeldObjectAnimations`) in `BP_HVPlayer`: every switch output → `ClearHeldObject`, so no mesh is ever set (covers BeginPlay, ragdoll, mantle). C++ side: no ALS source change. **NPCs (`BP_NPC*`) are left alone** until M5 (their "weapon pose" test visuals use the ALS held M9).

### 1.3 Assets (read-only listing)
| Asset | Findings |
|---|---|
| `Mesh/Gun/Pistol/M9` | SkeletalMesh, skeleton = **ALS `M9_Skeleton`** (plugin content), 1 material, only socket **`ADS`**, **no muzzle socket**. Barrel points along +Y (bounds Y −4.4…19.7). |
| `Mesh/Gun/Rifle/SK_AR4_X` | SkeletalMesh, skeleton from **`Content/Marketplace/Guns/FPS_Weapon_Bundle`** (licence unchecked, rule 12), 2 materials, socket **`Muzzle`**. |
| `Mesh/Gun/Mag/*` | `Pistol_Mag` static mesh + materials `Mag`, `Mag_Low`, `Ammo`. |
| `Montage/Player/Pistol/Pistol_Fire_Montage` | 1.13 s, slots **Head, Spine, Arm L, Arm R**, one `PlayMontageNotify` (renamed by you later to `Fire`). |
| `…/Pistol/Pistol_Equip_Montage` | 1.10 s, same 4 slots, **no notifies yet**. |
| `…/Pistol/Reload_Pistol_Montage` | 1.67 s, same 4 slots, **no notifies yet**. |
| `…/Rifle/Rifle_Fire2_Montage` | 0.27 s, slot **DefaultSlot** (full body), no notifies. |
| `…/Rifle/Rifle_Fire3_Montage` | 1.13 s, 4 layered slots, no notifies. |
| **Missing** | no pistol **unequip** montage, no rifle **reload / equip / unequip** montage. |
| `Armed/Punch/AM_Attack_01-04` | DefaultSlot; melee (already used). |
All montages: skeleton = `ALS_Mannequin_Skeleton`. Layered slots (Head/Spine/Arm L/Arm R) exist in `ABP_HVPlayer` (Plan §3.2); `DefaultSlot` exists too. **I touch none of these assets**; notifies are yours to add.

## 2. Design

### 2.1 Camera (SpringArm + Camera on `AHVPlayerCharacter`)
- `USpringArmComponent CameraArm` (attached to the capsule, `bUsePawnControlRotation`, probe channel `ECC_Camera`, probe size tunable) + `UCameraComponent FollowCamera`. DefaultSubobjects, so `BP_HVPlayer` shows them.
- **`UHVCameraProfileSet` (data asset, `Content/Main/Data/Camera/DA_CameraProfiles`)** with `FHVCameraProfile {ArmLength, SocketOffset, PivotOffsetZ, FOV, bLag, LagSpeed, ProbeSize, LookSensitivityScale, BlendInTime}` for: `Default`, `Armed` (gun in hand, not zoomed), `Aim` (zoom), `Crouch Z offset` (added), optional `Sprint`, `Death`.
- **Per-gun override** in `UHVGunDataAsset`: `bOverrideArmedCamera` + `ArmedCamera`, `bOverrideAimCamera` + `AimCamera` (so the rifle can zoom more than the pistol).
- **`UHVCameraRigComponent`** (on the player, ticks only while a blend is running): picks the target profile from state (default → armed → aim, + crouch), interpolates the arm/offset/FOV with the profile's blend time (smoothstep). Shoulder side = sign of `SocketOffset.Y`; **swap** blends the Y offset. API: `SetShoulderRight(bool)`, `SwapShoulder()`, `RefreshProfile()`.
- **Remove the ALS camera:** `BP_HVPlayerController.PlayerCameraManagerClass` → plain `APlayerCameraManager` (BlueprintTools script; also set in `AHVPlayerController` ctor). `ViewPitchMin/Max` set in the controller (tunable, default −70/+70). View-mode (first person) and ALS camera tap/hold actions are neutralised.
- **Aim point:** `GetAimView` already uses `GetPlayerViewPoint`, so it follows the new camera automatically. Dot stays at **screen centre** unless you want an offset (Q9).
- **Camera shake / recoil:** existing `FireCameraShake` + `RecoilPitch/Yaw` work with a plain manager (`ClientStartCameraShake`); per-gun tunables already in the data asset; I add `FireShakeScale` per profile only if you ask.

### 2.2 Gun-held stance (aim by default, two hands)
- Verified names: `EALSOverlayState::PistolTwoHanded` (`ALSCharacterEnumLibrary.h:74`), `SetDesiredRotationMode`, `SetRotationMode(EALSRotationMode::Aiming)`.
- On equip a gun: `Overlay = Data->OverlayState` (`DA_Weapon_Pistol` → `PistolTwoHanded`), `SetDesiredRotationMode(Aiming)` + `SetRotationMode(Aiming)`, camera → `Armed`. On unequip: back to `LookingDirection`, camera → `Default`.
- **Aim button now = zoom (ADS):** new `bAimHeld` on the player; `AHVPlayerCharacter::IsAiming()` returns `bAimHeld` (hip 4° vs aim 0.8° spread, `Aim` camera profile). Because `DesiredRotationMode` stays `Aiming`, ALS's own `AimAction` release won't fall back to LookingDirection. Touch AIM button and the controller route to `SetAimHeld` instead of `AimAction`.
- **Big consequence (ALS rule):** `CanSprint()` returns **false in Aiming mode** and the gait is capped at Running (`ALSBaseCharacter.cpp:565`, `:1136-1142`). So armed = **no sprint** unless I add "sprint input temporarily switches to LookingDirection (gun stays up), back on release". Recommended (Q4).

### 2.3 Weapon attach (replaces ALS held object)
- `AHVWeaponBase` actor attached by `UHVInventoryComponent::ApplyEquipped` (already) to `Data->AttachSocket` + `AttachOffset`. Default changes `hand_r` → **`VB RHS_ik_hand_gun`** (ALS grip bone, zero offset), editable per gun.
- Attach timing: **`EquipAttachNotify`** in the equip montage (spawn hidden/in holster until then). Unequip: **`UnequipDetachNotify`** → destroy (or move to a holster socket if you want it visible, Q7). Fallback timers if no notify.
- Muzzle: M9 has no socket → new data asset field `MuzzleLocalOffset` (fallback when the socket is missing; I compute it from bounds, no asset edit). Rifle uses its own `Muzzle` socket (set `MuzzleSocket=Muzzle`).

### 2.4 Montage + notify flow (data-asset driven, names are FNames)
`UHVGunDataAsset` gains: `FireMontage`, `UnequipMontage` (Reload/Equip exist), `FireNotifyName="Fire"`, `ReloadRefillNotifyName`, `EquipAttachNotifyName`, `UnequipDetachNotifyName`, `MontagePlayRate` per montage, `bScaleFireMontageToInterval`, `NotifyFallbackWarn`.
- Mechanism: bind `UAnimInstance::OnPlayMontageNotifyBegin` (+ `OnMontageBlendingOut/Ended`) on the owner's mesh; match by `NotifyName`. This is the **"Play Montage Notify"** notify type (the one already in `Pistol_Fire_Montage`) with *Notify Name* = the name; a plain named notify also works for Fire if you prefer (I'll bind both paths).
- **Fire:** trigger → play fire montage → shot happens on the `Fire` notify (rate still limited by `FireInterval`); montage restarts each shot (blend-out 0.05). **No montage or no notify within `FireNotifyTimeout` → shot fires immediately + one log warning.**
- **Reload:** start → reload montage; ammo moves on `ReloadRefill`; no notify → at `ReloadTime`. Cancelled by weapon switch/death.
- **Equip / Unequip:** attach/detach on the notify; fire blocked until equip montage end (`EquipLockTime` tunable).
- Slots: pistol montages are on the layered slots, so they play over locomotion (works while moving). `Rifle_Fire2` on `DefaultSlot` would be full-body: avoid for moving fire.

### 2.5 Files (Stage 2)
New: `Player/HVCameraProfile.h` (struct + `UHVCameraProfileSet`), `Player/HVCameraRigComponent.{h,cpp}`, `Combat/HVWeaponMontageDriver` (or inside `HVWeaponBase`) for notify binding.
Edit: `HVPlayerCharacter.*` (arm/camera/rig, `bAimHeld`, stance on equip, sensitivity override, view-mode lock), `HVPlayerController.*` (camera manager class, pitch limits, aim/shoulder inputs), `HVTouchControlsWidget.*` (AIM → `SetAimHeld`, optional SHOULDER button), `HVGunData.h`, `HVWeaponBase.*`, `HVInventoryComponent.cpp`, `HVHUDWidget.*` (dot visible while armed – already), `HVPlayerDevMenu.cpp` (Camera tab: live profile edit, shoulder, active profile).
Scripts: `setup_camera_assets.py` (DA_CameraProfiles, controller camera manager class, player BP `OnUpdateHeldObject` rewrite via BlueprintTools), update `setup_gun_assets.py` (montages, notify names, `PistolTwoHanded`, attach bone, mesh `M9`).
Handover: `Docs/Weapons/Handover.md` rewritten with checklist.

## 3. Risks
1. **No sprint while armed** (ALS rule) → Q4 workaround.
2. **Camera feel lost vs ALS:** ALS has per-gait/stance lag and pivot curves, collision from the head socket. Our arm is on the capsule; crouch/sprint/ragdoll need profile offsets; first pass will not match, expect a tuning round on device.
3. **Camera collision/trace:** arm probes `ECC_Camera`; blockout/props must not block it needlessly (check the merged lane mesh collision).
4. **Ragdoll (player death):** ALS moves the capsule with the ragdoll; the arm follows; add a `Death` profile (longer arm) or the camera clips.
5. **Mantle:** kept; capsule moves in a timeline, arm lag may overshoot; test the JUMP button at a ledge.
6. **ALS view-mode / camera tap-hold inputs** could re-enable first person or call `CameraBehavior`; must be locked out.
7. **`BP_HVPlayerController` / `BP_HVPlayer` edits** needed (camera manager class, held-object graph): both are your Blueprints, so I only edit by script with a backup snapshot.
8. **Notify dependence:** until you add notifies everything falls back to timers (warnings in log). The fire montage is 1.13 s vs 0.25 s interval: the `Fire` notify must be placed early (<0.1 s) or the shot lags the click.
9. **Equip montage 1.1 s** delays first shot; wheel switching feels slower (tunable lock).
10. **Hip-fire rotation:** now always Aiming, so the body always faces the camera; ALS limits turning in place to ±100°, expect turn-in-place anims.
11. **Mobile cost:** SpringArm trace + camera blend only on the player, no per-frame NPC cost. Montage notifies are cheap. `Rifle` skeleton comes from `Marketplace/Guns/FPS_Weapon_Bundle` (licence not checked yet).
12. NPC visuals keep ALS held M9 until M5 (not part of this task).

## 4. Questions (defaults in **bold**; reply "defaults" to accept all)
1. **Camera values.** Proposed, per profile (arm / socket offset / FOV): Default 280 / (0,55,0) / 90 · Armed 220 / (0,65,10) / 85 · Aim zoom 140 / (0,70,15) / 65 · crouch −35 Z · lag 12 · blend 0.2 s in, 0.25 s out. **OK, we tune in the Dev menu?**
2. **Shoulder:** **right default + SWAP button (touch + key `Z`), blends 0.2 s**, or fixed right?
3. **Aim button with a gun:** **stance is always aiming, Aim = zoom (ADS) + tighter spread + slower look (×0.6)**, or no zoom at all?
4. **Sprint while armed:** **sprint input temporarily lowers to LookingDirection (gun stays held), back on release**, or no sprint when armed (pure ALS)?
5. **Pistol/Rifle in M3:** **pistol only (rifle data + BP stub, no reload/equip montages exist yet)**, or full rifle now (needs reload/equip montages + burst)?
6. **Attach bone:** **`VB RHS_ik_hand_gun` (ALS grip, offset 0)** or `hand_r` + hand-tuned offset?
7. **Unequip:** **gun destroyed on the unequip notify (no holster)** or shown on a holster socket (which)? There is no unequip montage yet: **reuse reversed Equip, or you add one?**
8. **Notify names you will add** (I bind these FNames, all tunable): **`Fire` (fire montage) · `ReloadRefill` (reload) · `EquipAttach` (equip) · `UnequipDetach` (unequip)**. Same style as the existing `PlayMontageNotify`, OK?
9. **Dot / crosshair offset:** **dot at exact screen centre, shots converge on it**, or shifted toward the shoulder?
10. **Muzzle:** M9 has no muzzle socket: **I use a `MuzzleLocalOffset` in the data asset (no asset edit)**, or you add a `Muzzle` socket on a copy?
11. **Old §9 items still open:** `HVBullet` trace channel (**only if the playtest shows shots passing through NPCs**), FX/SFX packs (**none until you say**; pistol FX stay empty BP events).
12. **Fire montage rate:** **restart each shot, notify-driven, scale to `FireInterval` off**, or scale the 1.13 s montage to the fire interval?
13. **Edits to your Blueprints** (`BP_HVPlayerController` camera manager class, `BP_HVPlayer` `OnUpdateHeldObject` graph) by script with a backup: **OK?**
