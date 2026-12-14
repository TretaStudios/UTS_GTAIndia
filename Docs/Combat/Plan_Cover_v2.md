# Plan — Cover v2: player + AI cover feel, slide, tracers, civilians (2026-12-01, DRAFT)

Replaces steps 4–5 of `Plan_Cover.md`. Steps 1–2 (points, subsystem, cop brain) stay as they are.
Reference: the user's YouTube short (GTA-style cover: run in, hug, peek, shoot, back).

## What exists (checked)
- Cover anims `Content/Main/Anims/AnimationSequence/Player/Cover/`: **crouch only**, left + right:
  `CoverDown_Idle_L/R`, `CoverDown_Loop_L/R` (shuffle along), `CoverDown_Look_L/R` (peek).
  Missing: high (standing) cover, enter/exit, aim-over-the-top.
- Slide: only `Slide/anim_Slide_L` (one direction).
- Tracer: `Marketplace/Guns/MilitaryWeapDark/FX/P_Pistol_Tracer_01` (+ AR / Shotgun / Sniper). Cascade.
  `UHVGunData` has muzzle + impact FX, no tracer yet.
- Civilians: `AHVNPCAIController` already has self-defence (Cower → Fight or Flee, courage check).
  No "forget and go home" yet.

## Player
1. **COVER button** always on screen. Grey + disabled when no cover point is within `SnapRadius` in front; lit when one is (checked 5×/s, not per frame).
2. Press → the player **walks or runs to the point** (run if > `RunToCoverDistance`, 3 m), not a teleport. Any stick input cancels.
3. **In cover** = an ALS-independent cover state: the overlay (pistol, rifle, fists, any gun) stays as it is; only the body pose changes.
   - Low cover: crouch cover anims (idle / shuffle / look) picked by side (L/R = which end you're facing).
   - High cover: stand against the wall (no anim yet → ALS standing idle, see Q1).
   - Stick left/right along the cover = shuffle (Loop anim), clamped to the cover edge.
4. **AIM** = peek (low: stand over; high: step out at the open side) → normal ALS aiming, shoot with FIRE. Release AIM → back into the cover pose.
5. Works from crouch or stand; leaving cover restores the stance you had before.
6. Stick away from the cover or COVER again = leave.

## Guns
7. **Bullet tracer** on every shot: `TracerCascade` field in `UHVGunData`, spawned muzzle → hit point, pooled, budget like the muzzle flash (max 4 alive). Set `P_Pistol_Tracer_01` on the pistol data asset (script).

## AI (police + gang)
8. Same cover pose system as the player (one `UHVCoverUserComponent` drives the anim for both).
9. Cover search is **centred on the player's fight**: only points within `CombatRadius` of the player (and inside the cop's zone if it has one); never runs to cover outside it.
10. **Slide-and-shoot:** sometimes (chance + cooldown) a gunman running to cover slides the last 2–3 m into it, then peeks straight away. Uses `anim_Slide_L` as a montage.

## Civilians
11. Hit or shot at → random: **flee** or **fight back** (existing courage values). After `ForgetTime` (20 s) without being attacked they calm down and **walk back to where they started**, then resume what they were doing.

## Decisions (user, 2026-12-01)
- High cover: ALS standing idle for now; standing cover anims can drop into the same slots later.
- Anim method: a **Cover state in the AnimBP** (ABP_HVPlayer + ABP_HVNPC via BlueprintTools), driven by C++ variables.
- Slide: **AI only**, `anim_Slide_L` mirrored for the right side. The player doesn't slide.
- Civilians: fists → random flee or fight; gun drawn or shots nearby → always flee. Forget after ~20 s and walk home.

## Build steps (each = build + checklist + your pass)
- **A. Tracer** (small, standalone).
- **B. Cover pose anim** (component state → AnimBP) + COVER button + walk/run to cover + peek/shoot. Player.
- **C. AI uses the same pose**, player-centred search, slide-and-shoot.
- **D. Covering fire between cops** (old step 3) + gang allies (old step 5) — unchanged plan.
- **E. Civilians forget and go home.**
- **F. Bhai's gang: guards, grudge, "touch Bhai and you die"** (rewritten 2026-12-01 after the user's answers; DA_GangTuning already exists from D).
  - **Three gang roles**, a new `GangRole` on the NPC (`None / Follower / Guard / Boss`), all run by `AHVGangAIController`:
    - **Boss** = Bhai (`BP_MoneyBhai`).
    - **Guard** = Bhai's bodyguards (`BP_NPC_Gang` → `BP_NPC6/7/8_Bodyguard`).
    - **Follower** = `BP_Gang_Ally` (step D, unchanged).
  - **Guards by default** stand still at their post (where they were placed, facing the same way). They are **Bhai's men, not yours**:
    - When a police fight (Chase or Combat) comes within `GuardEngageRange` (20 m) of their post, they draw pistols and take the cops down, using the cover brain with cover near **their post**.
    - When it's over, they walk back to their post and stand still.
  - **You hit a gang member** (punch or shot):
    - **Only that member** hunts you, **always with his pistol** (the cover brain, target = you). He barks `Gang_Grudge`.
    - He forgets you after `GrudgeForgetTime` (20 s) with no new hit, or when you're beyond `GrudgeBreakDistance` (30 m).
    - Then a guard walks back to his post near Bhai and stands still; a follower (`BP_Gang_Ally`) goes back to following you.
    - A follower who is angry with you fights with **fists**, not his gun (user's pick for allies). `bFollowerGrudgeUsesFists` can switch it.
  - **You hit Bhai:**
    - **Every gang member** (guards and followers) hunts you to kill, with guns, and barks `Gang_BhaiAttacked`. They don't forget (`BhaiWarForgetTime` 0 = never).
    - Your death fails the mission (already the case: player death → FailMission).
    - Bhai himself takes no damage by default (`bBossInvulnerable`, a story NPC), but the hit still counts.
  - **Friendly fire:** only the **player** is punished.
    - Your hits on gang members now do damage and start the grudge: a health-component exception for player damage on Gang NPCs.
    - NPC-on-NPC hits inside a team stay harmless and ignored, as today.
    - Gang gunmen also hold fire when a teammate is in the line (not only you).
  - **Lines (Hinglish DRAFTS, need your OK before they go in `Barks_Gang.json`):**
    - `Gang_Grudge`: "Haath kaise lagaya be?!" ("How dare you lay a hand on me?!")
    - `Gang_BhaiAttacked`: "Bhai pe haath?! Khatam karo isko!" ("You touched Bhai?! Finish him!")
    - `Gang_Forget`: "Chal nikal... agli baar nahi chhodunga." ("Get lost... next time I won't let you go.")
  - **Assets (script):**
    - `BP_NPC_Gang` → AI controller = `HVGangAIController`, GangRole = Guard.
    - `BP_MoneyBhai` → GangRole = Boss (his own story controller and dialogue stay).
    - `BP_Gang_Ally` → GangRole = Follower.
    - New tunables in DA_GangTuning → **Guard** / **Grudge**.
