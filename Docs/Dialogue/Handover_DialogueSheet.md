# Handover — Master dialogue sheet (2026-12-08)

**Files:** `Docs/Dialogue/Dialogue_Sheet.xlsx` (sheets Lines / Characters / Summary) and `Dialogue_Sheet.csv` (Lines only, UTF-8 BOM).
75 rows: 59 DataTable lines, 4 player choice-button labels (UI only, not voiced), 2 heat-variant raid intros (draft, M9), 5 HUD/toast text rows (not voiced).

## Where the lines live (source of truth = the game)
| File | Contents |
|---|---|
| `Content/Main/Data/Dialogue_Phase1.json` | Bhai, Gupta, player (DT_Dialogue_Phase1) |
| `Content/Main/Data/Barks_Police.json` | Havaldar, cops, witnesses |
| `Content/Main/Data/Dialogue_GangWar.json` | Raid intro (Bhai) |
| `Content/Main/Data/Barks_Gang.json` | Gang allies + Bhai raid barks |
| `Docs/Police/Lines_Draft.md`, `Docs/Mission/Dialogue_Draft.md`, `Docs/Mission/Plan_Phase2_PoliceRaid_GangWar.md`, `HAFTA_POC_PLAN_v4.md` §1 | Drafts, heat-variant intros (not yet in assets) |
| `Source/.../Police/HVPoliceTuning.h` | HUD/toast text (NSLOCTEXT, English) |

## Keeping it in sync
- Sheet was generated from the JSON by a one-off script (scratchpad, not in the repo). When a JSON changes, edit the matching row's **Line** column by hand (key = RowName) or ask Claude to regenerate; English meaning, scene and emotion were written by Claude and aren't in the JSON.
- Set Status to Approved/In-game as lines are approved. Add new speakers to **Characters** (column A must match the Lines Speaker text exactly; line counts and Summary use formulas).
- Voice name in Lines is a static copy of Characters column F; update both if you change a voice.
- Caveat: formulas have no cached values (no recalc tool was available). Excel computes them on open. The CSV has plain values.

## Voices
All voices are **unverified suggestions** from third-party catalogs of the ElevenLabs Hindi library; voice IDs are blank on purpose. Audition in the Voice Library and paste IDs. Use Multilingual v2 for Roman Hinglish (v3 for shouted raid barks); respell mispronounced words or use Devanagari for that line. Spell out ₹ amounts for VO scripts.
