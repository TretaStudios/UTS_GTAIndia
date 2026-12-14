# BlueprintTools API (Python)

`unreal.BlueprintEditTools.<snake_case>` (C++ `UBlueprintEditTools`) — or the wrapper `bp.py`.
All return text; a line starting `ERROR` = nothing changed. Creating calls return `OK <guid>`.
Node ref = `N<i>` (index in the export; **shifts** after edits) **or the GUID** (stable — use this).
Pin `""` = the node's exec pin. Pins match by name or display name, ignoring spaces/case.
Every graph edit is **one undo step** and redraws an open tab.

## New in this upgrade
| C++ / Python | Does |
|---|---|
| `AddReroute(bp, graph, fromRef, fromPin, toRef, toPin, X=0, Y=0, bAutoPlace=true)` | Splices a `K2Node_Knot` (`InputPin`/`OutputPin`) into the wire; auto-placed mid-wire. Returns `OK <guid>` of the knot. |
| `AddNode(..., "cast:<class path>")` | `Cast To <Class>`. `cast:/Script/GTAIndia.HVPlayerCharacter`, `cast:/Game/X/BP_Y.BP_Y_C`, or bare `/Game/X/BP_Y`. |
| `SetNodeComment(bp, graph, ref, text, bShowBubble=true)` | Node comment bubble (empty text clears). |
| `WrapInComment(bp, graph, refs[], text, purpose, padding=40)` | Box around nodes, colour by purpose (see `CommentColours.md`). Returns box GUID. |
| `AutoLayout(bp, graph)` | Whole-graph layered layout (below). One undo step. |
| `RefreshGraph(bp)` | Redraw every graph tab if the editor is open. |

### AutoLayout rules
- **Event / function / macro graphs only.** AnimGraph + state machines → `ERROR` (they use `UAnimationGraphSchema` subclasses).
- One **lane** per entry node (impure node without a linked exec input), ordered by current Y.
- Exec flow **left → right**; first exec child stays on the row, other branches go below.
- **Pure nodes** (no exec pin) are stacked **left of the node they feed**, right-aligned to it.
- Column width = widest node + room for pure nodes; gaps: columns 120, rows 50, lanes 120; grid snap 16.
- **Backward wires** (target left of source, same lane) get 2 reroutes in a gutter under the lane (tagged `hv_auto_reroute`; a re-run removes and redoes them).
- **Comment boxes** are re-fitted around the nodes they covered before the layout (+40 padding).
- Unconnected nodes → "orphan shelf" under the last lane.
- Node sizes are **estimates** (no Slate widget headless), so spacing can be slightly tight or loose. Comment padding is generous on purpose.
- It moves **every** node: `bp.py` snapshots an export first. Undo with Ctrl+Z.

## Existing (kept)
`AddNode` (specs: `call` `message` `get` `set` `event` `input` `inputvalue` `bind` `boundevent` `override` `parent` `switch` `array` `macro` `class`),
`LinkNodes`, `UnlinkNodes`, `SetDefault`, `MoveNode`, `ResizeNode`, `RemoveNode`, `AddComment`, `ListNodes`, `FocusNode`, `ViewGraph`,
and the title-based fixers (`BypassNode`, `InsertDoOnceAfter`, `GuardWithIsValid`, `InsertCallAfter`, ...), `CompileAndSave`, `CompileReport`, `RepairBlueprint`,
`CreateBlueprint`, `ReparentBlueprint`, component/interface/variable helpers. (Now all graph edits are undoable.)

## Export format (additions)
```
[N3] Cast To Character  (K2Node_DynamicCast) @400,300
[N4] ~knot  (K2Node_Knot) @220,310
[N7] Comment  (EdGraphNode_Comment) @360,250
    // [Data] pawn
    box w=620 h=250 color=#9933D9 purpose=Data members=N3,N4
```
Old lines are unchanged apart from the trailing ` @x,y`.

## bp.py
```python
import bp
g = bp.graph("/Game/Main/Scratch/BP_ToolTest", "EventGraph")
ev = g.add("override:/Script/Engine.Actor:ReceiveBeginPlay")
pr = g.add("call:/Script/Engine.KismetSystemLibrary:PrintString", 400, 0)
g.link(ev, "", pr, ""); g.set(pr, "InString", "hi")
k  = g.reroute(ev, "", pr, "")            # optional
g.comment([ev, pr], "[Debug] hi", "Debug")
g.note(pr, "prints hi")
print(g.layout())                          # backup to Saved/BlueprintText/_backup/<bp>_<time>/ first
g.refresh(); g.save()                      # save = compile + save (refuses on errors)
print(g.read())                            # exported text of the graph
```
Errors raise `bp.BPError`.