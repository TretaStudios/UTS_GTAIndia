# Test checklist — arrest bar + cover steps 1 & 2 (2026-11-30)

Run in order. Tick each box; write what you saw next to any failure (a screenshot or short video helps most).

## A. Setup (once, in the editor)
- [ ] A1. Open your test level (L_Basti or L_Lane). Build → **Build Paths** (NavMesh).
- [ ] A2. Place Actors → **HV Cover Volume**. Put it over the street and scale the box so its top is above the crates/walls and its bottom below the floor.
- [ ] A3. Details → **Cover Generator** → **Generate Cover** (after the next build). Until then, or if the button is missing, run `Content/Main/Python/generate_cover.py` (Output Log → Python: `py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/generate_cover.py"`). Then **save the level**. **Last Result** shows "N low + M high". Write down N and M: ______
- [ ] A4. Look at the points in the viewport.
  - Yellow arrows sit at crates, carts and wall stubs.
  - Orange arrows sit at wall corners.
  - The arrows point at the obstacle.
  - None are floating, inside a wall, or in the middle of a long wall.
- [ ] A5. Fix any bad point by hand (move, rotate or delete). Press **Clear Generated**: only this volume's points vanish. Generate again.
- [ ] A6. Check that `BP_HVGameMode` → Cover Tuning = `DA_CoverTuning`, and that `DA_PoliceTuning` → Arrest shows 150 / 2.5 / 1.5 / 1.2.

## B. Arrest bar (PIE)
- [ ] B1. Get a takedown chase (strikes or a crime the havaldar sees). Let him reach you. The **ARREST** label and red bar appear top-right under WANTED and fill in about 2.5 s. "Ruk! Ruk ja, saale!" plays once.
- [ ] B2. Run away at half full: the bar empties (faster than it filled) and hides.
- [ ] B3. Let it pass 75 %: the bar and label blink.
- [ ] B4. Let it fill: the label switches to **ARRESTED!**, you can't move, and the fail screen comes after about 1.2 s.
- [ ] B5. Restart from the checkpoint: no bar is left on screen.
- [ ] B6. Lathi fight at full health, standing next to him: no bar. Drop below 35 % health and stay close: the bar fills.
- [ ] B7. A pistol cop never shows the bar.
- [ ] B8. Two cops chasing: the bar follows the closer one.
- [ ] B9. In `WBP_HVHUD`, the bar doesn't overlap the WANTED text. If it does, move `ArrestText` / `ArrestBar`.

## C. Cover step 1 — points and player test (PIE, dev menu → Cover)
- [ ] C1. **Draw cover points** on: posts and arrows near you. Yellow = low, orange = high, cyan lines = peek sides.
- [ ] C2. **Points / held** = the number of points, and held = 0.
- [ ] C3. Face a crate and press **SNAP**: you jump onto the point facing the crate and crouch. The point turns red. "Player cover" shows "(low), ducked".
- [ ] C4. **PEEK**: you stand. PEEK again: you crouch.
- [ ] C5. SNAP at a wall corner: you stay standing, "(high)".
- [ ] C6. **LEAVE**: you stand up, and the point turns yellow/orange again (held 0).
- [ ] C7. Face down a street with cover and press **SEARCH**: one point turns green, and it's in front of an obstacle that faces the way you look. In an empty area it shows "none found".

## D. Cover step 2 — pistol cops (PIE, dev menu → Cover → NPC cover fight)
Start a gunfight (crime level 3, e.g. fire your pistol near a **pistol** cop). Keep Draw cover points on.
- [ ] D1. The pistol cop runs to a cover point (it turns red), gun down while running.
- [ ] D2. Behind low cover he crouches. Behind a wall he stands.
- [ ] D3. He pops up (low) or steps out (high), shoots a few bursts, and ducks again. **Gunmen** shows MoveToCover → Hidden → Peeking.
- [ ] D4. He reloads while ducked (no reload while peeking when his magazine was half empty).
- [ ] D5. You hide behind cover: he does not go searching for about 12 s.
- [ ] D6. Walk round the side of his crate, or run right up to it: he leaves it and runs to another.
- [ ] D7. After about 3 peeks he moves to a different cover point (if one is in range).
- [ ] D8. Three or more pistol cops: **Peek tokens (police)** never goes above 2.
- [ ] D9. Switch off **Pistol cops use cover**: he stands in the open and shoots like before. Switch it back on.
- [ ] D10. Fight in a place with no cover points: he fights like before (no freeze, no running in circles).
- [ ] D11. Kill him while he's in cover: his point is free again (not red), and the tokens drop.
- [ ] D12. Get arrested / die mid-fight → restart: points all free, tokens 0, no cop stuck crouched.
- [ ] D13. Lathi cops behave exactly as before.

## E. Phone (after a new APK)
- [ ] E1. The arrest bar is readable on the phone screen, with no hitch when it appears.
- [ ] E2. A fight with 3 pistol cops in cover: `stat unit` game thread < 20 ms, 30 fps.
- [ ] E3. Cover tab → **Searches per second** stays in single digits during the fight, and deferred stays near 0.
- [ ] E4. Checkpoint restart after an arrest: no crash (this also checks the skin cache fix).

## Report back
Paste which boxes failed, with what you saw. Optional values to tune live: `DA_CoverTuning` (search radius, hide/peek times, tokens) and `DA_PoliceTuning` → Arrest.
