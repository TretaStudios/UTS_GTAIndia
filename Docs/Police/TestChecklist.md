# Test checklist — Phase 1b "Heat" (L_Lane)

Tick each box. Write "FAIL: what happened" next to anything that breaks.
Dev menu (**Home**) → **Police** tab shows: report, profile, match ratio, wanted state, cop state + strikes, witness states, saved checkpoint.

## 0. Setup (once)
- [ ] Open L_Lane → **Build → Build Paths**
- [ ] Witnesses, booth, cop, patrol points and checkpoints stand on the floor, not inside props
- [ ] Play: no errors in the Output Log, no T-posed characters

## 1. Witnesses + report
- [ ] **No report:** walk around without fighting → the cop stays at the chowki, no wanted block
- [ ] **Saw it:** punch Gupta → nearest witness shouts "Arre! Gupta ji ko maar raha hai!", crouches 1 s, runs to the PCO booth
- [ ] **Other witness:** "Bachao! Koi bachao!", crouches, then walks away
- [ ] **Call bar:** an orange bar fills over the caller's head for 5 s
- [ ] **Report:** toast "Kisi ne police ko khabar kar di!" + top-right "WANTED", grey eye, "Police ko pata hai: …"
- [ ] **Close (< 8 m):** description = shirt + headgear + face
- [ ] **Mid (8–15 m):** shirt + headgear (or dev menu *Force report: mid*)
- [ ] **Far (15–25 m):** shirt only (or *Force report: far*)
- [ ] **Caught:** reach the runner before the bar fills → "Nahi bhai, maine kuch nahi dekha!", toast "Gawah chup ho gaya.", no report
- [ ] **Scared:** swing a punch within 3 m of the runner (even a miss) → "Maaf karo bhai…", no report
- [ ] **Gunshot:** fire the pistol near a witness who can't see you → sometimes "Goli chali! Bhaago!"

## 2. Havaldar
- [ ] **Leaves the chowki** after the report: "Phone aaya hai…", walks the 4 patrol points back and forth
- [ ] **Suspicious:** he sees you matching → yellow eye, "Ae, idhar aa!", walks up to you
- [ ] **Questioning:** dialogue with *Paise de do (₹500)* / *Kuch nahi kiya, saab*
- [ ] **Bribe:** ₹500 goes, "Aaj maine kuch nahi dekha. Nikal.", he ignores you for 60 s
- [ ] **No money (< ₹500):** "Jeb khaali hai? Toh seedha khada reh!"
- [ ] **Deny + walk away calmly:** "Chal, jaa. Dobara dikha toh andar." (strike 1), he walks off
- [ ] **Disguise:** change every known trait (F5/F6/F7, match ratio < 0.5) → he walks past you

## 3. Warning strikes
- [ ] **Spotted again** after 15 s → strike 2: about 1 time in 3 a takedown, otherwise "Phir se tu? Aakhri baar…" and he is more alert
- [ ] **Strike 3** → always a takedown: "Bahut ho gaya. Ab toh tu gaya!", red eye
- [ ] **Ignored call:** sprint off after "Ae, idhar aa!" → "Ae! Sunai nahi deta kya?" + a strike
- [ ] **Ran while watched:** sprint during the 5 s after questioning → a strike
- [ ] **Crime in front of him:** punch someone he can see → "Police! Ruk wahin!" + a strike (he files the report himself)
- [ ] **Shot heard:** fire out of his sight within 30 m → sometimes he goes to look

## 4. Takedown, search, arrest
- [ ] He runs at you and swings (about 8 damage per hit)
- [ ] **Search:** break line of sight for 6 s → blinking red eye, "Kahan gaya…", goes to the last-seen spot, turns around for 8 s, "Bhaag gaya…", patrols again
- [ ] **Arrest:** he gets within 120 cm → "Chal, thane chal!", you can't move, **"Giraftaar!"** screen

## 5. Checkpoint save
- [ ] After the hafta, Police tab → *Saved checkpoint* = `AfterHafta` (only once the witness call has ended)
- [ ] Arrest or death → button "Checkpoint se shuru karo" → respawn outside the shop with your money, Gupta already paid, the same wanted text
- [ ] After the pistol → `AfterPistol`; restart keeps the pistol
- [ ] Strikes reset to 0 after a respawn
- [ ] Death **before** the hafta → full restart from step 1
- [ ] Stop PIE, press Play again → clean start from step 1
- [ ] Dev menu *Clear save + restart* → clean start
- [ ] **Packaged build:** quit after AfterHafta, relaunch → continues from the checkpoint

## 6. Widgets
- [ ] Health bar top-left, green, padded; turns from full to empty when you're hit
- [ ] Enemy bar still top-centre during fights
- [ ] Touch controls all work: move, look, jump, crouch, sprint, aim, punch, TALK, gun buttons, WEAPON
- [ ] Bhai / Gupta dialogue unchanged: tap to advance, choices
- [ ] Barks show as a small line and never block touches or movement
- [ ] Weapon wheel, end screen and dev menu open and close normally
- [ ] **WBP child of `HVHUDWidget`** set as `HUDClass` on `BP_HVPlayerController`: change `HealthBarColor` / `HealthBarPadding` → it applies
- [ ] Designer layout with a `HealthBar` (Progress Bar) and `MoneyText` (Text) → both update; leaving out other slots doesn't crash
- [ ] Override `OnHealthChanged` / `OnWantedStateChanged` with a Print String → it fires
- [ ] Set an image in `EyeBrush` on a WBP child of `HVWantedWidget` (`WantedWidgetClass`) → your eye art shows

## 7. Phone (RMX3710)
- [ ] `stat unit` during the fight + call + takedown chase: game thread < 20 ms, **30 fps**
  - Game: ___ ms  GPU: ___ ms  FPS: ___
- [ ] If it's below 30 fps: hide the 8 test `BP_NPC*` and measure again
