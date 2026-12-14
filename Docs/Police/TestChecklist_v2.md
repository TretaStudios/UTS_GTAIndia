# Test checklist — Police v2 (L_Lane)

Tick each box. Write "FAIL: what happened" next to anything that breaks.
Dev menu (**Home**) → **Police** tab shows: crime level, cops alive, each cop's role / personality / state / BT action / strikes, witness states.
Toggle **Draw sight cones** to see them (havaldar cone is green, guard cone is cyan, red = sees you).

## 0. Setup (once)
- [ ] Open L_Lane → **Build → Build Paths**
- [ ] New actors in the `Gameplay/PoliceV2` folder:
  - [ ] they stand on the floor
  - [ ] move `HV_Guard_Lathi` / `HV_Guard_Pistol` and `HV_SafeSpot_1..3` where you want them
  - [ ] `HV_PoliceZone` sphere covers the chowki
- [ ] `HV_PatrolRoute` spline goes through your `HV_Patrol_1..6` points (select it to see the line)
- [ ] Open `/Game/Main/Blueprint/Police/AI/BT_Cop`:
  - [ ] the tree shows 7 branches under "Cop" with the "HV Cop Sense" service
  - [ ] press **Save** once (this saves the editor graph)
- [ ] Play: no errors in the Output Log, no T-posed cops

## 1. Behavior Tree
- [ ] While playing, open BT_Cop and pick `HV_Havaldar` in the debug dropdown → the active branch lights up and changes with his state
- [ ] Havaldar stands at the chowki until a report, then walks the spline route back and forth
- [ ] Clear `PatrolRoute` on the havaldar → he roams random spots around his post

## 2. Dispatch (point 1)
- [ ] The witness finishes the call and the havaldar is within 25 m of the booth → "Phone aaya hai. Chalo, dekhta hoon…", he runs to the booth and looks around for 3 s
- [ ] Then "Kahan gaya…": he runs to where the witness last saw you and searches there for 8 s, then patrols
- [ ] Spotted while answering the call or investigating (your look still matches) → he **chases** you at once ("Ruk! Ruk ja…"), with no questioning
- [ ] Change your look (match < 0.5) → he searches past you
- [ ] The havaldar is far away (or busy with you) → a **backup havaldar** appears at `HV_PoliceSpawn` and runs to the booth. The Police tab shows "[backup]".
- [ ] Never more than 4 cops alive (Police tab "Cops alive")
- [ ] The backup disappears about 60 s later, once he's off-screen and you're far away

## 3. Chowki guards + crime ladder (point 2 A–C)
- [ ] Guards stand at their posts and look around every few seconds
- [ ] **Level 1:** punch a civilian in a guard's view, outside the zone → mostly "Ae, idhar aa" + questioning, sometimes a takedown, a lazy cop only shouts "Ae! Kya tamasha hai?"
- [ ] **Repeat** within 45 s, or punch **inside the police zone** → level 2: mostly a lathi takedown + arrest
- [ ] **Level 3:** punch a guard → "Arre! Pakdo isko!", every cop within 20 m attacks
- [ ] Only one cop swings at a time; the others wait around you
- [ ] **Pistol guard:** at level 3 "Haath upar!", draws the gun, waits about 1 s, fires 2–4 shot bursts from 6–13 m, reloads
- [ ] While shooting he holds the gun raised in **two hands**, pointed at you (ALS Aiming, like the player holding AIM); while running the gun is lowered; there's only one pistol in his hand
- [ ] The pistol guard doesn't fire while another cop stands in his line of fire
- [ ] Kill the pistol guard → he stops firing at once
- [ ] Lathi cops arrest you in a fight only once your health is below 35 %
- [ ] Lose them for 6 s → search → back to post / patrol
- [ ] Shoot near the chowki out of sight → cops come to look; if they see you while the level is 3+, they fight
- [ ] Police tab **L1 / L2 / L3** buttons trigger the same reactions next to the player

## 4. Witnesses
- [ ] **Caller killed:** kill the runner while he runs or calls (or Police tab *Kill the caller*) → the bar disappears, the other witness who saw it says "Maine bhi dekha! Main police ko bulata hoon!" and runs to the booth
- [ ] If nobody else saw it → no report
- [ ] **Hold + scared run:** reach the runner (within 2 m):
  - [ ] he freezes facing you, "Maaf karo bhai, jaane do mujhe!"
  - [ ] after 2 s: "Nahi bhai, maine kuch nahi dekha!", he sprints to a safe spot, cowers there, then calms down
  - [ ] no report from him
- [ ] Reach the cowering / fleeing bystander → the same freeze 2 s, then "Bachao! Bhaago yahan se!" and a sprint to a safe spot
- [ ] Punch swing near the runner → silenced at once, scared run

## 5. Self-defense
- [ ] Punch a test civilian (`BP_NPC_Civ`) several times:
  - [ ] some fight back with fists
  - [ ] most cower and run to a safe spot
  - [ ] a fighter sometimes breaks and runs (always below 40 % health)
- [ ] Walk 15 m away from a fighter → he stops
- [ ] Gupta (shopkeeper) and Bhai behave exactly as before (no self-defense)

## 6. Regression
- [ ] Phase 1 still works: Bhai → Gupta → fight → hafta → Bhai → pistol
- [ ] The M8 checklist (TestChecklist.md) sections 1, 2, 5 still pass: report, questioning, bribe, strikes, checkpoint
- [ ] Player gun: aiming, fire, reload, recoil unchanged

## 7. Phone (RMX3710)
- [ ] `stat unit` during a level-3 fight (2 guards + havaldar + backup): game thread < 20 ms, **30 fps**
  - Game: ___ ms  GPU: ___ ms  FPS: ___
- [ ] If it's below 30 fps: hide the 8 test `BP_NPC*` and measure again
