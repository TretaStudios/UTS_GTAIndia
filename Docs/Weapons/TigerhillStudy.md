# Tigerhill study (read-only) — 2026-11-26

Path: `D:\Naresh\UnrealProject\References\Tigerhill` (UE **5.3**, no `Source/`, **Blueprint-only**). Nothing was modified. Blueprints were inspected by string extraction from the `.uasset` files only (no editor opened), so **graph logic is not readable**, only the assets, names and references.

## What it contains
| Folder | What | Source / licence |
|---|---|---|
| `Shooter/` | Own gun pieces: `Pistol_Fire`, `Pistol_Equip`, `Pistol_Mag` anims (FBX), `Pistol_Fire_Montage`, `Reload_ANS`, `BulletTracer_BP`, `Decal_BP`+`Decal_Mat`, `PistolMagazine_BP`/`Magazine_BP`, `HUD/Crosshair_HUD`, `SFX/*` (drop, reload, shell, per-surface impact cues), `PhysMat/*` (Flesh/Glass/Grass/Metal/Rock/Wood), `Mixamo_Retargeter`, `Punch_*` | `License.txt` says only **"Commercial usable."** (no author, no source). **Unclear** → flag. Anim names/`Punch_*`/Mixamo retargeter suggest Mixamo-derived (Adobe terms OK), the SFX origin is unknown. |
| `MilitaryWeapDark/` | Pistol/shotgun/rifle/etc. skeletal meshes (`Pistols_B`, socket **`MuzzleFlash`**, bones Slide/Hammer/Trigger/Clip), pickups, Cascade FX (`P_Pistol_MuzzleFlash_01`, `P_Pistol_Tracer_01`, `P_Impact_*`), sounds (`PistolB_Fire_Cue`, Reload, Raise/Lower), weapon-side anims (`Fire_Pistol_W`, `Reload_Pistol_W`, on `Pistols_B_Skeleton`) | Epic, Fab "Military Weapons Dark" (the pack plan §2.2 already names) → **OK**, Fab Standard licence |
| `AnimStarterPack/` | `Idle_Pistol`, `Equip_Pistol_Standing`, `Reload_Pistol` (+`_Montage` with notifies `PistolReloadEject/Throw/Insert/UnHide`), rifle/shotgun | Epic Animation Starter Pack (§2.2) → **OK** |
| `Realistic_Starter_VFX_Pack_Vol2/` | VFX | Epic Fab pack → OK (check it's not Niagara-heavy) |
| `FPS_Weapon_Bundle/` | meshes + master material + showcase map | **Unknown** author → flag, don't use |
| `AdvancedLocomotionV4/` | ALS v4 (BP version) | same family as ours |

## Findings
1. **Same skeleton as ours.** Montages target `ALS_Mannequin_Skeleton` (`Pistol_Fire_Montage`, `Reload_Pistol_Montage`, `Pistol_Fire`, `Pistol_Equip`). No retarget needed (unlike the melee anims).
2. **Montage slot is `Default`.** Our `ABP_HVPlayer` has **no `DefaultSlot`** (plan §3.2: slots are `Arm R`, `Arm L`, `Spine`, ...). Migrated montages must be re-slotted (BlueprintTools/Python, on a copy in `Content/Main/Anims/Gun/`).
3. **Fire/reload flow (inferred):** a fire montage with FX baked in as notifies; reload via `Reload_ANS` (a Blueprint AnimNotifyState → ammo transfer/magazine drop); `PistolMagazine_BP` is a dropped-mag prop (physics) → **skip** (extra physics actors). Tracer = `BulletTracer_BP`: an Actor with `ProjectileMovement` + Cascade tracer → a moving actor per shot, **too costly/complex for mobile**; we do hitscan, tracer purely as an optional BP-side FX.
4. **Impact:** `PhysMat/*` + per-surface SFX cues + `Decal_BP` (fading decal). Good idea: surface-type → sound/FX. We keep the idea as **surface-type tables in the weapon BP** (decal cap 20, §5), not the assets.
5. **Crosshair:** `Crosshair_HUD` is a UMG canvas with a `CrosshairValue` variable moved by `SlotAsCanvasSlot`. We build our own dot in C++ (no asset).
6. Tigerhill has **no weapon class, pickup or data asset** to reuse: logic is Blueprint graphs for a first-person-style flow. Nothing in C++ to port.

## Take / don't take
| Take (after user approval, duplicate into `Content/Main`, never edit Marketplace) | Don't take |
|---|---|
| Pistol mesh `Pistols_B` + skeleton/material/textures (Fab, licence OK); socket `MuzzleFlash` | `FPS_Weapon_Bundle` (unknown licence) |
| `P_Pistol_MuzzleFlash_01`, `P_Impact_*` (Cascade, deprecated: check on device, else rebuild as Niagara by the user) | `BulletTracer_BP` projectile tracer, `PistolMagazine_BP` physics mag |
| `PistolB_Fire_Cue`/Reload/Raise sounds | Tigerhill `Shooter/SFX/*`, `Shooter/Pistol/*` (licence "Commercial usable.", source unknown) — prototype only |
| ASP `Reload_Pistol` + `Reload_Pistol_Montage`, `Equip_Pistol_Standing`, `Idle_Pistol` (same skeleton) | `Shooter/Pistol_Fire*` / `Punch_*` / Mixamo retargeter (source unclear) — use ASP/Mixamo ones if a fire anim is needed |
| Idea only: PhysMat→surface FX table, fading decal | `Crosshair_HUD` |

Note: ALS already ships pistol **overlay poses** (`ALS_Props_Pistol_1H/2H_Poses`, aim sweeps) selected by `EALSOverlayState::PistolOneHanded/TwoHanded`. A fire montage only needs a recoil kick on top; it need not be a full-body anim.
