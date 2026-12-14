# Plan — Procedural hit react (when no hit animation is assigned)

**Status:** waiting for approval. No code written yet.

## What exists today
- **Hit stop: already in the game.** When a punch lands, attacker and victim both freeze to `HitStopDilation` (0.05) for `HitStopTime` (0.06 s). Settings live in each fighter's melee data asset (`DA_Melee_Player`, `DA_Melee_Cop`, `DA_Melee_Gupta`). Dev menu → Player → "Hit stop" toggles it. Melee only (guns don't hit-stop).
- **Hit react montage:** played only when one is assigned, from the attack's `VictimHitReact` or the victim's `HitReactMontage`. **None is assigned, so nobody reacts.**
- **Gun hits:** no reaction at all (damage only).

## Goal
Every character (player, gang, police, civilians) visibly reacts at the **body part that was hit**, even with no animation assigned. An assigned montage still wins. It has to be cheap enough for the phone.

## How (recommended): short partial physics "flinch"
For about 0.3 s, only the bones **below the hit bone** (e.g. `spine_03` → chest + arms + head, `head` → head only, `upperarm_r` → right arm) blend to physics. They get one small impulse in the hit direction, then blend back to the animation. Legs stay animated, so he keeps standing and moving.
- **Melee:** the hit bone comes from the attacker's height and side (head / chest / left or right shoulder), and the push comes from the attacker.
- **Gun:** the trace's real hit bone (head, arm, chest…), pushed along the bullet direction.
- Uses the physics asset that death ragdolls already use, so no new assets. BP equivalent: "Set All Bodies Below Simulate Physics" + "Set All Bodies Below Physics Blend Weight" + "Add Impulse", blended back on a short timer.

## Mobile safety (rule 13)
- At most **2 flinches at once** in the whole game. Extra hits only get hit stop and the shove.
- Skipped when the character is off-screen or more than 25 m away.
- No per-frame code while idle: a small 30 Hz timer runs only during the 0.3 s blend.
- Skipped while ragdolled or dead (the death ragdoll takes over), and while a montage hit react plays.
- One switch to turn it off globally, plus dev menu stats (active count) for measuring on the RMX3710.

## Settings (new, in a small `UHVHitReactComponent` on `AHVCharacterBase`, so player, NPC, cop and gang all get it)
| Setting | Default |
|---|---|
| `bEnableFlinch` | on |
| `FlinchTime` (blend in + out) | 0.3 s |
| `FlinchMaxWeight` (how loose) | 0.6 |
| `MeleeImpulse` / `GunImpulse` | 4000 / 2500 |
| `MaxDistance` | 2500 cm |
| Global cap of active flinches | 2 (in the police/AI tuning or the component's class defaults) |

## Alternative (if physics turns out too heavy on the phone)
A pure animation flinch: an additive bone rotation on the spine / head / arm, driven by a variable in `ABP_HVPlayer` and `ABP_HVNPC` (done with BlueprintTools). No physics, but stiffer looking, and it needs AnimBP edits. I'd switch to this only if the phone measurement fails.

## Files
- `Combat/HVHitReactComponent.*` (new)
- `Core/HVCharacterBase.*` (creates the component and calls it from `HandleDamaged`)
- `Combat/HVCombatComponent.cpp` (melee hit sends the bone)
- `Combat/HVWeaponBase.cpp` (gun hit sends the bone and direction)
- dev menu row, handover, test checklist

The C++ build needs the editor closed.
