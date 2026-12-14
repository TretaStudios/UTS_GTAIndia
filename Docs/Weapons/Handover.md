# Handover — M3 + M3b: gun core, GTA V camera, pistol (2026-11-26)

Plans: `Plan.md` (M3 core), `Camera.md` (M3b research + decisions). Tigerhill: `TigerhillStudy.md`.
Status:
- **Built clean** (editor closed, `Result: Succeeded`, no warnings from our code).
- **Asset scripts ran headless OK.**
- **NOT play-tested** in the editor or on the phone yet.

## M3b decisions applied (user, 2026-11-26)

| Topic | Decision |
|---|---|
| Camera | GTA V: centred behind the player when not aiming, over-the-shoulder on AIM |
| Shoulder | Right by default; SWAP button + Z key |
| Stance | Gun held = `PistolTwoHanded` with free running (sprint OK); AIM = body faces the camera |
| Hip fire | The body faces the shot for 1 s |
| Dot | Shown only while aiming |
| Weapons | Pistol + a rifle stub |
| Attach | Bone `VB RHS_ik_hand_gun` |
| Notifies | `Fire` / `ReloadRefill` / `EquipAttach` / `UnequipDetach` |
| Fire montage | Restarts every shot |
| Unequip | Equip montage played reversed; no holster |
| Muzzle | Offset in the data asset |
| Camera shake | Code-made `UHVCameraShake_GunFire` |
| FX / SFX | None yet |

## Files (M3b)
| File | What |
|---|---|
| `Player/HVCameraProfile.h` | **new**: `FHVCameraProfile` (arm, socket/target offset, FOV, lag, probe, look scale, blend time) and `UHVCameraProfileSet` (Default / Aim / Death, crouch Z, swap time, pitch limits) |
| `Player/HVCameraRigComponent.{h,cpp}` | **new**: blends the SpringArm + Camera between profiles (smoothstep), shoulder swap, crouch, death. **Ticks only while blending.** |
| `Player/HVPlayerCharacter.*` | `CameraArm` (SpringArm, probe `ECC_Camera`), `FollowCamera`, `CameraRig`, `SetAimHeld`, `IsAimHeld`, `SwapShoulder`, `HasGunEquipped`, `OnAimChanged`, `HipFireFaceTime`. ALS `AimAction` / `CameraTap` (= swap) / `CameraHeld` (disabled, no first person) / `CameraUp/Right` (× profile look scale) are overridden. View mode is locked to third person. `IsAiming()` = AIM held. |
| `Core/HVPlayerController.*` | ctor: `PlayerCameraManagerClass = APlayerCameraManager`; pitch limits from the profile set; **Z = swap shoulder** (runtime action) |
| `Combat/HVGunData.h` | `FireMontage`, `UnequipMontage`, `bReverseEquipForUnequip`, the 4 notify FNames, `FireNotifyTimeout`, `EquipAttachFallback`, `EquipLockTime`, play rates, `MuzzleLocalOffset/Rotation`, per-gun `AimCamera` override. Defaults: `PistolTwoHanded`, `VB RHS_ik_hand_gun`. |
| `Combat/HVWeaponBase.*` | Binds the owner's `OnPlayMontageNotifyBegin`. A trigger pull plays the fire montage, and the bullet goes out on `Fire` (if no notify arrives within 0.15 s, it fires on a timer with one log warning). Ammo moves on `ReloadRefill` (otherwise at `ReloadTime`). Fire is locked during equip. Muzzle fallback offset. |
| `Combat/HVInventoryComponent.*` | **Equip:** the gun spawns hidden and is shown on `EquipAttach` (fallback: 40% of the montage). **Gun → fists:** unequip montage, or Equip reversed; the gun is removed on `UnequipDetach` (fallback timer). Gun → gun and drop are instant. |
| `Combat/HVWeaponPickup.*` | + `PickupSkeletalMesh` (for M9 / AR4) |
| `Combat/HVCameraShakes.*` | + `UHVCameraShake_GunFire` |
| `UI/HVHUDWidget.*` | dot only while aiming (`bAimDotOnlyWhileAiming`), listens to `OnAimChanged` |
| `UI/HVTouchControlsWidget.*` | + `ShoulderButton` (SWAP, gun only). The AIM button already goes through `AimAction`, so it now drives `SetAimHeld`. |
| `Player/HVPlayerDevMenu.cpp` | new **Camera** tab: active profile, aim toggle, shoulder, live ± for arm / shoulder Y / heights / FOV / lag / look scale / blend, hip-fire time |
| `Content/Main/Python/setup_camera_assets.py` | **new**, ran OK (`Saved/CameraSetup.txt`) |
| `Content/Main/Python/add_gun_touch_buttons.py` | + ShoulderButton (ran OK; the existing buttons were skipped) |

