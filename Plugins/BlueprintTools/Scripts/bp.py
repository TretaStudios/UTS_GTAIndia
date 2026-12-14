"""
bp.py - fluent wrapper over unreal.BlueprintEditTools for editing Blueprint graphs cleanly.

Runs inside the editor (live, via ue_remote.py) or headless (-run=pythonscript). Needs `import unreal`.

    import bp                                   # from Plugins/BlueprintTools/Scripts (add to sys.path, see RemoteExec.md)
    g = bp.graph("/Game/Main/Scratch/BP_ToolTest", "EventGraph")
    ev = g.add("override:/Script/Engine.Actor:ReceiveBeginPlay")
    pr = g.add("call:/Script/Engine.KismetSystemLibrary:PrintString", 400, 0)
    g.link(ev, "", pr, "")                      # "" = the exec pin
    g.set(pr, "InString", "hello")
    g.comment([ev, pr], "[Debug] hello", "Debug")
    g.layout()                                  # snapshot export first (backup=True), then whole-graph layout
    g.save()                                    # compile + save (refuses to save on compile errors)

Rules this wrapper enforces:
  * Nodes are ALWAYS referred to by GUID (what add()/comment()/reroute() return). "N<i>" indices shift after edits.
  * Every call raises BPError on a line starting with "ERROR"; nothing is half done (each call is one undo step).
  * layout() snapshots a text export to <Project>/Saved/BlueprintText/_backup/<bp>_<time>/ first, because the layout
    moves every node. Use layout(backup=False) to skip. Ctrl+Z in the editor also undoes a layout in one step.
"""
import os
import re
import time

import unreal

_EDIT = unreal.BlueprintEditTools
_EXPORT = unreal.BlueprintTextExport
PURPOSES = ("Input", "Logic", "Tuning", "Debug", "Data", "Misc")


class BPError(RuntimeError):
    pass


def _object_path(path):
    """'/Game/X/BP_Y' -> '/Game/X/BP_Y.BP_Y' (level script paths '<map>:LevelScript' pass through)."""
    if ":LevelScript" in path or "." in path.split("/")[-1]:
        return path
    return "{}.{}".format(path, path.split("/")[-1])


def _check(result):
    result = str(result)
    for line in result.splitlines():
        if line.startswith("ERROR"):
            raise BPError(line)
    return result


def _guid(result):
    result = _check(result).strip()
    m = re.match(r"OK\s+([0-9A-Fa-f\-]+)", result)
    if not m:
        raise BPError("unexpected reply: " + result)
    return m.group(1)


class Graph:
    def __init__(self, bp_path, graph_name="EventGraph"):
        self.path = _object_path(bp_path)
        self.name = graph_name
        self.bp_name = self.path.split("/")[-1].split(".")[0]

    # -- nodes -------------------------------------------------------------------------------------------------
    def add(self, spec, x=0, y=0):
        """Adds a node (see BlueprintEditTools.h AddNode for specs, e.g. 'cast:/Script/GTAIndia.HVPlayerCharacter'). Returns its GUID."""
        return _guid(_EDIT.add_node(self.path, self.name, spec, int(x), int(y)))

    def remove(self, node):
        _check(_EDIT.remove_node(self.path, self.name, node))

    def move(self, node, x, y):
        _check(_EDIT.move_node(self.path, self.name, node, int(x), int(y)))

    def set(self, node, pin, value):
        """Default value of an input pin (editor text: 'true', '2', an asset path...)."""
        _check(_EDIT.set_default(self.path, self.name, node, pin, str(value)))

    def note(self, node, text, show=True):
        """Comment bubble on one node."""
        _check(_EDIT.set_node_comment(self.path, self.name, node, text, show))

    # -- wires -------------------------------------------------------------------------------------------------
    def link(self, a, a_pin, b, b_pin):
        """a.a_pin (output) -> b.b_pin (input). Empty pin name = the node's exec pin."""
        _check(_EDIT.link_nodes(self.path, self.name, a, a_pin, b, b_pin))

    def unlink(self, a, a_pin, b="", b_pin=""):
        """Breaks one link, or every link on a.a_pin when b is empty."""
        _check(_EDIT.unlink_nodes(self.path, self.name, a, a_pin, b, b_pin))

    def reroute(self, a, a_pin, b, b_pin, x=None, y=None):
        """Splices a reroute knot into the wire a.a_pin -> b.b_pin; auto-placed between them unless x and y are given."""
        auto = x is None or y is None
        return _guid(_EDIT.add_reroute(self.path, self.name, a, a_pin, b, b_pin, int(x or 0), int(y or 0), auto))

    # -- comments ----------------------------------------------------------------------------------------------
    def comment(self, nodes, text, purpose="Misc", padding=40):
        """Colour-coded box around nodes (GUIDs). purpose: Input / Logic / Tuning / Debug / Data / Misc. Returns the box GUID."""
        if purpose not in PURPOSES:
            raise BPError("purpose must be one of {}".format(PURPOSES))
        return _guid(_EDIT.wrap_in_comment(self.path, self.name, list(nodes), text, purpose, int(padding)))

    # -- layout / refresh / save -------------------------------------------------------------------------------
    def snapshot(self):
        """Text export of the whole Blueprint to Saved/BlueprintText/_backup/<bp>_<time>/. Returns the folder."""
        stamp = time.strftime("%Y%m%d_%H%M%S")
        folder = os.path.join(unreal.Paths.project_saved_dir(), "BlueprintText", "_backup", "{}_{}".format(self.bp_name, stamp))
        folder = os.path.abspath(folder)
        os.makedirs(folder, exist_ok=True)
        _check(_EXPORT.export_blueprint_graphs([self.path], folder))
        return folder

    def layout(self, backup=True):
        """Whole-graph auto layout (event/function/macro graphs only). Returns the report; backup folder printed first."""
        if backup:
            unreal.log("bp.py: backup written to " + self.snapshot())
        return _check(_EDIT.auto_layout(self.path, self.name)).strip()

    def refresh(self):
        """Redraw the open editor tab."""
        return _check(_EDIT.refresh_graph(self.path)).strip()

    def export(self, out_dir=None):
        """Text export of the Blueprint (nodes, positions, comments) - returns the folder holding <graph>.txt files."""
        out = out_dir or os.path.join(unreal.Paths.project_saved_dir(), "BlueprintText")
        _check(_EXPORT.export_blueprint_graphs([self.path], out))
        return os.path.join(out, self.bp_name)

    def read(self):
        """The exported text of this graph, as a string."""
        folder = self.export()
        for fn in os.listdir(folder):
            if fn.lower() == re.sub(r"[^A-Za-z0-9_\-]", "_", self.name).lower() + ".txt":
                with open(os.path.join(folder, fn), encoding="utf-8") as f:
                    return f.read()
        raise BPError("graph {} not found in export".format(self.name))

    def save(self):
        """Compile and save; raises if the compile has errors (nothing saved then)."""
        return _check(_EDIT.compile_and_save(self.path)).strip()


def graph(bp_path, graph_name="EventGraph"):
    return Graph(bp_path, graph_name)
