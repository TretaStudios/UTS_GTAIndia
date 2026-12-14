# BlueprintTools — overview

Editor-only plugin (`Plugins/BlueprintTools`) that lets Claude **read** Blueprints as text and **edit** them live, cleanly.

| Piece | What it is |
|---|---|
| `UBlueprintTextExport` | Graphs → text (`Saved/BlueprintText/<BP>/<Graph>.txt`). Now with node positions, comment boxes, reroutes. |
| `UBlueprintEditTools` | Graph edit primitives (AddNode, LinkNodes, ...) + AddReroute, WrapInComment, AutoLayout, RefreshGraph. Every edit = one undo step. |
| `UAnimBlueprintEditTools` | AnimGraph / state machine edits (unchanged; **not** laid out by AutoLayout). |
| `Scripts/ue_remote.py` | CLI: talk to an OPEN editor (ping / exec / run). See `RemoteExec.md`. |
| `Scripts/bp.py` | Friendly Python wrapper (GUIDs only, backup before layout). See `API.md`. |
| `Scripts/test_bp_tools.py` | Headless self-test (makes + deletes `/Game/Main/Scratch/BP_ToolTest`). |

## Typical flow (Claude)
1. `ue_remote.py exec/run` → drives the editor you have open (or headless `UnrealEditor-Cmd -run=pythonscript` with the editor closed).
2. `g = bp.graph(path, graph)`; read with `g.read()` (text with `@x,y`).
3. Edit with `g.add / link / set / reroute / comment`.
4. `g.layout()` (backup first) → `g.save()` (compile + save).
5. The open tab redraws by itself; `Ctrl+Z` undoes one tool call.

## Rules
- Editor-only. Never reference this module from game code.
- Never use on `Plugins/ALS-Community-main`, `Content/Marketplace` (duplicate first). Never edit the WhisperingWalls copy.
- Header changes → editor **closed**, full build.