## Assets changed (backup before the change: `Saved/PreCameraSnapshot/`)
- **New:** `/Game/Main/Data/Camera/DA_CameraProfiles`, `DA_Weapon_Rifle`, `BP_Weapon_Rifle`, `BP_Pickup_Rifle` (rifle **not** in `DA_Weapons`).
- **`BP_HVPlayer`:**
  - `CameraRig.Profiles` = `DA_CameraProfiles`
  - **`OnUpdateHeldObject` = entry → `ClearHeldObject` only** (switch and 8× AttachToHand removed)
  - `OnUpdateHeldObjectAnimations` emptied
- **`BP_HVPlayerController`:** `PlayerCameraManagerClass` = `PlayerCameraManager` (was `ALS_PlayerCameraManager`).
- **`DA_Weapon_Pistol`:**
  - `PistolTwoHanded`, `VB RHS_ik_hand_gun`
  - muzzle offset (0, 19.5, 4) with yaw 90
  - `UHVCameraShake_GunFire` ×1.0
  - Fire / Reload / Equip montages from `Anims/Montage/Player/Pistol`
- **Pistol meshes:** `BP_Weapon_Pistol.Mesh` and `BP_Pickup_Pistol.PickupSkeletalMesh` = `M9`.
- `WBP_HVTouchControls`: + ShoulderButton / ShoulderLabel.
- Untouched: the montages, the meshes, ALS_AnimBP, the NPC BPs (they still show the ALS M9 for the AI "weapon pose" until M5), Marketplace.

## What you do
1. **Add the notifies** (type *Play Montage Notify*, field *Notify Name*):
   - `Pistol_Fire_Montage`: `Fire`, **near the start (< 0.1 s)**. The existing `PlayMontageNotify` can just be renamed.
   - `Reload_Pistol_Montage`: `ReloadRefill`, where the new mag goes in.
   - `Pistol_Equip_Montage`: `EquipAttach`, where the hand grabs the gun.
   - When you make an unequip montage: set it in `DA_Weapon_Pistol.UnequipMontage` with `UnequipDetach`.
   - Until then the timers work and the log says which notify is missing (once each).
2. **Tune the camera** in the dev menu **Camera** tab (the values are live, not saved), then copy them into `DA_CameraProfiles` (Default / Aim / Death).
3. **Pistol in the hand:** if the grip or muzzle looks off, adjust `DA_Weapon_Pistol` → `AttachOffset`, then `MuzzleLocalOffset/Rotation`. Turn on dev menu → Weapons → *Draw shot traces* to see the muzzle.
4. Optional: place `BP_Pickup_Pistol` in the level to test the walk-over pickup.

## In-engine test checklist (PlayArea / L_Lane)
1. Open the project: no red Blueprints (`BP_HVPlayer`, `BP_HVPlayerController`, `BP_Weapon_*`, `BP_Pickup_*`, `WBP_HVTouchControls`). In `BP_HVPlayer`, `OnUpdateHeldObject` shows only Entry → ClearHeldObject.
2. **Camera, no gun:**
   - centred behind the player
   - mouse/touch look works; pitch is clamped (−70 / +60)
   - walls push the camera in
   - crouch lowers it smoothly
   - jumping and mantling don't snap it
3. **Dev menu → Weapons → Give pistol:**
   - the equip montage plays and the M9 appears in the right hand mid-draw (no second ALS gun)
   - two-hand pistol pose; **no dot**; FIRE / RELOAD / MODE / SWAP show
   - **running and sprinting work** while holding the gun
4. **Hold AIM** (right mouse / touch AIM):
   - the camera blends over the right shoulder in ~0.2 s, FOV narrows
   - the body faces the camera, the dot appears, look is slower, sprint stops
   - release → centred again, the dot hides
5. **Z / SWAP** → left shoulder (blend), again → right.
6. **Fire while aiming:**
   - fire montage, shot, camera shake + kick, ammo −1
   - without a `Fire` notify yet: still shoots, with **one** log warning
   - shooting an NPC hurts it; headshot ×2; a wall in front blocks
