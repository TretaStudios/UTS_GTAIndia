# Handover — BlueprintTools live-edit upgrade

## Status
- Compiles clean (no warnings from our files; a full recompile of both .cpp files was checked). Final DLL link needs the editor closed; the DLL already in `Binaries/` contains this code.
- Headless test `Scripts/test_bp_tools.py`: **25 / 25 pass** (scratch BP created and deleted).
- NOT verified headless: undo (Ctrl+Z), live tab redraw, real node overlap (sizes are estimates). Use the checklist below.

## Files changed
| File | Change |
|---|---|
| `Config/DefaultEngine.ini` | `bRemoteExecution=True` (restart editor once) |
| `Source/.../Public/BlueprintEditTools.h` | New: AddReroute, SetNodeComment, WrapInComment, AutoLayout, RefreshGraph. Doc fixes (AddNode specs, RepairBlueprint doc moved) |
| `Source/.../Private/BlueprintEditTools.cpp` | New functions; `cast:` spec; `FToolEdit` (undo transaction + Modify + redraw) on all graph edits |
| `Source/.../Private/BlueprintGraphMetrics.h` (new) | Node size estimate, comment membership, purpose colours |
| `Source/.../Public/BlueprintTextExport.h` | Doc fix (DumpBlueprintSummary) + format note |
| `Source/.../Private/BlueprintTextExport.cpp` | `@x,y`, comment `box` line, `~knot` |
| `Scripts/ue_remote.py`, `bp.py`, `test_bp_tools.py` (new) | CLI, wrapper, headless test |
| `Docs/BlueprintTools/*` | Overview, RemoteExec, API, CommentColours, this file |

## How to use
See `RemoteExec.md` (CLI) and `API.md` (calls + bp.py example).

## Known limits
- AutoLayout: K2 event/function/macro graphs only. AnimGraph / state machines return ERROR.
- Node sizes are **estimates**; boxes and spacing may be slightly tight/loose. Real widget sizes need an open editor.
- Comment membership = geometry (centre inside box); engine stores none.
- Whole-graph layout moves everything: `bp.py layout()` snapshots to `Saved/BlueprintText/_backup/`. Undo also works.
- Backward-wire reroutes only within one lane; wires between lanes are left alone.
- Wires from the same pure node shared across lanes may still cross.
- The export's `N<i>` indices shift after edits: use GUIDs (bp.py does).
- Unconnected pins aren't printed by the export (existing behaviour).
- Remote exec needs the firewall allowed and no multicast-blocking VPN.
- Not run: `ue_remote.py` itself (needs the editor restarted with the new ini). Please run the checklist.

## In-engine test checklist (editor open, restarted after the ini change)
Use `$py = "C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"`.
1. `& $py Plugins\BlueprintTools\Scripts\ue_remote.py ping` → prints the editor/project.
2. `... ue_remote.py exec "print('hi')"` → `hi` appears here and in the Output Log.
3. Create a scratch BP (`/Game/Main/Scratch/BP_ToolTest`), open its EventGraph tab, then add BeginPlay → PrintString through `bp.py` via `ue_remote.py run`. The tab redraws without reopening.
4. Ctrl+Z undoes that tool call in one step.
5. `g.add("cast:/Script/GTAIndia.HVPlayerCharacter")` makes `Cast To HVPlayerCharacter` with an `As HVPlayerCharacter` pin.
6. `g.reroute(...)` splits a wire with a knot.
7. `g.comment([...], "[Debug] x", "Debug")` fits the nodes; colour = purpose (red).
8. `g.layout()`: exec reads left → right, no overlapping nodes, comments re-fit, a backup folder appears in `Saved/BlueprintText/_backup/`.
9. `export_blueprints.py --root /Game/Main` still runs; export shows `@x,y`, comment `box`, `~knot`.
10. Full build (editor closed): 0 new warnings.
Delete the scratch BP afterwards.