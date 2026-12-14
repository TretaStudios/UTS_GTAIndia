# Test checklist — everything changed on 2026-12-01 (Cover v2 A–D + fixes)

Run in order. Tick each box; next to any failure write what you saw (a short video helps most).
Details per step: `Handover_CoverV2_A_Tracer.md`, `_B_PlayerCover.md`, `_C_AICover.md`, `_D_CoverFire_Gang.md`, `Docs/Police/Handover_BTCop_Broken_2026-12-01.md`.

## 0. Setup (once)
- [ ] 0.1 **Close the editor so Claude can build.** The BT_Cop safety guard is written but not built yet.
- [ ] 0.2 Open the editor and your test level (L_Basti). Cover points exist (Cover Volume → Generate). **Save the level.**
- [ ] 0.3 Assets are set (Claude's scripts did this; just look):
  - `DA_CoverTuning` → Anim has 6 cover anims, and Slide Left = `anim_Slide_L`.
  - `DA_Weapon_Pistol` / `_Cop` / `_Rifle` → Tracer Cascade is set.
  - `BP_HVGameMode` → Cover Tuning = `DA_CoverTuning`, Gang Tuning = `DA_GangTuning`.
  - `WBP_HVTouchControls` has a COVER button above SPRINT.
- [ ] 0.4 **Do not open + save `BT_Cop` in the Behavior Tree editor** (it wipes it). If cops ever freeze again, run `rebuild_cop_tree.py`.
- [ ] 0.5 PIE → the Output Log has **no** "BT_Cop has missing decorator node" warning.

## 1. Cops work again (BT_Cop fix) — test first, everything below needs it
- [ ] 1.1 Fire your pistol near the chowki: "Haath upar!", WANTED, and the pistol guards **take cover and shoot back**.
- [ ] 1.2 Punch the lathi cop: he fights back (lathi + arrest bar).
- [ ] 1.3 Run away: cops chase / search (they don't stay frozen at the chowki).
- [ ] 1.4 Keep shooting at a cop's cover: he still pops up and shoots back (your own shots don't pin him down).

## 2. Bullet tracers (step A)
- [ ] 2.1 Pistol shot at a wall 10 m away: a streak flies from the gun to the wall and vanishes there.
- [ ] 2.2 The streak points along the shot (not sideways). If it is sideways, change Tracer Rotation Offset.
- [ ] 2.3 Shoot at the sky: the streak flies off. Point-blank (< 2 m): no streak.
- [ ] 2.4 Cop shots show streaks too. Rifle on full auto: at most 4 streaks at once.

## 3. Player cover (step B)
- [ ] 3.1 No cover near: COVER is grey and does nothing. Look at a crate within 7 m: COVER turns white.
- [ ] 3.2 Tap COVER: you **run** (far) or **walk** (near) to it. The stick during the run cancels it.
- [ ] 3.3 At a crate: crouch-cover pose, facing it, COVER yellow, **gun still in hand**.
- [ ] 3.4 Stick left/right: you slide along the cover and stop at its end. Pushing on at the end plays the look-around anim.
- [ ] 3.5 Stick away, or COVER again: you leave cover. Crouched before means crouched after.
- [ ] 3.6 Hold AIM: you stand up and aim over it; release: back into the pose. FIRE without AIM: you pop up, shoot, and duck back after about 0.5 s.
- [ ] 3.7 Wall corner: standing; AIM steps you out to the side and back.
- [ ] 3.8 With fists: cover, slide and leave still work.
- [ ] 3.9 New idles (from the `Covered` folder, set 12:49): crouched behind a crate = **Cover_IdleCrouch**; against a wall = **Cover_Idle**. Both work with fists and with a gun (the gun stays in hand). If you prefer the old crouch idles, put `anim_CoverDown_Idle_Left/Right` back in DA_CoverTuning → Anim → Low Idle Left/Right.
- [ ] 3.10 Cops use the same two idles in cover. Some cop slides now use **Running_Slide** (Slide Right).

## 4. Cops in cover like the player (step C)
- [ ] 4.1 A pistol cop picks cover **near you** (within ~15 m), with the crouch-cover pose and the gun held.
- [ ] 4.2 He pops up, shoots, ducks (dev menu → Cover → Gunmen: Hidden → Peeking).
- [ ] 4.3 Sometimes he **slides** into cover, then pops up and shoots at once (set Slide Chance 1.0 to see it every time).
- [ ] 4.4 A slide never goes through a wall. Kill him mid-slide: normal ragdoll.
- [ ] 4.5 Flank him, or move 30 m: he finds new cover near you.

## 5. Covering fire (step D)
- [ ] 5.1 Two or more pistol cops: when one changes cover, another pops out and fires at your cover (dev menu: "Covering fire … covered by …").
- [ ] 5.2 Gang ally covering fire pins cops down (they stay ducked while he fires).

## 6. Gang allies (step D)
- [ ] 6.1 Dev menu → Cover → **SPAWN**: an ally appears behind you and follows (walks near, runs far).
- [ ] 6.2 Calm cops: the ally ignores them. Start a gunfight: the ally draws, takes cover **near you** and shoots the fighting cops.
- [ ] 6.3 Reload, or tap COVER and run: an ally says **"Cover de raha hoon!"** and fires at the cop you face.
- [ ] 6.4 Below 35 % health: you get covering fire (at most every 6 s).
- [ ] 6.5 Stand in his line of fire: he holds fire. Run 20 m away: he leaves the fight and follows.
- [ ] 6.6 All cops dead: he goes back to following.
- [ ] 6.7 (replaced by 8.4) Punching the ally now makes him angry: see section 8.

## 8. Bhai's gang: guards, grudge, Bhai war (step F)
- [ ] 8.1 Bhai's bodyguards stand still at their spots, facing the way they were placed. No pistol out.
- [ ] 8.2 Start a police fight within ~20 m of the guards: they draw, take cover near their post and shoot the cops. You are not their target.
- [ ] 8.3 Cops dead (or gone): the guards holster, walk back to their exact spots and stand still again.
- [ ] 8.4 Punch one guard: only he says **"Haath kaise lagaya be?!"** and hunts you with his pistol. The other guards stay put.
- [ ] 8.5 Stop hitting him and keep away for 20 s (or run 30 m away): he says **"Chal nikal... agli baar nahi chhodunga."** and walks back to his post.
- [ ] 8.6 Shooting a guard does damage (he can die). Punching does damage too.
- [ ] 8.7 Punch a follower ally (SPAWN in the dev menu): he fights you with **fists**, then forgets and follows you again.
- [ ] 8.8 Punch Bhai: **"Bhai pe haath?! Khatam karo isko!"** appears once, and every gang member (guards + allies) hunts you with guns. They do not give up. Bhai takes no damage.
- [ ] 8.9 Die in the Bhai war: the mission fails as normal.
- [ ] 8.10 Gang gunmen don't shoot through each other (a teammate in the line = no shot).
- [ ] 8.11 Gang NPCs hitting each other by accident still do nothing.

## 7. Phone (new APK)
- [ ] 7.1 COVER button readable, no hitch when it lights.
- [ ] 7.2 2 allies + 3 pistol cops fighting: 30 fps, `stat unit` game < 20 ms.
- [ ] 7.3 Dev menu → Cover → Searches per second stays in single digits.

## Report back
Paste the failed box numbers with what you saw. Next after this passes: **E** (civilians calm down and walk home).
