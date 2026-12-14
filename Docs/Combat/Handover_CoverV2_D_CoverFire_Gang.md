# Handover — Cover v2 step D: covering fire + gang allies (2026-12-01)

**Status:** built OK. `setup_gang_allies.py` ran headless (all assets below were created and saved). Not play-tested.
Plan: `Plan_Cover_v2.md` step D (= old Plan_Cover steps 3 + 5).

## Covering fire (both teams)
- **A gunman who leaves his cover for new cover** posts a covering-fire order. One teammate in cover claims it, pops out and fires at the enemy until the mover arrives (max 4 s).
  - This fire is aimed at where the enemy is, even without a clear sight, so bullets hit his cover, with 2.5× spread.
  - At most one order per team at a time, and it doesn't use a peek token.
- **Suppression:** every shot reports its line. An enemy NPC in cover within 2 m of it is suppressed for 1.5 s: he stays ducked, and a peeking one ducks after at least 0.6 s out. The player is not affected.
- Tuning: DA_CoverTuning → **CoverFire** (Covering Fire on/off, Max Duration, Spread Scale, Suppress Radius, Suppress Time, Min Peek Before Duck).

## Gang allies (`BP_Gang_Ally`, `AHVGangAIController`)
- **Follow:** walks after you beyond 3.5 m and runs beyond 8 m.
- **Fight:** only cops who are **fighting** (Chase or Combat) within 25 m. Calm cops (patrol, questioning, bribed) are left alone.
  - Cover is searched **around you** (9 m), so allies stay at your side, using the same cover brain, pose and slide as the cops.
  - No cover: he shoots from the open, at 6–15 m from his target.
  - He never shoots through you.
- **Covering fire for you:** when you **start a reload**, **tap COVER and run**, or are **below 35 % health** (at most every 6 s), an ally in cover pops out, says **"Cover de raha hoon!"** and fires at the fighting cop nearest your screen centre for 3 s.
- **Leash:** more than 18 m from you, he drops the fight and comes back.
- A hit from a cop makes that cop his target. No civilian self-defence.
- **Damage:** his pistol is `DA_Weapon_Pistol_Gang`, at half damage (12.5), so allies help and you get the kills.
- Tuning: **DA_GangTuning** (Follow, Combat, CoverFire, Lines, Dev → Ally Class). It's set on BP_HVGameMode → Gang Tuning.

## Files
- New: `Gangwar/HVGangTuning.*`, `Gangwar/HVGangAIController.*`.
- `Cover/HVSquadSubsystem.*`: covering-fire orders (Request / End / Claim / Release / Describe).
- `Cover/HVCoverSubsystem.*`: `ReportShot` (suppression, pure math over held points), the query search centre, and the held-points list.
- `Cover/HVCoverTypes.h`: query `bUseSearchCentre` / `SearchCentre` / `SearchCentreRadius`.
- `Cover/HVCoverTuning.h`: CoverFire section.
- `Cover/HVCoverUserComponent.*`: `MarkSuppressed` / `IsSuppressed`.
- `Cover/HVShooterBrainComponent.*`: a new state **CoverFire** (appended at the end of the enum), a request on reposition, an end on arrival, suppression stays down, and `SetSearchAnchor`.
- `AI/HVNPCAIController.h`: the `ShooterSuppress` hook.
- `AI/HVNPCCharacter.*`: `ExtraSpreadScale` (runtime).
- `Police/HVCopAIController.*`: `ShooterSuppress`, and `TryShoot(Now, bIgnoreSight)`.
- `Combat/HVWeaponBase.cpp`: every shot calls `ReportShot`.
- `Core/HVGameMode.h`: `GangTuning`.
- `Cover/HVCoverDevMenu.cpp`: the Cover tab gets a **Covering fire + gang allies** section: orders, ally states, and a **SPAWN** ally button.
- Assets (script): `DT_Barks_Gang` (row `Gang_CoverFire`, from `Content/Main/Data/Barks_Gang.json`), `DA_GangTuning`, `DA_Weapon_Pistol_Gang`, `BP_Gang_Ally`.

## Test checklist (PIE; dev menu → Cover; Draw cover points on)
**Covering fire between cops**
- [ ] D1. Two or more pistol cops in cover. When one changes cover, another pops out and fires at your cover. Dev menu "Covering fire" shows "BP_Cop… covered by BP_Cop…".
- [ ] D2. Hide behind cover: the covering cop's shots land on your cover (wide), not perfectly on you.
- [ ] D3. Shoot near a ducked cop (into his crate): he stays down longer. Shoot past a peeking cop: he ducks.

**Gang allies** (SPAWN 1–2 allies with the dev menu, or place BP_Gang_Ally in the level)
- [ ] D4. An ally follows you: walks when close, runs when far, stops near you.
- [ ] D5. Start a gunfight with cops: the ally draws, takes cover **near you** and shoots the cops (Gang allies: Fight → BP_Cop…).
- [ ] D6. Calm cops (patrol / chowki): the ally does not shoot them.
- [ ] D7. Reload, or tap COVER and run: one ally pops out, says **"Cover de raha hoon!"** and fires at the cop you face. Covering fire shows "BP_HVPlayer… covered by BP_Gang_Ally…".
- [ ] D8. Low health (below 35 %): you get covering fire (at most every 6 s).
- [ ] D9. The ally never shoots through you (stand in his line: he holds fire).
- [ ] D10. Run 20 m away mid-fight: the ally leaves cover and follows.
- [ ] D11. The ally's shots suppress cops in cover (they stay down while he fires).
- [ ] D12. Kill all cops: the ally goes back to following.
- [ ] D13. Phone: 2 allies + 3 pistol cops at 30 fps, and searches per second stays in single digits.

## Fix after first test (2026-12-01): "cops don't attack me after I attack them"
- The log showed the cops DID enter Combat. But your own shots suppressed them (step D), so while you kept firing they stayed ducked and never shot back.
- Now: **Player Shots Suppress = off** (default). Only NPC covering fire pins enemies down. A suppressed NPC also pops out again after **Max Suppressed Time** (3 s) at most.
- Needs a build (header change).
- Gang members not fighting back when you hit them is expected for now: you are on the same team (no friendly fire). That is **step F** (personal grudge).

## Known limits (not in this step)
- **Cops still only target you, not allies.** Plan §6.6 says cops shoot allies when closer. That needs cop target selection; say if you want it next.
- Allies don't go down and revive yet (plan §6.2). Fists/grudge on a gang member is step F.
- Hinglish speaker name "Bhai ka aadmi" is a draft. Change it in `Barks_Gang.json`, then re-run the script.
