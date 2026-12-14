# Test checklist — character hierarchy refactor

Open `L_Lane` (GameMode override None or `BP_HVGameMode`). Tick as you go; note any failure next to it.

## A. Assets open cleanly
- [ ] Project opens, Output Log has no red errors on load.
- [ ] `BP_HVPlayer`, `BP_NPC`, `BP_NPC_Gang/Civ/Action/Action_Police` open, no compile errors.
- [ ] `BP_Bhai` and `BP_Shopkeeper`: Components panel shows **DialogueComponent** and **MarkerPoint**, and **no** `DialogueComponent1`.
- [ ] `BP_Bhai` Class Defaults: Team = Gang, Display Name = Bhai. `BP_Shopkeeper`: Team = Civilian, Display Name = Gupta.
- [ ] `BP_Bhai` > DialogueComponent: Step Dialogue Rows has 3 entries (TalkToBhai / CollectHafta / ReturnToBhai), Prompt = "Baat karo". Same for Gupta (3 entries).

## B. Phase 1 flow (PIE)
- [ ] Walk to Bhai: prompt "Baat karo" shows; Interact starts his line.
- [ ] Objective advances; the mission marker moves to Gupta.
- [ ] Talk to Gupta → choice → he refuses.
- [ ] Prompt is gone while Gupta argues and fights.
- [ ] Punch Gupta: HUD enemy bar shows **Gupta**.
- [ ] Gupta hits you back, then surrenders at ~30% HP and takes no more damage.
- [ ] Surrender line → ₹2000 added.
- [ ] Gupta walks home, faces his original direction, and can be talked to again (idle line).
- [ ] Marker moves back to Bhai; talk to him → pistol given (toast + weapon wheel).

## C. Combat / teams
- [ ] Punch Bhai: bar shows **Bhai**; you and Bhai (both Gang) do not damage each other.
- [ ] Dev menu AI tab: spawn +5 test NPCs; same-team NPCs don't hurt each other.
- [ ] Player dies (let Gupta kill you or use the dev menu kill/damage): ragdoll, then the fail screen; Restart works.

## D. Appearance / NPC look
- [ ] F5 (or SHIRT button) changes the player's shirt colour; still works after toggling ALS debug colours.
- [ ] Spawned `BP_NPC` characters: team shirt tint, weapon pose cycle, throttling counts in the AI tab all work.

## E. Dev menu
- [ ] **AI** tab: counts, throttle toggle, shadow toggle, spawn +1/+5, remove, weapon pose, wander.
- [ ] **Mission** tab: current step, jump to step, post event, add money, surrender button, give pistol, fail.

## F. Optional (phone)
- [ ] 30 fps unchanged with the AI-tab NPC stress test.

**Result:** pass / fail — failures: ______