7. **Hip fire** (no AIM): the body turns to the shot and stays facing while you keep firing, then runs freely again ~1 s after the last shot. Spread is wider (*Draw shot traces*).
8. **Reload:** R / RELOAD → montage; the ammo count changes at `ReloadRefill` (or at the end); empty mag auto-reloads.
9. **Weapon wheel → Fists:** the equip montage plays backwards and the gun disappears partway. The camera/aim resets, and the dot and gun buttons hide. Quickly re-select Pistol during that → no stuck or duplicate gun.
10. **Drop** (dev menu): the gun leaves at once and the pickup keeps its ammo (M3 test 8).
11. **Die while aiming:** ragdoll; the camera pulls back (Death profile); restart is clean, with the camera back to Default.
12. **Phone (RMX3710):** 30 fps while aiming and auto-firing; write the `stat unit` numbers here.

## Fix 2026-11-26: fire montage broke the aim and the pose (user-approved)

**Cause:**
- `Pistol_Fire_Montage` played a full pose on Arm L, Arm R, Spine, Head **and `Curves`**.
- In `ABP_HVPlayer` (LayerBleding), the `Curves` slot replaces every layering curve. `Pistol_Fire` has only 9 of the 16 curves ALS's two-hand pistol pose uses: no `Enable_SpineRotation`, `Layering_Spine(_Add)`, `Enable_HandIK_L`, `Layering_Head_Add`, `Layering_Pelvis` or `Layering_Legs`.
- So during each shot the aim spine rotation (AnimGraph Two Way Blend on `Enable_SpineRotation`) switched off.
- Its arm pose is also far from `ALS_Props_Pistol_2H_Poses`: about 33° on the right upper arm, 55–69° on the left upper arm, 28–57° on the left hand.

**Fix** (`Content/Main/Python/setup_additive_fire.py`, ran headless OK, `Saved/AdditiveFire.txt`):
- **New `Pistol_Fire_Additive`:** a copy of `Pistol_Fire`, made additive in local space with frame 0 of `Pistol_Fire` as the base. All its curves were removed, so ALS keeps its own.
- **New `Pistol_Fire_Additive_Montage`:** a copy of your montage, now with tracks on **Arm L, Arm R and Spine only**, no `Curves` track. Your `Fire` notify (Play Montage Notify) was kept.
- **`DA_Weapon_Pistol.FireMontage`** now points at the new montage.
- Your `Pistol_Fire` and `Pistol_Fire_Montage` were not changed.

**BlueprintTools:** new `SetMontageSlotTracks(Montage, Anim, SlotNames)`, which rebuilds a montage's slot tracks.

**Fix 2 (same day): the hands swung right on every shot** (seen in your recording).
- Measured: the source `Pistol_Fire` only pulls the hands about 5 cm back toward the body, with almost no sideways motion. The kick peaks at 0.3–0.5 s into the anim.
- Cause: the first version was a *local-space* additive. Its per-bone rotation changes were re-applied on ALS's arm pose, which is 30–55° different, so the same rotations pointed somewhere else and the hands swung right.
- Fix: `Pistol_Fire_Additive` is now **mesh-space rotation additive** (the same type ALS uses for its aim sweeps), so the kick keeps its real direction. Re-ran `setup_additive_fire.py`.
**Fix 3 (same day): kick timing**
- **Trim:** `Pistol_Fire_Additive_Montage` now plays `Pistol_Fire_Additive` from **0.22 s to 1.13 s** (0.91 s long). The motionless lead-in is cut, so the kick starts at once and peaks about 0.18 s after the shot.
- **`Fire` notify:**
  - Your notify was at 0.232 s, which is exactly where the kick starts.
  - On our copy it moved to **0.012 s** (the same moment after the trim). There is exactly one Play Montage Notify, with Notify Name = `Fire`.
  - If it had stayed at 0.232 s, the C++ 0.15 s timeout would have fired the shot first and then ignored the notify.
