# BP Tool Upgrade — plan

## Context
- Goal: Claude reads + edits BPs **live** in the open editor, cleanly (reroutes, layout, colour-coded comments).
- Today `Plugins/BlueprintTools` already has: text export, AddNode (many specs), LinkNodes, MoveNode, AddComment, ListNodes, widget designer edits.
- Gaps: no remote exec, no reroute helper, no cast spec, no auto-layout, no comment-wrap, no undo, export lacks positions.

## Decisions (user)
- Extend BlueprintTools (no new plugin).
- Auto-layout = **whole graph** every time.
- Comments coloured by purpose.
- Edit open BPs live + refresh tab, undoable.

## Work
### 1. Python Remote Execution
- `Config/DefaultEngine.ini` → `[/Script/PythonScriptPlugin.PythonScriptPluginSettings] bRemoteExecution=True` (localhost only, default multicast 239.0.0.1).
- `Plugins/BlueprintTools/Scripts/ue_remote.py`: thin CLI over engine's `Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python/remote_execution.py` (imported from engine path, not copied).
  - `ue_remote.py run <file.py> [args]` / `ue_remote.py exec "<code>"` / `ping`. Prints result + errors, exit code ≠0 on failure.
  - Fallback message if no editor found → use headless commandlet.

### 2. New C++ in `BlueprintEditTools` (Public/BlueprintEditTools.h + Private .cpp)
- `AddReroute(bp, graph, FromRef, FromPin, ToRef, ToPin, X?, Y?)` → K2Node_Knot spliced into a link. Auto-placed mid-wire if no X/Y.
- AddNode spec `cast:/Script/Mod.Class` or `cast:/Game/..BP_C` → K2Node_DynamicCast with TargetType set.
- `SetNodeComment(ref, text, bShowBubble)` → per-node bubble.
- `WrapInComment(bp, graph, NodeRefs[], Text, Purpose, Padding)` → fits box around nodes. Purpose→colour: Input=green, Logic=blue, Tuning=orange, Debug=red, Data=purple, Misc=grey.
- `AutoLayout(bp, graph)` → whole-graph layered layout:
  - exec flow left→right from each event; pure nodes placed left of the node they feed; columns ~350 px, rows ~200 px; events stacked vertically with gaps.
  - comment boxes re-fit to their member nodes after layout.
  - long backward / crossing data wires → auto reroute knots.
- `RefreshGraph(bp)` → notify graph changed so an open tab redraws.
- All graph edits: `FScopedTransaction` + `Modify()` → Ctrl+Z works. (Fixes existing AddNode/Link/Move/AddComment too.)
- Fix header doc gaps (override/parent/boundevent specs, misplaced comments).

### 3. Export upgrade (`BlueprintTextExport.cpp`)
- Add `@x,y` per node, comment boxes with size + colour + member nodes, reroutes shown as `~knot`.
- Keep old format otherwise (scripts depend on it).

### 4. Python helper lib `Plugins/BlueprintTools/Scripts/bp.py`
- Friendly wrapper: `g = bp.graph("/Game/..BP_X", "EventGraph")`, `n = g.add("call:..")`, `g.link(a,"Then",b)`, `g.reroute(...)`, `g.comment([a,b],"[Input] jump", "Input")`, `g.layout()`, `g.save()`.
- Uses GUIDs only (N-index shifts after edits).
- Always: snapshot export to `Saved/BlueprintText/_backup/<bp>_<time>/` before AutoLayout (whole-graph layout is destructive to manual layout).

### 5. Docs
- `Docs/BlueprintTools/` : `Overview.md`, `RemoteExec.md`, `API.md`, `CommentColours.md`, `Handover_BPToolUpgrade.md`.

## Risks
- **Whole-graph layout** moves your hand layout. Mitigation: undo transaction + text backup. Option to skip via flag.
- Layout quality on huge graphs (ALS AnimBP/EventGraph): v1 targets K2 event/function graphs; **AnimGraph/state machines excluded** from AutoLayout.
- Remote exec: Windows firewall prompt on first run; multicast may be blocked by VPN. Fallback = commandlet.
- Header changes → editor must be **closed** for full build (no Live Coding).
- Live edits on open tab may show stale pins until refresh; RefreshGraph covers it, else reopen tab.
- `class:` short-name lookup ambiguity stays; cast spec uses full path.
- No touching ALS plugin, `Content/Marketplace`, or WhisperingWalls copy.

## Execution
- Worker: Sonnet sub-session (Ponytail skill if installed).
- Test bed: duplicate a scratch BP `/Game/Main/Scratch/BP_ToolTest` → deleted after.

## Verification (in-engine checklist)
1. Editor open → `python ue_remote.py ping` returns editor info.
2. `exec "print('hi')"` shows in Output Log.
3. Scratch BP open in tab: add BeginPlay→PrintString live, tab redraws without reopen.
4. Ctrl+Z undoes it.
5. Cast spec creates `Cast To BP_HVPlayer` with correct output pin.
6. AddReroute splits a wire with a knot.
7. WrapInComment box fits nodes, colour = purpose.
8. AutoLayout: exec reads left→right, no overlapping nodes, comments re-fit; backup folder created.
9. Export shows positions + comments; `export_blueprints.py` still runs.
10. Full build: 0 new warnings.
