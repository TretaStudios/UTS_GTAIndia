# M3 — Gun core + Pistol: plan (Stage 1, awaiting approval)

Reference study: `TigerhillStudy.md` (Tigerhill is Blueprint-only, nothing to port; only same-skeleton anims + Fab pistol assets are reusable).
Today: `UHVWeaponDataAsset` = wheel list (`FHVWeaponEntry`), `UHVInventoryComponent` owns `FHVOwnedWeapon{Id, AmmoInMag, AmmoReserve}`, ranged press only broadcasts `OnPrimaryAction`. Health component already works on `OnTakeAnyDamage`; `ApplyPointDamage` also fires that, so **no health change** except team check uses the causer (we pass the owner character as causer).

## 1. Classes (all `Source/GTAIndia/Main/Combat/` unless noted)
```
UHVGunDataAsset  (one per gun: DA_Weapon_Pistol)    stats, montages, sounds, classes
FHVWeaponState   {AmmoInMag, AmmoReserve, FireMode}  travels with the gun
AHVWeaponBase    (actor, Blueprint-subclassable)     the gun: mesh, muzzle, fire/reload logic, BP events
AHVWeaponPickup  (actor, IHVInteractable)            world gun: DataAsset + State
IHVAimProvider   (interface, owner implements)       player = camera centre, NPC = target + spread
UHVInventoryComponent (extend)                       spawns/destroys weapon actor, drop, state store
```
### 1.1 `UHVGunDataAsset` (new, `UPrimaryDataAsset`)
Base properties, all `Category="Hafta|Weapon"`: `Damage 25`, `HeadshotMultiplier 2`, `FireInterval 0.25`, `AllowedFireModes` (bitmask Single/Auto/Burst), `DefaultFireMode`, `BurstCount 3`, `BurstInterval`, `MagazineSize 12`, `MaxReserve 120`, `StartReserve 60`, `ReloadTime 1.5`, `Range 5000`, `HipSpreadDeg 4`, `AimSpreadDeg 0.8`, `RecoilPitch/Yaw` (+ random), `CameraShake` class, `FireMontage/ReloadMontage/EquipMontage` + `MontageSlotNote`, `FireSound/DryFireSound/ReloadSound` (soft), `OverlayState` (`PistolOneHanded`), `WeaponClass` (`TSubclassOf<AHVWeaponBase>` = BP_Weapon_Pistol), `PickupClass`, `HUDIcon`, `CrosshairType`, `MuzzleSocket` name, `AttachSocket` (`hand_r`), `AttachOffset`, `bAutoReload`, `AutoReloadDelay`.
**Wheel list is kept** (`UHVWeaponDataAsset` / `FHVWeaponEntry`): add one field `TObjectPtr<UHVGunDataAsset> GunData` to the entry. Id/Icon/Kind/Overlay stay for the wheel; ranged entries read mag/reserve/overlay from `GunData` when set. (This "extends" the existing asset without making one giant stat blob; existing `MagazineSize`/`StartReserveAmmo` stay as fallback so saved assets don't break.)

### 1.2 `FHVWeaponState` (USTRUCT, BlueprintType)
`AmmoInMag`, `AmmoReserve`, `FireMode` (`EHVFireMode {Single, Auto, Burst}`). `FHVOwnedWeapon` gains `FHVWeaponState State` (old `AmmoInMag/AmmoReserve` fields stay for asset safety, kept in sync / deprecated). The weapon actor **reads state on equip and writes it back on every ammo change / unequip / drop** — the actor itself is disposable, the state is the truth.

### 1.3 `AHVWeaponBase`
- Components: `USkeletalMeshComponent Mesh` (BP sets the mesh and **adds the muzzle socket**; fallback to `MuzzleSocket` name, else actor origin). No tick (`bCanEverTick=false`); fire loop via `FTimerHandle`.
- API (BlueprintCallable): `StartFire()`, `StopFire()`, `Reload()`, `CancelReload()`, `ToggleFireMode()`, `SetFireMode()`, `Initialize(Data, State, Owner)`, `GetState()`, `CanFire()`, `IsReloading()`, `GetAmmoInMag/Reserve`, `GetSpreadDeg()`.
- **Fire flow:** `StartFire` → if reloading ignore; empty → `OnDryFire` + auto-reload; Single: one shot per press (re-armed on `StopFire`); Auto: timer at `FireInterval` while held; Burst: N shots then lock until release. Each shot: ammo--, `ResolveAim()` → trace, apply damage, recoil, `OnFired`, ammo broadcast; mag becomes 0 → `AutoReload` (if reserve > 0) after `AutoReloadDelay`.
- **Hitscan (§6.3):** aim origin/dir from `IHVAimProvider::GetAimView()` → trace camera→far point (ignore owner + weapon) to get the aim point → apply spread cone → trace **muzzle → aim point** (`ECC_Visibility`, complex off, ignore owner/weapon/owner's attachments). Cover/props block because they are real geometry. Result `FHitResult` (bone name present when the skeletal mesh/physics asset blocks).
- **Damage:** `UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage * (Bone is head/neck_01 ? HeadshotMultiplier : 1), Dir, Hit, InstigatorController, Owner /*causer = character, so team/no-friendly-fire in UHVHealthComponent works*/, DamageType)`. Head bones are a data array (`HeadBones = head, neck_01`) in the data asset. Player shooting calls `AHVPlayerCharacter::FlagCrime()` (witnesses, M8).
- **Blueprint callbacks (BlueprintImplementableEvent + matching multicast delegate each):** `OnEquipped(Owner)`, `OnUnequipped`, `OnDropped`, `OnFireStarted`, `OnFired(Muzzle Transform, bAllowMuzzleFX)`, `OnHit(HitResult, bHeadshot)` (impact FX/decal/surface sound go here), `OnDryFire`, `OnReloadStart(Duration)`, `OnReloadEnd`, `OnAmmoChanged(Mag, Reserve)`, `OnFireModeChanged(Mode)`. **All muzzle flash / shell / impact particles are set in `BP_Weapon_Pistol` on the mesh**; C++ never loads FX.
- **FX budget (§5):** C++ passes `bAllowMuzzleFX` = (active flashes < `MaxActiveMuzzleFlashes` 3, static counter with a 0.08 s lifetime) and a distance-LOD flag; impact FX `bAllowImpactFX` capped similarly; decals handled in BP with a global cap of 20.
- **Aim-source independence:** the weapon only calls `IHVAimProvider` on its owner (BlueprintNativeEvent `GetAimView(OutOrigin, OutDir)`, `GetSpreadScale()`, `IsAiming()`). `AHVPlayerCharacter` implements it from the camera/`GetAimingRotation()`; M5 `AHVNPCCharacter` implements it from its target with distance spread + first-shot grace (no change to the weapon). Weapon falls back to owner's `GetBaseAimRotation()`.

### 1.4 `AHVWeaponPickup`
Actor: root sphere + `StaticMesh`/`SkeletalMesh` (set in `BP_Pickup_Pistol`), holds `UHVGunDataAsset* Data` + `FHVWeaponState State` (`bUseDataDefaultState` for level-placed ones). Implements `IHVInteractable` (prompt "Pistol uthao"), optional `bPickupOnOverlap`. On pick-up: `Inventory->AddWeaponWithState(Id, State)` (if already owned: just add reserve ammo, destroy pickup). Events `OnPickedUp`, `OnSpawnedAsDrop`. Drop (`Inventory->DropWeapon(Id)`): spawn a pickup 80 cm in front with the live state, impulse, **3 s pickup cooldown** so it doesn't re-grab; removes the gun, equips fists. A dropped gun's ammo survives pick-up (checklist item).

### 1.5 `UHVInventoryComponent` additions
`AddWeaponWithState`, `DropWeapon`, `GetEquippedWeapon()`, `GetState(Id)`/`SetState`, delegates `OnWeaponStateChanged`, `OnFireModeChanged`. `ApplyEquipped` spawns `WeaponClass` (attach `hand_r`), `Initialize`, calls ALS overlay; unequip writes back state and destroys the actor. `PrimaryAction()` stays the one entry point (fists → combo, gun → `StartFire`), plus `PrimaryActionReleased()` → `StopFire`. Wheel code unchanged (it already reads ammo text; text switches to live state).

## 2. Player integration
- **Equip:** inventory → `SetOverlayState(Data->OverlayState)` (verified: `SetOverlayState`, `EALSOverlayState::PistolOneHanded/PistolTwoHanded` in `ALSCharacterEnumLibrary.h`).
- **Aim:** ALS `AimAction(bool)` exists (`ALSBaseCharacter.h:327`, used by touch AIM today); `SetRotationMode(EALSRotationMode::Aiming)`/`GetRotationMode()` verified. Hold aim → ALS aiming camera + our spread uses `AimSpreadDeg`. Firing without aim = hip fire (rotation stays as ALS has it). Aim-down while no gun = unchanged.
- **Inputs:** `IA_Fire` (Started→`StartFire`, Completed→`StopFire`; mouse-left, replaces the punch Started binding when a gun is equipped, since `PrimaryAction` already routes), `IA_Reload` (R), `IA_FireMode` (B). Created like `IA_WeaponWheel` is today (`NewObject` runtime IA/IMC fallback, so no manual asset step); optional BP overrides on the controller.
- **Montages:** fire (additive-style recoil), reload, equip, played via `PlayAnimMontage` on a **verified slot** — plan §3.2: `Arm R` (fire, equip), `Spine`+`Arm R` (reload) — chosen in M3 after testing on `ABP_HVPlayer`; montage slot names are re-set by script on duplicated copies. Reload time = montage length ↔ `ReloadTime` (play rate scaled).
- **Touch (add-only):** `add_gun_touch_buttons.py` adds FIRE (hold), RELOAD, MODE to `WBP_HVTouchControls` the same way `add_weapon_wheel_touch_button.py` did — **never regenerates the WBP**. C++ side: buttons bound by name, visible only when a ranged weapon is equipped; PUNCH hides while FIRE shows (swap, §6.4). Needs press+release (`UButton` OnPressed/OnReleased — `HVTouchButton` derives from `UButton`; to be confirmed in Stage 2).
- **Crime:** each shot → `FlagCrime()`.

## 3. HUD (C++ first, in `UHVHUDWidget`)
- **White dot**: small `UImage`/`SBorder` circle (4–6 px, white, optional 1px dark outline for contrast) at screen centre, **visible only while a ranged weapon is equipped** (`OnEquippedChanged`), driven by event, not polled. Dot size/colour tunable on the HUD. No spread-gap crosshair in M3 (dot only, as asked).
- **Ammo block** bottom-right (above the touch buttons): `mag / reserve` (e.g. `12 / 60`), fire-mode label (`SINGLE` / `AUTO`), shown only with a gun; "RELOAD" flashes at 0 mag; optional reload progress bar (default off, bool tunable). Updated from `OnAmmoChanged` / `OnFireModeChanged` delegates (no tick).
- Convert to a Widget Blueprint only after the user approves the look.

## 4. Dev menu "Weapons" tab (`UHVDevMenuSubsystem`, same pattern as Player/System tabs)
Toggles: infinite ammo, draw traces, no spread, auto-reload on/off. Buttons: give pistol, fill ammo, drop weapon, spawn pickup in front, cycle fire mode. Info rows: state, last hit bone, FX flash count.

## 5. Mobile budget (§5)
No tick on weapon/pickup; fire via timer; one line trace per shot (two with the aim-point trace; the first can be skipped for NPC providers); no per-shot actor spawn (tracer/impact are BP FX through pooled `UNiagara/Cascade` components attached once, capped 3 flashes); no physics magazine; no projectile actors; one weapon actor alive per character; SoundCue/attenuation reused. Pistol mesh single material, ≤ 2k tris (check Fab `Pistols_B`). Cascade FX from the Fab pack are deprecated: test on device, replace with simple Niagara/mesh flash if they cost.

## 6. Risks
1. **Trace channel vs ALS mannequin:** headshots need the character mesh/physics asset to block `Visibility` and return a `BoneName`; capsule-only blocking gives no bone. Mitigation: verify on `BP_HVPlayer`/`BP_NPC` in Stage 2, add a `HVBulletTrace` custom channel only if needed (touches `DefaultEngine.ini`; will ask).
2. **Montage slot:** no `DefaultSlot` in `ABP_HVPlayer`; wrong slot = nothing plays. Mitigation: slot chosen/verified in test, script-set.
3. **Overlay hand placement:** pistol attached to `hand_r` needs a per-mesh offset (data asset `AttachOffset`, tuned in editor).
4. **Aim camera/touch:** ALS aiming rotation + touch drag; auto-fire feel on touch. Aim assist later.
5. **Saved asset compatibility:** only add fields; never reorder `FHVWeaponEntry`/enum values (existing `DA_Weapons`, wheel).
6. **Same-team hits:** causer must be the character, not the weapon.
7. **Cascade deprecation / Fab FX cost** (see §5). **Licence ambiguity** of `Shooter/` folder (see study).

## 7. Assets needed from the user (nothing is created/migrated until approved)
| Need | Proposal | Who |
|---|---|---|
| Pistol mesh + material + textures | Fab *Military Weapons Dark* `Pistols_B` (already in Tigerhill; user adds the pack to our project via Fab → `Content/Marketplace/MilitaryWeapDark/`) | user downloads; I duplicate into `Content/Main/Mesh/Weapons/` |
| Muzzle flash / impact FX | Pack's `P_Pistol_MuzzleFlash_01`, `P_Impact_*` (Cascade) wired in BP | user wires or approves my script |
| Fire / reload / dry SFX | Pack `PistolB_Fire_Cue`, `Pistol_Reload_Cue`, `Pistol_Raise` | approve |
| Reload + equip anims | ASP `Reload_Pistol`(+montage), `Equip_Pistol_Standing` (ALS skeleton) → copies in `Content/Main/Anims/Gun/`, slot re-set | approve |
| Fire recoil anim | ASP/Mixamo (not Tigerhill `Shooter/Pistol_Fire`: source unclear). Or none: camera recoil + overlay only | decide |
| HUD icon | none for now (text in wheel) | — |

## 8. Files (Stage 2 preview)
New: `Combat/HVGunData.{h,cpp}`, `HVWeaponBase.{h,cpp}`, `HVWeaponPickup.{h,cpp}`, `HVWeaponTypes.h` (state, enums), `Combat/HVAimProvider.h`, `Player/HVWeaponDevMenu.cpp`; edit: `HVWeaponData.h`, `HVInventoryComponent.*`, `HVPlayerCharacter.*` (aim provider, fire/reload/mode, crime), `HVPlayerController.*` (3 inputs), `HVHUDWidget.*`, `HVTouchControlsWidget.*`. Scripts: `setup_weapon_assets.py` (DA_Weapon_Pistol, BP_Weapon_Pistol, BP_Pickup_Pistol, entry→GunData), `add_gun_touch_buttons.py`. Then `Docs/Weapons/Handover.md` + checklist.

## 9. DECISIONS (2026-11-26, user answered — plan approved)
1. Aim assist: **later**. 2. Pickup: **walk-over for everything** (guns and ammo; interact also works). 3. Burst: in code, **off for the pistol, used by the rifle later**. 4. Overlay: **PistolOneHanded**. 5. Drop: **dev menu + wheel only**. 6. Assets: Fab *Military Weapons Dark* + ASP (not `Shooter/`); fire anim = **camera recoil only**. 7. `HVBullet` channel: **only if needed, tell first**. 8. Ammo 12 / 60 / 120 (default, not asked).

## 10. M3b update (2026-11-26) — see `Camera.md`
The core above is **built** (see `Handover.md`). New user requirements (own SpringArm camera + camera profiles, aim-stance with a gun, two-hand pistol, `/Game/Main/Mesh/Gun` meshes, per-shot camera shake, montages + notifies from `/Game/Main/Anims/Montage/Player/`, our own weapon attach instead of the ALS held object) are planned in `Camera.md`. That doc wins where it disagrees with §1.3 (fire montage + notify), §2 (overlay `PistolTwoHanded`, attach bone, aim = zoom) and §7 (art: user's meshes/montages replace the Fab/ASP proposal).

## 9b. Original questions (for reference)
1. **Aim assist** (§6.4): *later* (own small task after M3 feel passes; the aim-provider hook keeps room for it) — or include snap/friction now?
2. **Pickup:** *Interact button* for guns (uses the existing Baat-karo prompt), walk-over for ammo only — or walk-over for everything?
3. **Burst mode:** support in code (data-driven, off for the pistol) — or Single/Auto only?
4. **Pistol overlay:** `PistolOneHanded` (hip, ALS 1H poses) — or `PistolTwoHanded`?
5. **Drop input:** dev menu + wheel long-press only for now — or a DROP touch button/key (G)?
6. **Anims/asset pack:** OK to use Fab *Military Weapons Dark* + ASP pistol reload/equip as above (not the unclear-licence `Shooter/` folder)? Fire anim: ASP/Mixamo, or camera-recoil only?
7. **Trace channel:** OK to add a custom `HVBullet` channel in `DefaultEngine.ini` if `Visibility` can't give bone names?
8. **Ammo start:** pistol 12 + 60 reserve (§6.3), `MaxReserve` 120 — fine?
