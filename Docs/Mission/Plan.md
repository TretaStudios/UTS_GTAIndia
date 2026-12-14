# Mission — Phase 1 flow (M7-lite, done before M2–M6 by user choice, 2026-11-25)

Read with: `Architecture.md` (classes), `Dialogue_Draft.md` (approved lines). Plan v4 §1, §6.2, §6.8, §6.9 are the background.

## Decisions (user, 2026-11-25)
- Scope: Phase 1 flow = mission subsystem + interaction + dialogue + Bhai + shopkeeper + money/objective HUD. Phase 2 steps are **stubs**.
- Fight: **stub fight**. A real `UHVHealthComponent` (built to §6.2 so M2 reuses it) + a placeholder punch (no anims). Gupta surrenders at ≤ 30 % HP.
- Steps are **data-driven** (Data Asset). C++ runs them.
- Test map: **L_Lane** (PlayArea is the user's; don't touch it).
- Dialogue: **approved as drafted**.
- Goons: **cut** for now (Gupta alone; his line still calls them).
- Pistol reward: **flag only** (`bHasPistol` + ALS `PistolOneHanded` overlay + HUD toast). M3 hooks the real weapon.

## Flow
`TalkToBhai` → (Mission_AcceptHafta) → `CollectHafta` → talk to Gupta → choice → Shop_Refused → stub fight → surrender line → Hafta_Collected (+₹2000) → `ReturnToBhai` → Mission_HaftaComplete (pistol flag) → `WaitForNight` (Phase 2 stub) … `GangWar` / `Complete` stubs. `Failed` if the player dies → "Restart" → reload level.

## Risks + how we handle them
| Risk | Handling |
|---|---|
| Re-running `setup_touch_controls.py` could wipe the user's WBP_HVTouchControls layout tweaks | Add **Interact** + **Punch** buttons with a new **add-only** script (skips widgets that exist). Never regenerate the whole WBP. |
| Header changes need the editor closed; BP Tool Upgrade session may also want Build.bat | Worker checks `UnrealEditor.exe` is closed and no other Build.bat runs before building. |
| `₹` + Hinglish in JSON → mojibake | JSON saved UTF-8 (no BOM issues: test the import), `FText` from DataTable. No Hindi in C++ (rule 7). |
| Stub health/punch becomes throwaway | Health component is the real §6.2 one (team, regen, OnDied, no friendly fire). Only the punch is a stub, isolated in one function M2 replaces. |
| Dialogue + movement input at the same time | While a dialogue is open: player movement/look input ignored, touch HUD hides move buttons, tap/click advances. |
| Interaction on touch | Contextual Interact button shows only when a target is in range (plan §6.4). |
| NPC perf (BP_NPC is ALS-based) | Only 2 NPCs here (Bhai, Gupta). Same throttling as now. |
| L_Lane edits clash with user | Mission actors tagged `HVMission`, placed by a re-runnable script that only touches that tag. |
| Fail/restart flow | Minimal: player death → `Failed` → C++ end card with Restart (reload level). Checkpoint after hafta = later (M9). |

## Out of scope (later modules)
Real fist combo/anims/hit-stop (M2), pistol (M3), goons + melee AI (M5), witnesses/police/tea stall (M8), checkpoint, night switch, Phase 2 (M6/M9).
