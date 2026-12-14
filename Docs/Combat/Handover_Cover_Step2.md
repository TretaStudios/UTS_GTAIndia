# Handover — Cover step 2: pistol cops fight from cover (2026-11-30)

**Status:** built OK, not play-tested. Plan: `Plan_Cover.md` (step 2 of 5). Needs cover points in the level (step 1's Generate Cover).

## How a pistol cop fights now
1. **MoveToCover:** he finds the best cover point and runs to it with the gun down.
   - The point must protect him from you, sit 3.5–25 m from you (12 m is ideal), be a short run, and he must be able to shoot you from its peek spot.
   - The point is reserved, so no other cop takes it.
2. **Hidden:** he ducks for 1.5–3 s, crouched behind low cover or standing behind a wall. He reloads here when his magazine is below 50 %.
3. **Peeking:** he needs a **peek token**. At most 2 cops are out of cover at once; the others wait ducked.
   - Low cover: he stands up. High cover: he steps out to the open side.
   - He shoots his normal bursts for 2–3.5 s, then ducks.
4. **Moves on:** after 3 peeks he takes a different cover point if there is one.
5. **Flanked:** if you get round the side of his cover, or within ~2.5 m of it, he leaves it and finds a new one.
6. **No usable cover:** he fights the old way (stands and shoots) and looks again every 3 s.
7. **Losing you:** in a cover fight he keeps tracking you for **12 s** without sight (instead of 6) before he goes searching.
8. **Ending the fight:** the fight ending, an arrest, death or a lathi switch all free his cover point and token.

Lathi cops are unchanged.

## Files
- **New** `Cover/HVShooterBrainComponent.*`: the shared gunman cover brain. Gang allies reuse it in step 5.
- **New** `Cover/HVSquadSubsystem.*`: peek tokens per team. Dead holders are dropped automatically.
- `Cover/HVCoverTuning.h`: new **AI** section — Cops Use Cover, Peek Tokens Per Team (2), Hide Time, Peek Time, Peeks Before Move (3), No Cover Retry Time (3), Move To Cover Timeout (8), Cover Lose Sight Time (12), Reload In Cover Below (0.5).
- `Cover/HVCoverTypes.h`: query gets `Exclude` (the point he is leaving).
- `AI/HVNPCAIController.*`: `ShooterBrain` component on every NPC controller, plus gun hooks `ShooterFire` / `ShooterHoldFire` / `ShooterReload` (base does nothing).
- `Police/HVCopAIController.*`: the pistol branch of `TickCombat` runs the brain first. It also has the longer lose-sight in cover, the hooks (bursts = `TryShoot`) and the brain stops (LeaveFight, arrest, unpossess).
- `Cover/HVCoverDevMenu.cpp`: Cover tab → **NPC cover fight**: on/off switch, peek tokens, each gunman's state.

## Test checklist (PIE; gunfight = crime level 3, e.g. shoot near a pistol cop)
- [ ] Draw cover points on. The pistol cop runs to a point (it turns red), crouches behind low cover or stands behind a wall.
- [ ] He pops up / steps out, shoots a few bursts, ducks. "Gunmen" in the dev menu shows MoveToCover → Hidden → Peeking.
- [ ] Hide behind cover yourself: he doesn't give up for ~12 s.
- [ ] Walk round the side of his crate: he leaves it and runs to a new one.
- [ ] 3+ pistol cops: never more than 2 shooting at once (Peek tokens ≤ 2).
- [ ] After ~3 peeks he changes cover if there is another one in range.
- [ ] Turn "Pistol cops use cover" off: the old stand-and-shoot comes back.
- [ ] A level with no cover points: he fights like before.
- [ ] Kill him in cover: the point is free again (not red). Arrest / restart: no stuck tokens.
- [ ] Phone: a fight with 3 pistol cops keeps 30 fps. "Searches per second" stays low (single digits).

## Known limits (later steps)
- No covering fire yet (step 3). No player cover controls yet (step 4). No gang allies yet (step 5).
- His stand-up uses ALS crouch → stand. There is no special "peek" animation, which is fine for blockout.