- **Blend:** in 0.05 s (so the kick isn't faded out), out 0.2 s.
- **Tool:** `SetMontageSlotTracks` got `StartTime` / `EndTime` and now reports each notify's real name and time.
**Fix 4 (17:10): rebuild from your current assets**

What I found:
- `Pistol_Fire_Additive` had become **1 frame (0.033 s)** and its montage **0 s long**, so the recoil was broken. Backup: `Saved/PreFireRebuild/`.
- You had changed `Pistol_Fire` (its curve names are now lowercase) and set your montage's blend in/out to 0.10.
- `Pistol_Fire1` is a 1-frame pose you made. It isn't used.

`setup_additive_fire.py` now **rebuilds both copies from your current `Pistol_Fire` and `Pistol_Fire_Montage` on every run**:
- **Trim:** it finds the kick start by itself (right hand moves more than 0.5 cm from frame 0) and starts the montage 0.02 s before it.
- **`Fire` notify:** it reads your notify time, keeps it on the same moment of the anim, and clamps it to 0.12 s or earlier.
- **Blend:** it keeps your blend in/out.

Current result:

| Item | Value |
|---|---|
| Kick start | 0.211 s |
| Montage range | `Pistol_Fire_Additive` 0.191–1.133 s (0.94 s) |
| `Fire` notify | 0.041 s (yours was 0.232 s) |
| Blend in / out | 0.10 / 0.10 |
| `DA_Weapon_Pistol.FireMontage` | the rebuilt montage |

**After you edit the fire anim or montage again:** close their tabs and run the script again. It does not touch your originals.

**Fix 5: the hands drifted when aiming up or down → rigid upper-body kick (your decision)**

Cause:
- Measured: `Pistol_Fire`'s kick is almost all arm-joint bending (upper arms 20–28°, hands ~25°, spine only 1.7°).
- ALS pitches the arms for up/down aim, so any arm-joint change, in local or mesh space, points in a different direction at high or low aim. That is the drift.

Fix: `Content/Main/Python/setup_recoil_kick.py` (ran headless OK, `Saved/RecoilKick.txt`).
- **New `Pistol_Recoil_Additive`:** a generated anim that **only rotates `spine_03`**.
  - The axis is the body's left-right axis, and the direction is checked so the gun hand rises (about 5.9 cm at peak).
  - The curve is a smooth rise to **6°** at 0.06 s, then back to 0 by 0.35 s. Checked: 0.033 s → 3.5°, 0.066 s → 5.9°, 0.2 s → 3.2°, 0.35 s → 0°.
  - Local-space additive, with its own frame 0 as the base.
- **New `Pistol_Recoil_Montage`:** **`DefaultSlot`** only, which is the last node in `ABP_HVPlayer`, after the aim offset and hand IK. It is 0.40 s long, with `Fire` at 0.01 s and blend in/out of 0.03 / 0.08 s.
- **`DA_Weapon_Pistol.FireMontage`** = `Pistol_Recoil_Montage`, play rate 1.
- The arms and gun now move together with the upper body, so the kick looks the same at every aim angle. The camera recoil and shake from the data asset still play on top.
- **Tune** at the top of the script, then run it again: `KICK_DEG`, `RISE_TIME`, `RETURN_TIME`, `FIRE_NOTIFY_TIME`, `BLEND_IN` / `BLEND_OUT`, and `KICK_BACK_DEG` for a small sideways twist.
- **No longer used for firing:** `Pistol_Fire_Additive` and its montage. They are kept; delete them if you like. Your `Pistol_Fire` and `Pistol_Fire_Montage` were only read.

Check in PIE:
1. Aim fully up, level and fully down, and fire: each time the gun kicks up about the shoulders and returns, with no sideways drift.
2. Hip fire: the same kick.
3. Walking or crouched while firing: no sliding or leg pop. `DefaultSlot` adds only to `spine_03`.
- **Hip fire:** the body turns to face the camera for 1 s. That turn is intended, not the bug.

**Check in PIE:**
- Aim up or down and fire: the gun stays on the dot and only the kick plays.
- Hip fire from the relaxed pose: no snap to another stance.
- If the kick is too small or too large, change `FireMontagePlayRate`, or the montage's blend in/out.

**`Reload_Pistol` / `Pistol_Equip`:** they are also full poses with no curves, and they play without a `Curves` track, so ALS's curves are kept. Their arm pose may still be off. Fix them the same way only if they look wrong.

## Fix 2026-11-26: the left hand stayed on the gun during reload (user-approved)

**Cause:**
- In `ABP_HVPlayer`, the `HandIK` layer pins `hand_l` to the gun with weight `Enable_HandIK_L` × `Layering_Arm_L` (ALS `UpdateLayerValues`).
- The ALS two-hand pistol pose sets both to 1.
- `Reload_Pistol` had no curves and its montage had no `Curves` track, so the IK stayed fully on during the reload.

**Fix** (`Content/Main/Python/setup_reload_curves.py`, ran headless OK, `Saved/ReloadCurves.txt`):
- **New `Reload_Pistol_HV`:** your anim plus 17 ALS curves.
  - Each curve is set to the ALS two-hand aim value (sampled from `ALS_Props_Pistol_2H_Poses` at 0.18 s): `Enable_SpineRotation` 1, `Layering_Spine` 1 / `_Add` 0.5, `Head_Add` 0.35, and so on.
  - Arms: `Layering_Arm` 1, `_Add` 0, `_LS` 1. Hands: `Layering_Hand` 1.
  - **Except `Enable_HandIK_L`:** 1 → 0 by 0.10 s, stays 0, then back to 1 over the last 0.15 s.
- **New `Reload_Pistol_HV_Montage`:** tracks Head, Spine, Arm L, Arm R **+ `Curves`**.
- **`DA_Weapon_Pistol.ReloadMontage`** = `Reload_Pistol_HV_Montage`.
- Your `Reload_Pistol` and `Reload_Pistol_Montage` were only read.
- **The montage has no `ReloadRefill` notify yet.** Ammo moves at the end of `ReloadTime`, with one log warning. Add the notify to **your** `Reload_Pistol_Montage`, then run the script again: it rebuilds the copies and keeps your notifies.
- **Tune** `HANDIK_FADE_OUT` / `HANDIK_FADE_IN` at the top of the script.

**Check in PIE:**
1. Reload while standing, aiming and walking: the left hand leaves the gun, fetches the mag and comes back.
2. The pistol stays in the right hand.
3. The aim, spine and head stay as before.
4. After the reload: no pop when the left hand snaps back onto the gun.

## Notes / caveats
- **Crouch:** the shrinking capsule already drops the camera; `CrouchPivotZ` (−10) is extra on top.
- **Reversed equip for unequip:**
  - The equip montage plays at a negative rate. If it looks wrong, set `bReverseEquipForUnequip` off: the gun then simply disappears.
  - Better still, add a real unequip montage.
- **Hip fire spread:** `IsAiming()` (spread) = AIM held only, so a hip shot is inaccurate even while the body faces the shot.
- **ALS key binds:** the ALS camera "hold" (first person) does nothing now; "tap" swaps the shoulder.
- **Not done:**
  - aim assist
  - rifle montages / wheel row
  - NPC gun attach (M5)
  - FX / SFX
  - Android build
- Suggest commit (once git exists): `M3: gun core + pistol + GTA V camera working` (after your test passes).

---
## Addendum 2026-11-27 — muzzle VFX check, shot→damage→death chain

**Muzzle flash (Cascade) — bug found and fixed in `AHVWeaponBase::MuzzleParticleSetup`:** it was guarded by `!MuzzleFlashComp`, but the component is created in the constructor, so the block never ran (no template from the data asset, no attach to the muzzle socket). Now: sets `GunData->MuzzleFlashCascade` as the template (if set; otherwise the template you set on the Blueprint component stays), attaches to the `MuzzleSocket` (else to the `MuzzleLocalOffset/Rotation` fallback), applies `MuzzleFlashScale` after attaching. `ExecuteShot` plays it with `ActivateSystem(true)` only when the 3-flash budget allows. `OnFired` still fires for extra BP effects: don't spawn the same flash there too.

**Shot → damage → death chain (all existing, now complete):**
1. `ExecuteShot`: camera ray → aim point → muzzle → aim point trace (`TraceChannel`, default Visibility).
2. Hit actor: bone in `HeadBones` → damage ×`HeadshotMultiplier`; `UGameplayStatics::ApplyPointDamage` with the **shooter character as causer**.
3. `UHVHealthComponent::HandleTakeAnyDamage`: team check (no friendly fire), health −= damage, `OnHealthChanged`; at 0 → `bIsDead`, `OnDied(Victim, Killer)`.
4. `AHVCharacterBase::HandleDied → HandleDeath(Killer)` (new, shared by everyone): cancel attack, unregister AI sight stimuli, stop + detach the AI controller (NPCs only), ragdoll if `bRagdollOnDeath`, corpse stops blocking Visibility traces (`bCorpseIgnoresBullets`), `SetLifeSpan(CorpseLifeSeconds)`, Blueprint event **On Character Died (Killer)**.
5. NPC defaults (`AHVNPCCharacter` ctor): `bRagdollOnDeath = true`, `CorpseLifeSeconds = 12`. Player keeps its own ragdoll + fail-mission path. All three are per-Blueprint tunables under `Hafta|Death`.

**Checklist (in editor, after a full build):**
1. Weapon: `DA_Weapon_Pistol` → set *Muzzle Flash Cascade* (e.g. `P_Pistol_MuzzleFlash_01`, copied into Content/Main). Fire: flash appears at the barrel every shot, restarts cleanly in Auto, never more than 3 alive.
2. No `MuzzleFlash` socket on the mesh? Flash must still sit at the muzzle via `MuzzleLocalOffset/Rotation` (set in the data asset).
3. Shoot a `BP_NPC` (not same team as you): HUD enemy bar drops by 25 per body hit, **50 per headshot**; dev menu *Draw shot traces* shows the line ending on the target.
4. At 0 health: NPC ragdolls, stops moving/attacking, is not tracked by AI sight, bullets pass through the body to the next enemy; the body disappears after ~12 s (`CorpseLifeSeconds`; set 0 to keep it).
5. Shooting the corpse deals no further damage / no events.
6. Same-team NPC (Gang): no damage. Civilian (shopkeeper): takes damage (see caution).
7. Player death still: ragdoll, fail screen, restart works (base now also unregisters stimuli and ignores Visibility for the body).
8. Optional: add *On Character Died* in `BP_NPC` for a sound/FX.

**Caution:** `AHVShopkeeper` (Gupta) is an NPC, so killing him with the pistol ragdolls and removes him after 12 s; the mission has no "shopkeeper killed" rule yet. Say if you want one, or set `CorpseLifeSeconds = 0` / `bCanBeDamaged` handling on him.

---
## Fix 2026-11-27 — 5 gun issues from play test (hits on AI, sparks, ragdoll, mobile FX, trace alignment)

**1. Shots went through AI. Cause:** the stock `Pawn` (capsule) and `CharacterMesh` (mesh) collision profiles **ignore Visibility**, and the gun traced on Visibility. So every character, placed or spawned, was invisible to bullets.
- **New `Weapon` trace channel** (`Config/DefaultEngine.ini`, `ECC_GameTraceChannel1`, C++ name `HVCollision::Weapon` in `Combat/HVWeaponTypes.h`). Default **Block**, so walls, floors and props stop bullets.
- Profiles edited: `Pawn` and `Spectator` → Ignore. `CharacterMesh` → Block. `Trigger`, `OverlapAll`, `OverlapAllDynamic`, `OverlapOnlyPawn` and `UI` → Overlap, so trigger volumes and the pickup sphere don't eat bullets.
- `UHVGunDataAsset::TraceChannel` now defaults to `Weapon`. Both `DA_Weapon_Pistol` and `DA_Weapon_Rifle` never saved their own value, so they pick it up automatically.
- `AHVCharacterBase::ApplyWeaponCollision()` (BeginPlay, every character): capsule **ignores** Weapon, mesh **blocks** it (physics-asset bodies → `Hit.BoneName` → headshots). It runs at runtime because BP_NPC and BP_HVPlayer store ALS's own collision values.
- Corpses ignore Weapon + Visibility (`bCorpseIgnoresBullets`).

**2 + 4. Impact sparks (mobile-cheap):** new data-asset group **Hafta|Weapon|Impact**:
- `ImpactFXCascade` / `ImpactFXNiagara` (world), and optional `ImpactFXCharacterCascade` / `ImpactFXCharacterNiagara` (character hit). If both types are set, Niagara wins.
- `ImpactFXScale`, `ImpactFXRotationOffset` (the FX's X axis = surface normal), and `ImpactFXMaxDistance` 3500 cm (no FX farther from the camera).
- Spawned with the **engine's component pool** (`AutoRelease`), so there's no allocation per shot after the first few. Capped by the existing `MaxImpactFXPerWindow` (6 per 0.5 s, shared by all guns).
- No decals.
- **No asset is assigned yet** (art-approval rule). Suggested placeholder, used by reference only (Marketplace untouched): `Marketplace/Guns/MilitaryWeapDark/FX/P_Impact_Stone_Small_01` or `P_Impact_Metal_Small_01`. Check their emitter count on the phone, or duplicate one into `Content/Main` and trim it to a single sprite burst.
- Dev menu → Guns → Debug → **Impact FX (sparks)** toggles them for A/B testing.

**3. Abrupt ragdoll. Causes:**
- **(a)** The NPC's distance throttle kept the actor and mesh ticking at 5–15 Hz, so the ragdoll pose updated in jumps.
- **(b)** The AI controller was detached *before* `RagdollStart()`, and ALS only drags the actor along with the body while the pawn has a controller. The capsule stayed behind, and with fixed skeletal bounds and "only tick when rendered" the body could freeze or pop.
- **(c)** There was no impulse from the killing shot.

**Fix:**
- `AHVNPCCharacter::HandleDeath`: throttle off (tick every frame), fixed bounds off, `AlwaysTickPoseAndRefreshBones`, then the base death.
- The controller is kept until the body is at rest.
- `UHVGunDataAsset::DeathImpulse` (350 cm/s velocity change on the hit bone, 0 = off) through `AHVCharacterBase::AddRagdollImpulse` (BlueprintCallable).
- **Settle + freeze** (`Hafta|Death`): after `RagdollFreezeCheckDelay` (3 s), then once a second, the pelvis is checked. Below `RagdollRestSpeed` (15 cm/s), or after `RagdollMaxSimSeconds` (8 s), the bodies sleep, mesh and actor tick stop, and the NPC drops its AI controller. Frozen corpses cost ~0 CPU until `CorpseLifeSeconds` (12 s) removes them.
- ALS's own `RagdollUpdate` (velocity-scaled joint stiffness) is unchanged. It lives in the plugin.

**5. Trace looked off.**
- Spread was added to the **muzzle** ray (4° hip), so shots strayed from what the dot showed. Spread is now applied **once, to the camera ray through the dot**. The muzzle ray then goes exactly to that aim point (plus 10 cm, so the surface is still hit), and only cover in front of the gun can block it.
- Most of the "miss" was really issue 1: the ray passed through the NPC and hit the wall behind.
- The camera is our SpringArm camera through the default `PlayerCameraManager` (`GetPlayerViewPoint`), and the HUD dot is anchored at exactly 0.5 / 0.5, so the camera ray is the screen centre.
- Dev menu → Guns → Debug → **Draw shot traces** now draws:
  - **blue** = camera ray, with a **cyan** point at the aim point
  - **red/green** = muzzle ray (red = hit)
  - **yellow** = impact, with an **orange** stick for the surface normal (where sparks spawn)
  - lines last 2 s

**Files:** `Config/DefaultEngine.ini`; `Combat/HVWeaponTypes.h`, `HVGunData.h`, `HVWeaponBase.h/.cpp`; `Core/HVCharacterBase.h/.cpp`; `AI/HVNPCCharacter.h/.cpp`; `Player/HVPlayerDevMenu.cpp`. The build is clean, with no new warnings.

**Editor steps:**
1. Open the editor (full build done). Project Settings → Collision should list Trace Channel **Weapon**.
2. *(When you approve a spark asset)* `DA_Weapon_Pistol` → Hafta|Weapon|Impact → set `ImpactFXCascade`. If sparks spray along the wall instead of out of it, set `ImpactFXRotationOffset` Pitch −90.

**In-engine checklist (PIE, then phone):**
1. Dev menu AI → spawn +5 (spawned) and also shoot a **placed** BP_NPC: each body hit drops the health bar by 25. Not same team (Gang = no damage, by design).
2. Headshot (`head` / `neck_01`): 50 damage. Shots between the legs or beside the arm (inside the capsule, outside the mesh) **miss**, because the capsule ignores bullets.
3. Draw shot traces on, AIM held, No spread on: the blue line runs through the white dot, the cyan point sits on what the dot covers, and the red line ends on the same point (yellow).
4. No spread off: hip shots scatter **around the dot** (camera cone), not around the gun barrel.
5. Stand with a low wall just in front of the muzzle and aim over it at an NPC: the red line stops at the wall (cover still blocks).
6. Sparks *(after step 2 of the editor steps)*: a burst at the yellow point, pointing out of the surface, on walls and on NPCs. A burst NPC firing never shows more than ~6 bursts per half second. Nothing appears beyond 35 m.
7. Kill an NPC: it falls **away from the shot**, smoothly at full frame rate, lands and comes to rest on the floor with no popping, no sinking and no freeze mid-air. After ~3–8 s it is still (frozen). It disappears at 12 s.
8. Kill an NPC 20–30 m away and one half off-screen: the fall is still smooth.
9. Shoot the corpse: bullets pass through to whatever is behind it.
10. Trigger volumes / the pickup sphere don't stop bullets (shoot through a dropped gun's pickup area).
11. **Phone (RMX3710):** `stat unit` + `stat particles` while holding Auto fire on a wall for 10 s with 4 NPCs alive. Note Game / GPU ms with **Impact FX** on vs off (dev menu). The budget is Game < 20 ms, GPU < 28 ms. Also kill 3 NPCs at once and watch Game ms while they ragdoll, then after they freeze.

---
## Mobile FX copies 2026-11-27 (user-approved)

**What:** trimmed copies of the pistol's 3 Cascade FX in `Content/Main/FX/`. `DA_Weapon_Pistol` now points at them. The Marketplace originals were not edited.

| Copy | Kept emitters | Per shot, before → after | Removed |
|---|---|---|---|
| `P_Impact_Metal_Mobile` (wall) | Core (flash), Sparks Large Gravity | 6 emitters / ~200 particles → **2 / ~10** | Smoke, Embers, Sparks Small (150), Sparks Large, the particle light, GPU collision. All CPU now. |
| `P_Blood_Mobile` (NPC hit) | blood_b, drops | 4 / ~140 → **2 / 16** | smoke, dirt, GPU collision. Bounds 5.5 m → 0.8 m. All CPU now. |
| `P_MuzzleFlash_Mobile` | Flash Core, Streaks | 5 / ~30 → **2 / ~5** | both smoke emitters, the particle light |

**How:**
- `Content/Main/Python/make_mobile_fx.py` (headless, editor closed). Use `--report` to list the emitters and `--apply` to rebuild the copies and repoint the data asset. The log is in `Saved/MobileFX.txt`.
- To tune, change the keep lists or max burst at the top of the script and run `--apply` again.
- It uses a new BlueprintTools class, `UParticleEditTools`, with `ReportParticleSystem` and `TrimParticleSystemForMobile`. That class refuses to edit `/Marketplace/` paths.
- The copies still use the pack's materials (shared, not duplicated).

**Checklist:**
1. Open each copy in Cascade and hit Restart: there should be a visible flash plus a few sparks or drops, with no errors in the Cascade log.
2. In PIE, fire at a wall and at an NPC: sparks or blood show at the hit point; the muzzle flash still reads.
3. If the sparks spray along the wall, set `ImpactFXRotationOffset` Pitch to −90.
4. **Phone:** `stat unit` + `stat particles` with Auto fire held on a wall for 10 s. Compare with the dev-menu **Impact FX** toggle off. The muzzle flash no longer lights the scene; that is intended, since it had a particle light.
5. Too thin? Raise `MAX_BURST` (8) for that copy in the script and run `--apply` again.


## Aim dot per weapon + player setting 2026-12-01

The WEAPON decides if it has a dot; the PLAYER decides when it shows.

**Where to change**
| What | Where |
|---|---|
| Per weapon (has a dot or not) | `DA_Weapon_*` -> **Crosshair Type** (`Dot` / `None`), field at `Source/GTAIndia/Main/Combat/HVGunData.h:55` |
| Player default (always / only aiming) | Editor: **Project Settings > Game > Hafta Player Defaults > Aim Dot Mode** (saved to `Config/DefaultGame.ini`). A player choice made in the dev menu (saved on the device) overrides it; dev menu "Default" goes back to this |
| At runtime | Dev menu -> **Camera** tab -> "Aim dot (Gun held / Only aiming)" (`Player/HVPlayerDevMenu.cpp`) |
| Master off-switch | `bShowAimDot` on the HUD widget (`UI/HVHUDWidget.h`). The old `bAimDotOnlyWhileAiming` was removed |

**Files:** `Core/HVPlayerSettings.h` (new `EHVAimDotMode`, `AimDotMode`, `SetAimDotMode`), `UI/HVHUDWidget.h/.cpp` (dot rule + redraw on setting change within one 0.1 s poll), `Player/HVPlayerDevMenu.cpp`, `Core/HVPlayerDefaultsSettings.h` (new, Project Settings page), `Content/Main/Python/set_aim_dot.py` (new).

**Run once after the build:** `python Plugins/BlueprintTools/Scripts/ue_remote.py run Content/Main/Python/set_aim_dot.py` (Pistol + Rifle = Dot, Cop + Gang = None).

**In-engine checklist**
1. Fists equipped: no dot (either setting).
2. Pistol, setting "Only aiming": dot only while AIM is held. Setting "Gun held": dot whenever the pistol is in hand.
3. Change the setting in the dev menu with the pistol out: the dot reacts within about 0.1 s, no restart.
4. Restart the game: the dev-menu value is the one you left (saved in `Saved/Config/.../GameUserSettings.ini`).
5. Set `DA_Weapon_Pistol` Crosshair Type to `None`: no dot in either setting. Set it back to `Dot` afterwards.