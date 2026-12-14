# Plan — Arrest bar (make the arrest readable)

**Status:** waiting for approval. No code written yet.

## Why it feels wrong today
- A chasing cop arrests you after only **0.5 s within 1.2 m** (`ArrestHoldTime`, `ArrestRadius`). Then your movement locks and 1.2 s later the "Mission Failed" screen appears.
- Nothing on screen warns you, so it reads as a sudden game over.
- The lathi cop in a fight does the same, but only once your health is ≤ 35 %.

## What changes
**1. A visible arrest bar** at the top-right, under **WANTED**, where you marked it in red.
- Label **"GIRAFTAARI"**, then a red bar that fills while a cop is close enough to arrest you.
- It blinks after 75 %. When full, the label switches to **"GIRAFTAAR!"**, your hands go up, and then the fail screen appears.
- **Hidden** when no cop is trying to arrest you.

**2. Arrest becomes a short struggle you can escape** (GTA "Busted" feel).
- The bar fills over **`ArrestHoldTime` = 2.5 s** while a cop who is allowed to arrest stays within **`ArrestRadius` = 150 cm**:
  - a chasing cop, always
  - a lathi cop in a fight, only when your health is ≤ 35 % (as now)
- Step out of range and it **drains** (`ArrestDrainRate` = 1.5×, so it empties faster than it fills). You can still break free by running, fighting back or bribing.
- Several cops: the bar shows the one **closest to arresting** you.
- Optional cue: a short "Ruk ja!" bark when the bar starts filling (an existing line).

**3. Blueprint-friendly** like the rest of the HUD.
- New named parts in `WBP_HVHUD`: **`ArrestBar`** (Progress Bar) and **`ArrestText`** (Text). A script adds them, without touching your other edits.
- New HUD event **`OnArrestProgress(Fraction, bVisible, bArrested)`**, overridable (call Parent to keep the default).
- Getter `GetArrestProgress()` on the police memory subsystem.

## Settings (`DA_PoliceTuning` → Arrest)
| Setting | Default (was) |
|---|---|
| Arrest Hold Time | 2.5 s (0.5) |
| Arrest Radius | 150 cm (120) |
| Arrest Drain Rate | 1.5 (new) |
| Arrest Label / Arrested Label | "GIRAFTAARI" / "GIRAFTAAR!" (new, draft Hinglish, needs your OK) |
| Arrest Hands Up Time | 1.2 s (was hard-coded) |

## Files
- `Police/HVCopAIController.cpp` (fill and drain instead of a reset, reports its progress)
- `Police/HVPoliceMemorySubsystem.*` (highest progress of all cops)
- `Police/HVPoliceTuning.h`
- `UI/HVHUDWidget.*` (bar, text, event, default C++ layout too)
- `Content/Main/Python/add_arrest_bar.py`
- handover and checklist

Needs a C++ build with the editor closed. Mobile cost: one float per cop at 10 Hz, and the HUD already polls.
