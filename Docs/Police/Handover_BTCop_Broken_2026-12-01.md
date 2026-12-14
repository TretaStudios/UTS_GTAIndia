# Fix — all cops stood still in Combat (2026-12-01)

**Symptom (video 2026-12-01 11-30-20):**
- The cop says "Haath upar! Warna goli maar dunga!" and the HUD shows WANTED.
- Then every cop just stands at the chowki. Nobody shoots, chases or takes cover.

**Cause:**
- `BT_Cop.uasset` was saved again at 10:50 today and had lost every **task** and **decorator**: only the Sense service was left.
- So the cop's state changed (the log shows Combat), but no branch ran any action.
- Since then the log shows `BT_Cop has missing decorator node!` on every PIE.
- How it happens: BT_Cop is built by code and has **no editor graph**. If it is opened in the Behavior Tree editor and saved (or caught by a Save All while open), the editor rebuilds it from that empty graph.
- It is not from the cover code (steps C/D). Those only run inside the Fight branch, which was gone.

**Fixed:**
1. `BT_Cop` rebuilt with `Content/Main/Python/rebuild_cop_tree.py` (ran in the open editor at 11:39). It has 7 branches again, and the asset contains HVCopAction tasks + HVCopMode decorators.
2. **Guard (needs a build):** if `BT_Cop` is ever broken again, each cop logs a warning and runs the built-in copy of the same tree instead of freezing. Files: `HVCopBehaviorTree.*` (`IsCopTreeValid`), `HVCopAIController.cpp` (`OnPossess`).

**It happened again at 11:46.** BT_Cop was opened in the BT editor at 11:42 and saved on close. It was rebuilt again at 11:47 (valid: True), and the guard is now **built**: even a wiped BT_Cop no longer freezes cops (Output Log warning "using the built-in tree").

**Rule:** don't open + save `BT_Cop` in the BT editor. To change it, change `BuildCopTree` in C++ and run `rebuild_cop_tree.py`.

**Test:** restart PIE. There is no "missing decorator node" warning. Shoot near a pistol guard: he takes cover and shoots back, and the lathi cop charges.
