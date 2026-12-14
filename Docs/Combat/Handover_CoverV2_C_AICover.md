# Handover — Cover v2 step C: AI cover like the player + slide (2026-12-01)

**Status:** built OK. `setup_player_cover.py` set `anim_Slide_L` in DA_CoverTuning → Slide Left. Not play-tested.
Plan: `Plan_Cover_v2.md`, step C.

## What changed for NPC gunmen (pistol cops today, gang allies later)
1. **Same cover pose as the player:**
   - On reaching cover he switches on pose mode: crouch-cover anims behind low cover, the body turned to the cover.
   - The high-cover step out and back is the same glide the player uses (it replaces the old MoveTo to the peek spot).
   - Switch: DA_CoverTuning → AI → **NPC Cover Pose**. Off = exactly step 2.
2. **Cover near the player only:**
   - The search is now centred on the **player**: cover must be within **15 m of you** (AI Cover Max From Target), and he won't run more than 20 m to reach it (AI Max Run Distance).
   - So a cop never picks a crate far from the fight.
   - Switch: **Search Around Target**. Off = the old search around himself.
3. **Slide and shoot:**
   - Running to cover, about 3.2 m out and at running speed, he sometimes (**Slide Chance** 35 %, one roll per run, 8 s cooldown) slides the rest of the way (`anim_Slide_L`, glided by code), then pops up and shoots at once if a peek token is free.
   - **Slide Right** is empty, so the left slide is used both ways until a mirrored copy exists. Mirroring needs an AnimGraph Mirror node or a baked mirrored anim. The BlueprintTools AnimGraph upgrade (BP Tool Upgrade session) can do that later.

## Files
- `Cover/HVCoverTuning.h`:
  - AI: NPC Cover Pose, Search Around Target, AI Cover Max From Target 1500, AI Max Run Distance 2000.
  - New **Slide** section: Chance 0.35, Cooldown 8, Start Distance 320, Min Speed 300, Duration 0.8, Play Rate 1.2, Shoot After Slide, Slide Left/Right.
- `Cover/HVCoverSubsystem.cpp`: the target-centred search and the run-distance cap in `FindBestCover`.
- `Cover/HVCoverUserComponent.*`:
  - `StartSlide` / `IsSliding` (eased, swept glide plus a one-shot anim in the pose slot).
  - `IsPoseDriven`.
  - Leaving cover stops a slide.
- `Cover/HVShooterBrainComponent.*`:
  - Pose mode on arrival.
  - `TryStartSlide`, and shooting right after a slide.
  - No MoveTo for peeks in pose mode.
- `Content/Main/Python/setup_player_cover.py`: also fills Slide Left.

## Test checklist (PIE; gunfight with pistol cops; dev menu → Cover → Draw cover points on)
- [ ] C1. A pistol cop runs to cover **near you** (within ~15 m), never to a crate far behind himself.
- [ ] C2. Behind low cover he takes the **crouch-cover pose** (same as you), body turned to the crate, gun held.
- [ ] C3. He pops up, shoots and ducks back into the pose (Gunmen: Hidden → Peeking → Hidden).
- [ ] C4. At a wall corner he steps out to shoot and steps back (no running in circles).
- [ ] C5. Over several fights, some runs end in a **slide** into cover, followed by an instant pop-up and shot.
- [ ] C6. A slide never goes through a wall or crate (it stops on contact).
- [ ] C7. Kill him mid-slide: he ragdolls normally, with no sliding corpse.
- [ ] C8. Flank him: he leaves and finds new cover near you.
- [ ] C9. Run 30 m away: the cops follow and pick cover near your new spot (or fight in the open if none).
- [ ] C10. Switch NPC Cover Pose off in DA_CoverTuning: step-2 behaviour (plain crouch, MoveTo peeks).
- [ ] C11. Phone: 3 pistol cops in cover at 30 fps. Searches per second stays in single digits.
- [ ] C12. Player cover (step B) still works the same.

Tunables to try: Slide Chance (1.0 to see it every time), Slide Duration / Play Rate (anim speed vs. glide), AI Cover Max From Target.
