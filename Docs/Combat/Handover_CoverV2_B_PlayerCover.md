# Handover — Cover v2 step B: player cover, GTA V style (2026-12-01)

**Status:** built OK. `setup_player_cover.py` ran headless: the 6 anims are set and saved in DA_CoverTuning, and `CoverButton` was added to `/Game/Main/Blueprint/UI/WBP_HVTouchControls` (compiled, saved). Not play-tested.
Plan: `Plan_Cover_v2.md`, step B. NPCs are unchanged in this step (they get the pose in step C).

## How it plays
1. **COVER button** (above SPRINT): always on screen.
   - Greyed and not pressable when no free cover point is within 7 m in front of the camera.
   - White when cover is in reach.
   - Yellow while you are in cover or running to it.
2. **Tap it:** you walk (under 3 m) or run (over 3 m) to the point along the NavMesh. Moving the stick cancels the run.
3. **In cover:**
   - Low cover: the crouch-cover pose (`anim_CoverDown_*`), facing the cover.
   - High cover (walls): the normal ALS standing pose.
   - Whatever is in your hands stays held, because the pose plays in ALS's `BaseLayer` slot, under the weapon overlay.
4. **Stick left/right** slides you along the cover (Loop anim). You stop at the cover's end. Pushing on there plays the Look anim (looking round the corner). You face the way you last slid.
5. **Stick away from the cover** for 0.2 s, or **COVER again**, leaves cover. Your stance before cover comes back (crouched stays crouched).
6. **AIM:**
   - Low cover: you stand up and aim over it.
   - High cover: you step 70 cm out of the end you face and aim.
   - Release AIM: you go back into the cover pose.
7. **FIRE without AIM:** you pop out, shoot, and duck back 0.5 s after you let go.

## Files
- `Cover/HVCoverTuning.h`, new sections in DA_CoverTuning:
  - **Anim:** the 6 low-cover anims, Pose Slot `BaseLayer`, blend in/out, Pose Move Min Speed, Pose Yaw Offset Left/Right, Pose Turn Speed.
  - **Use:** Edge Probe Ahead, Wall Probe Distance, Peek Step Speed.
  - **Player:** Player Cover Radius 700, Run To Cover Distance 300, Approach Timeout 3, Leave Input Dot / Time, Fire Peek Return Delay 0.5, Button Check Interval 0.2.
- `Cover/HVCoverUserComponent.*`, shared by everyone:
  - New "pose mode" (`SetPoseDriven`): plays the pose anims, holds the cover facing, slides along the cover with an edge probe, and steps out and back for high cover. It ticks only while in cover with pose mode on.
  - Leaving cover now restores the stance you had before.
- **New** `Cover/HVPlayerCoverComponent.*`: the COVER button state, the run to cover (path + reserve), stick-to-slide, leaving, and AIM/FIRE peeks.
- `Player/HVPlayerCharacter.*`:
  - `PlayerCoverComponent` subobject.
  - Overrides of `ForwardMovementAction` / `RightMovementAction`: cover gets the stick first.
  - FIRE press/release tell the cover component.
- `UI/HVTouchControlsWidget.*`:
  - `CoverButton` (BindWidgetOptional).
  - Dim opacity and active tint tunables (Hafta|Touch).
  - A BP hook, `OnCoverButtonStateChanged`, and `PressCover()`.
- **New** `Content/Main/Python/setup_player_cover.py`: fills the 6 anims into DA_CoverTuning (empty slots only) and adds `CoverButton` to `WBP_HVTouchControls` (add-only).

## Editor steps
1. Close the editor. Claude builds and runs `setup_player_cover.py` headless.
2. Open the editor. Check `DA_CoverTuning` → Anim shows the 6 anims, and `WBP_HVTouchControls` has COVER above SPRINT (move it if you like).
3. The level needs cover points (Cover Volume → Generate, then save the level).

## Test checklist (PIE, touch HUD on)
- [ ] B1. No cover nearby: COVER is grey, and tapping it does nothing.
- [ ] B2. Look at a crate within 7 m: COVER turns white.
- [ ] B3. Tap it from about 6 m: you **run** there. From about 2 m: you **walk**. Stick during the run: it stops and you walk normally.
- [ ] B4. Arrive at a crate: crouch-cover pose, facing it, COVER turns yellow.
- [ ] B5. **The gun stays in your hand in the cover pose** (pistol and rifle). If the arms drop the gun or go limp, report it (fix: add the ALS layering curves to the 6 anims, already approved).
- [ ] B6. If the body faces the wrong way in the pose (back to the crate, or sideways), set **Pose Yaw Offset Left/Right** (90 / -90 / 180) in DA_CoverTuning and tell me the value.
- [ ] B7. Stick left/right: you slide along the crate with the shuffle anim and stop at its end. Pushing on at the end plays the look-around anim.
- [ ] B8. Stick away from the crate: you leave cover and stand. Enter crouched, then leave: you are still crouched.
- [ ] B9. Hold AIM behind the crate: you stand and aim over it, and can shoot. Release: back into the pose.
- [ ] B10. FIRE without AIM: you pop up, shoot, and duck back about 0.5 s after you let go.
- [ ] B11. Wall corner (high cover): standing pose. AIM steps you out to the open side, and release steps you back.
- [ ] B12. Fists equipped: cover, slide and leave still work (AIM does nothing with fists).
- [ ] B13. Die in cover / restart: no point left red, and no stuck crouch.
- [ ] B14. Cops: their cover fight is unchanged from step 2 (no pose yet).
- [ ] B15. Phone: COVER readable, no hitch when it lights, 30 fps in cover.

## Known limits
- High cover has no wall-hug anims yet (ALS stand). New anims can go into the same tuning slots later (a High set would be added then).
- The run to cover is a straight NavMesh-path follow (no vault over things in the way).
- The AnimGraph authoring tool upgrade (BlueprintTools) is running separately in the BP Tool Upgrade session. This step doesn't need it.
