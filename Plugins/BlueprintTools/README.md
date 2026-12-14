# Blueprint Tools (editor plugin)

Editor-only, Python-callable helpers. They do not depend on any game module, so this folder can be
copied into any UE 5.6+ project's `Plugins/` folder. The plugin is enabled by default, and its
module is `Type: Editor`, so it never ships in a packaged game.

Requires: Python Editor Script Plugin, Enhanced Input (both enabled automatically by the .uplugin).

## Install in another project

1. Copy `Plugins/BlueprintTools` into `<OtherProject>/Plugins/`.
2. Delete `Binaries/` and `Intermediate/` inside the copied folder if they exist.
3. Build the editor target (or open the .uproject and accept the rebuild).

C++-only projects only. A Blueprint-only project has to add one C++ class first (Tools > New C++ Class) so the plugin can be compiled.

## Why it saves AI tokens

`.uasset` Blueprints are binary, so an assistant can't read them directly. Without an export, it has to
guess from names, ask you for screenshots, or drive the editor step by step. The export turns each graph
into a short text listing:

- `_index.txt`: one block per Blueprint (type, parent class, interfaces, variables marked used/UNUSED,
  graphs with node counts). Read this first for a project overview, usually a few KB.
- `<BP>/<Graph>.txt`: only the graph you need (nodes `N0..Nn`, pin defaults, links).

Rule of thumb for the assistant: read `_index.txt`, then open only the 1–3 graph files the task needs.
Never read the whole export folder.

Edits are just as cheap: one Python call (`BypassNode`, `SetPinDefault`, `AddNode`/`LinkNodes`…)
returns a one-line report, and there are no screenshots or click sequences.

## Export

Headless (editor closed):

```bash
"C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Path\Project.uproject" -run=pythonscript -script="D:\Path\Project\Plugins\BlueprintTools\Scripts\export_blueprints.py --root /Game --maps" -unattended -nosplash -nullrhi
```

Editor Python console: `py "<plugin>/Scripts/export_blueprints.py" --root /Game/Main`

Output goes to `Saved/BlueprintText/` by default (`--out` overrides it, and `--only-index` writes just the index).

## API (Python: `unreal.BlueprintTextExport.*`, `unreal.BlueprintEditTools.*`)

**Read-only (BlueprintTextExport)**
`export_blueprint_graphs`, `export_level_script_graphs`, `dump_blueprint_summary`,
`dump_component_overrides`, `export_object_text`

**Graph edits (BlueprintEditTools)**, all returning a report, where `ERROR...` means nothing changed. Most don't save,
so finish with `compile_and_save` (it refuses to save on compile errors).
- High level: `remove_function_and_calls`, `remove_unused_variable(s)`, `remove_dead_nodes`, `bypass_node(_at)`,
  `insert_do_once_after`, `guard_with_is_valid`, `insert_call_after`, `insert_set_component_variable_after`,
  `early_return_if`, `set_pin_default`, `link_array_last_index`, `insert_clear_dispatcher_after`,
  `replace_print_strings(bp, "/Script/MyGame.MyComp:MyLog", "Text")`, `add_widget`
- Primitives (node refs are `N12` from the export, or a GUID from `add_node`): `add_node`, `link_nodes`,
  `unlink_nodes`, `set_default`, `move_node`, `resize_node`, `remove_node`, `add_comment`, `list_nodes`,
  `link_pins_at`, `focus_node`, `view_graph`
- Level Blueprint path: `"/Game/Maps/MyMap:LevelScript"`

**Animation Blueprints (AnimBlueprintEditTools)**, which are generic, with no game or skeleton names:
- `export_anim_blueprint(bp, out_dir)` writes `<out>/<AnimBP>/_summary.txt` plus one file per graph.
  - **Summary:** skeleton, parent, flags, `SLOT` lines, `STATEMACHINE` / `STATE` / `TRANSITION` lines, and `COSTLY` nodes (IK, foot placement, dynamics, control rig).
  - **Graph files:** nodes with `props:` (non-default inner `FAnimNode_*` values) and pose links marked `[pose]` / `[cs-pose]`.
- `list_slot_names(bp)`
- `bypass_pose_node(bp, graph, "N12", input_pin="")`: links the source pose straight to the consumers and removes the node. It refuses if the pose space would change.
- `set_anim_node_property(bp, graph, "N12", "Alpha", "0.0")`: dotted paths into the `FAnimNode_*` struct; it also sets the pin default and warns when the pin is linked.
- `remove_state(bp, state_machine_graph, "Mantle")` (and its transitions; refuses the entry state), `remove_transition(bp, sm_graph, "A", "B")`
- `set_anim_blueprint_flags(bp, multithreaded, warn_bp_usage)`
- `duplicate_asset(src_object_path, "/Game/Main/Anims/ABP_X")`: never overwrites. Edit the copy, not plugin or Marketplace originals.

Finish with `unreal.BlueprintEditTools.compile_and_save(bp)`. After a bypass or removal, node ids in that graph change, so re-export before the next edit.

`Scripts/export_blueprints.py` routes AnimBlueprints to `export_anim_blueprint` automatically.
`Scripts/batch_retarget.py` retargets animation assets between skeletons with UE's own `IKRetargetBatchOperation`.

**PIE bot helpers:** `slate_press_key`, `slate_stick`, `slate_move_mouse`, `slate_focused_widget`,
`press_key_for_bot`, `spawn_for_bot`, `deal_damage` (via `UGameplayStatics::ApplyDamage`),
`set_bool_variable`, `set_number_variable`, `set_object_property`, `describe_tree`

**Assets:** `set_anim_skeleton`, `set_montage_anim`, `add_test_cloth`
