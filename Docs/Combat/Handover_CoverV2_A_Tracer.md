# Handover — Cover v2 step A: bullet tracers (2026-12-01)

**Status:** built OK, and `setup_tracers.py` ran headless (all 3 data assets set and saved). Not play-tested.
Plan: `Plan_Cover_v2.md`, step A.

## What it does
- Every shot (player, cops, any gun) can fly a tracer streak from just past the muzzle to the hit point (or to max range on a miss).
- At most 4 streaks fly at once, across all guns; extra shots get no streak.
- The streak flies at `TracerSpeed` (15000 cm/s) and vanishes at the hit point, so it never pokes through a wall.
- No streak when the target is closer than 2 m.
- The MilitaryWeapDark tracers are a still mesh streak, so the new `UHVTracerSubsystem` moves them. It borrows components from the engine's particle pool, so nothing is allocated per shot.
- The dev menu's impact FX switch (`bDevImpactFX`) also turns tracers off.

## Files
- **New** `Combat/HVTracerSubsystem.h/.cpp`: the world subsystem that flies and pools the streaks.
- `Combat/HVGunData.h`: new **Hafta|Weapon|Tracer** section: Tracer Cascade, Tracer Speed, Tracer Chance, Tracer Min Distance, Tracer Start Offset, Tracer Scale, Tracer Rotation Offset, Max Active Tracers.
- `Combat/HVWeaponBase.h/.cpp`: `SpawnTracer()`, called right after the muzzle flash in `ExecuteShot`.
- **New** `Content/Main/Python/setup_tracers.py`: fills an empty Tracer Cascade on these assets (your own choice is kept on re-run):
  - Pistol and Pistol_Cop → `P_Pistol_Tracer_01`
  - Rifle → `P_AssaultRifle_Tracer_01`

## Editor steps
1. Close the editor. Claude builds, then runs `setup_tracers.py` headless.
2. Open the editor. Check `DA_Weapon_Pistol` → Tracer → Tracer Cascade = `P_Pistol_Tracer_01`.

## Test checklist (PIE)
- [ ] A1. Shoot the pistol at a wall 10 m away: a bright streak flies from the gun to the wall and vanishes there.
- [ ] A2. The streak points along the shot. If it flies sideways or backwards, set **Tracer Rotation Offset** (Yaw 90 / 180) and tell me.
- [ ] A3. If the streak **stays at the muzzle** instead of flying, the emitter isn't local space. Tell me, and I'll switch to moving the mesh directly.
- [ ] A4. Shoot at the sky: the streak flies off and disappears.
- [ ] A5. Shoot point-blank at a wall (< 2 m): no streak.
- [ ] A6. A pistol cop shooting at you: his shots show streaks too (`DA_Weapon_Pistol_Cop`).
- [ ] A7. Rifle on full auto: at most 4 streaks in the air at once, no hitch.
- [ ] A8. Dev menu → impact FX off: no streaks.
- [ ] A9. Phone: a gunfight with 3 cops stays at 30 fps.

Tunables to try live: Tracer Speed (slower = easier to see), Tracer Scale, Tracer Chance.
