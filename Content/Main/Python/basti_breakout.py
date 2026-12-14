"""
L_Basti: break a building out of the HISM batches into normal, hand-editable StaticMeshActors.
Run in the open editor (Output Log -> Cmd), with L_Basti loaded:

  py ".../basti_breakout.py" BhaiAdda            a landmark label from basti_layout.json (its plot + 1.5 m)
  py ".../basti_breakout.py" 12 -20 4 MyShack    any spot: x y radius (metres), optional name
  py ".../basti_breakout.py" sel 4 MyShack       centre = selected actor(s) (drop a TargetPoint/Note on the shack), radius 4 m
  py ".../basti_breakout.py" list                show hand regions
  py ".../basti_breakout.py" restore BhaiAdda    delete the hand actors, forget the region, regenerate the map

Result: actors in Outliner folder Basti/Hand/<name>, tagged HVBastiHand + hand:<name> (NOT HVBasti, so build_basti.py
never deletes them). The region is saved in basti_hand.json and build_basti.py skips generated geometry there, so your
edits survive re-runs. Undo (Ctrl+Z) works for the break-out itself. The level is saved at the end.
Cost: one draw call per broken-out box (~20-40 per building). Merge Actors later if a building is final.
"""
import importlib
import json
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import basti_hand
importlib.reload(basti_hand)

MAP = "/Game/Main/Maps/L_Basti"
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def log(s):
    unreal.log("HV Breakout: " + s)
    print("HV Breakout: " + s)


def region_from_args(args):
    if args[0] == "sel":
        sel = [a for a in eas.get_selected_level_actors() if not isinstance(a, unreal.HVInstancedBlockout)]
        if not sel:
            raise RuntimeError("select an actor on the building first (not a Batch_ actor - drop a TargetPoint/Note there)")
        x = sum(a.get_actor_location().x for a in sel) / len(sel) / 100
        y = sum(a.get_actor_location().y for a in sel) / len(sel) / 100
        r = float(args[1]) if len(args) > 1 else 4.0
        name = args[2] if len(args) > 2 else "Hand_{:.0f}_{:.0f}".format(x, y)
        return {"name": name, "shape": "circle", "x": round(x, 2), "y": round(y, 2), "r": r}
    if len(args) >= 3:
        x, y, r = float(args[0]), float(args[1]), float(args[2])
        return {"name": args[3] if len(args) > 3 else "Hand_{:.0f}_{:.0f}".format(x, y), "shape": "circle", "x": x, "y": y, "r": r}
    layout = json.load(open(os.path.join(HERE, "basti_layout.json"), encoding="utf-8-sig"))
    lm = next((l for l in layout["landmarks"] if l["label"].lower() == args[0].lower()), None)
    if not lm:
        raise RuntimeError("no landmark '{}'. Labels: {}".format(args[0], [l["label"] for l in layout["landmarks"]]))
    return {"name": lm["label"], "shape": "rect", "x": lm["pos"][0], "y": lm["pos"][1],
            "hx": lm["size"][0] / 2 + 1.5, "hy": lm["size"][1] / 2 + 1.5}


def breakout(region):
    name = region["name"]
    folder = unreal.Name("Basti/Hand/" + name)
    tags = [unreal.Name("HVBastiHand"), unreal.Name("hand:" + name)]
    made = 0
    with unreal.ScopedEditorTransaction("Basti breakout " + name):
        for batch in [a for a in eas.get_all_level_actors() if isinstance(a, unreal.HVInstancedBlockout)]:
            if unreal.Name("HVBasti") not in batch.tags:
                continue
            mat = batch.get_editor_property("material")
            colour = mat.get_name().replace("MI_Block_", "") if mat else ""
            sky = batch.get_editor_property("cull_distance") == 0.0
            base = batch.get_actor_transform()
            keep, take = [], []
            for t in batch.get_editor_property("instances"):
                s = t.scale3d
                w = unreal.MathLibrary.compose_transforms(t, base)
                loc = w.translation
                if basti_hand.breakable(colour, (s.x * 100, s.y * 100), sky) and basti_hand.inside(loc.x, loc.y, region):
                    take.append(w)
                else:
                    keep.append(t)
            if not take:
                continue
            batch.modify()
            batch.set_editor_property("instances", keep)
            batch.rebuild()
            for w in take:
                a = eas.spawn_actor_from_class(unreal.StaticMeshActor, w.translation, w.rotation.rotator())
                a.set_actor_transform(w, False, False)
                c = a.static_mesh_component
                c.set_static_mesh(batch.get_editor_property("mesh"))
                c.set_material(0, mat)
                a.set_editor_property("tags", tags)
                a.set_folder_path(folder)
                made += 1
                a.set_actor_label("{}_{}_{:02d}".format(name, colour, made))
        for a in eas.get_all_level_actors():                     # signs (TextRender) in the region become hand actors too
            if isinstance(a, unreal.TextRenderActor) and unreal.Name("HVBasti") in a.tags:
                p = a.get_actor_location()
                if basti_hand.inside(p.x, p.y, region):
                    a.set_editor_property("tags", tags)
                    a.set_folder_path(folder)
                    made += 1
    regions = [r for r in basti_hand.load() if r["name"] != name] + [region]
    basti_hand.save(regions)
    les.save_current_level()
    log("{}: {} actors -> Outliner Basti/Hand/{} (region saved in basti_hand.json, level saved)".format(name, made, name))


def restore(name):
    n = 0
    for a in eas.get_all_level_actors():
        if unreal.Name("hand:" + name) in a.tags:
            eas.destroy_actor(a)
            n += 1
    basti_hand.save([r for r in basti_hand.load() if r["name"] != name])
    les.save_current_level()                     # build_basti reloads the map from disk: save the deletions first
    log("restore {}: deleted {} hand actors, regenerating the map".format(name, n))
    path = os.path.join(HERE, "build_basti.py")
    exec(compile(open(path, encoding="utf-8-sig").read(), path, "exec"), {"__file__": path, "__name__": "__main__"})


def main():
    args = sys.argv[1:]
    if not world.get_path_name().startswith(MAP):
        raise RuntimeError("open L_Basti first")
    if not args or args[0] == "list":
        log("hand regions: " + (", ".join("{name} ({shape} at {x},{y})".format(**r) for r in basti_hand.load()) or "none"))
        log(__doc__)
        return
    if args[0] == "restore":
        restore(args[1])
        return
    breakout(region_from_args(args))


main()
