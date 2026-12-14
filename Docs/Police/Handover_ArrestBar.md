# Handover — Arrest bar (2026-11-30)

**Status:** built OK. `add_arrest_bar.py` ran headless: `ArrestText` + `ArrestBar` added to `WBP_HVHUD`, compiled and saved. Not play-tested. Plan: `Plan_ArrestBar.md` (approved).

## What changed
- **Arrest is a short struggle.** A cop allowed to arrest you fills the bar while within `ArrestRadius`. Out of range it drains `ArrestDrainRate`× faster. Full bar → hands up (`ArrestHandsUpTime`) → fail screen.
  - Chasing cop: always allowed. Lathi cop in a fight: only when your health ≤ `ArrestHealthFraction` (35 %). Pistol cop: never.
  - When the bar starts filling from empty he barks the existing `Cop_Chase` line ("Ruk! Ruk ja, saale!").
- **HUD:** label + red bar top-right under WANTED. Several cops → the one closest to cuffing you. Blinks after 75 %. Label switches to the "arrested" text when full. Hidden otherwise. The bar eases smoothly (cops update at 10 Hz).

## Files
- `Police/HVPoliceTuning.h`: new category **Arrest** — Arrest Radius 150 (was 120), Arrest Hold Time 2.5 (was 0.5), Arrest Drain Rate 1.5, Arrest Hands Up Time 1.2, Arrest Label "ARREST", Arrested Label "ARRESTED!".
- `Police/HVCopAIController.*`: `UpdateArrestHold()` (fill/drain), `GetArrestProgress()` (BlueprintPure), hands-up timer from tuning.
- `Police/HVPoliceMemorySubsystem.*`: `GetArrestProgress(bool& bArrested)` (BlueprintPure).
- `UI/HVHUDWidget.*`: `ArrestBar` / `ArrestText` (BindWidgetOptional), event **`OnArrestProgress(Fraction, bVisible, bArrested)`** (override; call Parent to keep the default), tunables under **Hafta|UI|Arrest** (offset, gap, size, colour, blink from / rate). The C++ default layout has them too.
- `Content/Main/Python/add_arrest_bar.py`: adds `ArrestText` + `ArrestBar` to `WBP_HVHUD` (only adds; skips names that exist).

## Labels
C++ defaults are English (rule 7). For Hinglish, set **DA_PoliceTuning → Arrest → Arrest Label / Arrested Label** (drafts: "GIRAFTAARI" / "GIRAFTAAR!", waiting for your OK).

## Editor steps (after the build)
1. (Done) `add_arrest_bar.py` already ran.
2. Open `WBP_HVHUD` and move `ArrestText` / `ArrestBar` if they overlap your wanted block.
3. If `DA_PoliceTuning` had Arrest Radius / Hold Time changed by hand earlier, it keeps those values: check them.

## Test checklist
- [ ] Get chased; let the cop reach you: the bar appears and fills over ~2.5 s, "Ruk ja" plays once.
- [ ] Run away at half: the bar drains (faster than it filled) and hides at empty.
- [ ] Above 75 % the bar and label blink.
- [ ] Full: label switches, hands up 1.2 s, then the fail screen. Restart: no bar left over.
- [ ] Lathi fight at full health: no bar. Below 35 % health and close: the bar fills.
- [ ] Pistol cop never shows the bar.
- [ ] Two cops: the bar follows the closer one.
- [ ] Phone: bar readable, no hitch.
