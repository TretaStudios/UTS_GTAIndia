"""
Exports Blueprints (and optionally level Blueprints) as compact text, so they can be read and
diffed without opening the editor - and without feeding binary .uasset files to an AI assistant.

Output (default <Project>/Saved/BlueprintText):
    _index.txt                    one block per Blueprint: path, type, parent, interfaces, vars (used/UNUSED), graphs
    <BlueprintName>/<Graph>.txt   nodes, pin defaults and links of each graph
    _maps/<MapName>/<Graph>.txt   level Blueprints (with --maps)

Run headless (no editor window):
    UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file> --root /Game/Main --maps" -unattended -nosplash -nullrhi

Or inside the editor: Tools > Execute Python Script, or the Python console:
    py "<this file>" --root /Game/Main

Arguments:
    --root <path>   content path to scan (repeatable; default /Game)
    --out <dir>     output folder
    --maps          also export level Blueprints of maps under the roots
    --only-index    write _index.txt only (fastest overview)
"""
import os
import sys

import unreal


def parse_args(argv):
    args = {"roots": [], "out": None, "maps": False, "only_index": False}
    it = iter(argv)
    for a in it:
        if a == "--root":
            args["roots"].append(next(it))
        elif a == "--out":
            args["out"] = next(it)
        elif a == "--maps":
            args["maps"] = True
        elif a == "--only-index":
            args["only_index"] = True
    if not args["roots"]:
        args["roots"] = ["/Game"]
    if not args["out"]:
        args["out"] = os.path.join(unreal.Paths.project_saved_dir(), "BlueprintText")
    args["out"] = os.path.abspath(args["out"])
    return args


def find_assets(roots, package, class_name):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    # Commandlets don't wait for the background scan; plugin content would otherwise come back empty.
    registry.scan_paths_synchronous(roots, True)
    flt = unreal.ARFilter(
        package_paths=roots,
        recursive_paths=True,
        class_paths=[unreal.TopLevelAssetPath(package, class_name)],
        recursive_classes=True,
    )
    paths = []
    for data in registry.get_assets(flt):
        pkg = str(data.package_name)
        # Skip engine/plugin developer folders and external actor packages.
        if "/__External" in pkg or pkg.startswith(("/Game/Developers/", "/Game/_Quarantine/")):
            continue
        paths.append("{}.{}".format(pkg, data.asset_name))
    return sorted(set(paths))


def main():
    args = parse_args(sys.argv[1:])
    os.makedirs(args["out"], exist_ok=True)

    blueprints = find_assets(args["roots"], "/Script/Engine", "Blueprint")
    unreal.log("BlueprintTools: {} Blueprints under {}".format(len(blueprints), args["roots"]))

    index = unreal.BlueprintTextExport.dump_blueprint_summary(blueprints)
    with open(os.path.join(args["out"], "_index.txt"), "w", encoding="utf-8") as f:
        f.write(index)

    if not args["only_index"]:
        # Animation Blueprints get the AnimGraph-aware export (pose links, FAnimNode properties, state machines, slots).
        anim_bps = set(find_assets(args["roots"], "/Script/Engine", "AnimBlueprint"))
        report = unreal.BlueprintTextExport.export_blueprint_graphs([b for b in blueprints if b not in anim_bps], args["out"])
        for path in sorted(anim_bps):
            report += unreal.AnimBlueprintEditTools.export_anim_blueprint(path, args["out"])
        errors = [l for l in report.splitlines() if l.startswith("ERROR")]
        for e in errors:
            unreal.log_warning(e)

    if args["maps"]:
        maps = find_assets(args["roots"], "/Script/Engine", "World")
        report = unreal.BlueprintTextExport.export_level_script_graphs(maps, os.path.join(args["out"], "_maps"))
        with open(os.path.join(args["out"], "_maps_index.txt"), "w", encoding="utf-8") as f:
            f.write(report)

    unreal.log("BlueprintTools: export written to " + args["out"])


main()
