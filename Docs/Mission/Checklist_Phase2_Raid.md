# Phase 2 Raid — to-do checklist (Ankush)

Details: `Handover_Phase2_Raid.md`. Tick each box as you go.

## A. Editor setup (L_Basti)
- [ ] Open `L_Basti`. In the Outliner, open the **Raid/Markers** folder.
- [ ] Move any `Raid_Spawn_Police_*` marker that sits inside a wall or roof onto open road.
  - Zone 1 spawns go near the adda, zone 2 near Kirana, zone 3 near the chowki and van.
- [ ] Put `Raid_Van_Interact` beside the van door. If the level has no van mesh, place one near `Raid_Van`.
- [ ] Check that the 3 `HV_ZoneTrigger` boxes (folder **Raid**) span the road; scale them if needed.
- [ ] Move `HV_RaidRestart` to where the player should stand on 3F.
- [ ] Rebuild the NavMesh. Check that the road is green and that cops can't path up to 3F.
- [ ] Save the level.
- [ ] (Optional) Run `verify_raid_encounter.py` and read `Saved/raid_verify.txt`.

## B. Test FIRST — player revive (riskiest)
- [ ] Play, open the dev menu → **Raid** tab, and press **Start**.
- [ ] Let the cops kill you, then press **"Adde se dobara"**.
- [ ] You stand up on 3F with full HP. The camera, movement and gun all work.
- [ ] ❗ If the body stays limp or the capsule floats → stop and report it. Don't test further.

## C. Full run (PIE)
- [ ] 1. Night → objective "Bhai ke paas adde pe jao", with the marker on Bhai (3F). Talk → intro line → the raid starts.
- [ ] 2. The Phase 1 NPCs and the 2nd guard are gone. 1 guard follows you. Bhai follows and shoots, and misses more than you.
- [ ] 3. Cops per zone: 2 / 3 / 4. Never more than 4 alive (Raid tab: alive / queued / down).
- [ ] 4. Cops shoot the player most and Bhai less. The ally goes down and comes back. Bhai doesn't get up on his own.
- [ ] 5. Bhai dies → "BHAI MARA GAYA" → "Adde se dobara" → everyone is back on 3F. Cops reset, it's still night, no level reload.
- [ ] 6. Player dies → same restart. Then in the Raid tab set Restart mode = ZoneStart → you respawn at the zone checkpoint.
- [ ] 7. At the van without Bhai → "Bhai ko saath lao". With Bhai → MISSION PASSED (cops + time) → "KAHANI JAARI HAI..." → Restart = fresh game.
- [ ] 8. Barks show as subtitles and don't overlap.
- [ ] 9. The wanted HUD and crime level don't react to raid kills.

## D. Phone (RMX3710)
- [ ] Package and install. Play to zone 3.
- [ ] Note the `stat unit` numbers (target: 30 fps, game thread < 20 ms). Write them in the handover.
- [ ] Too slow? Set `DA_RaidEncounter` → Max Alive Cops from 4 to 3 and test again.

## E. Finish
- [ ] Report the results (pass / fail, plus notes) to the manager session.
- [ ] When everything passes, commit: `M6: Phase 2 raid gang war working`
