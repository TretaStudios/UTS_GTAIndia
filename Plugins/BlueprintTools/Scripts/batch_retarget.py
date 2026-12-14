"""
Retargets animation assets from one skeleton to another with UE's own IK Retargeter (no custom C++).
Generic: works in any UE 5.6+ project with the IK Rig plugin enabled (it is by default).

If the IK Rigs / Retargeter don't exist yet it creates them next to the output folder, using UE's
auto-generated retarget definition (humanoid chains) and auto chain mapping.

Usage (editor Python console, or headless with -run=pythonscript):
    py "<plugin>/Scripts/batch_retarget.py"
        --source-mesh /Game/Path/SKM_Manny.SKM_Manny
        --target-mesh /Path/To/ALS_Mannequin.ALS_Mannequin
        --anims /Game/Main/Anims/Melee              (folder, repeatable; or --anim <object path>, repeatable)
        --out /Game/Main/Anims/Melee_ALS            (destination folder for the retargeted copies)
        [--retargeter /Game/Main/Anims/RTG_X.RTG_X] (reuse an existing retargeter instead of creating one)
        [--suffix _ALS]

Prints one line per created asset; lines starting with ERROR mean nothing was retargeted.
"""
import sys

import unreal


def parse_args(argv):
    args = {"anims": [], "anim": [], "suffix": "_Retargeted", "retargeter": None, "out": None,
            "source_mesh": None, "target_mesh": None}
    it = iter(argv)
    for a in it:
        key = a.lstrip("-").replace("-", "_")
        if key in ("anims", "anim"):
            args[key].append(next(it))
        elif key in args:
            args[key] = next(it)
    return args


def load(path, what):
    obj = unreal.load_asset(path)
    if not obj:
        raise RuntimeError("ERROR: could not load {} {}".format(what, path))
    return obj


def make_ik_rig(mesh, folder, name):
    path = "{}/{}".format(folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    rig = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    ctrl = unreal.IKRigController.get_controller(rig)
    ctrl.set_skeletal_mesh(mesh)
    ctrl.apply_auto_generated_retarget_definition()
    unreal.EditorAssetLibrary.save_loaded_asset(rig)
    return rig


def make_retargeter(src_rig, tgt_rig, folder, name):
    path = "{}/{}".format(folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    rtg = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.IKRetargeter, unreal.IKRetargetFactory())
    ctrl = unreal.IKRetargeterController.get_controller(rtg)
    ctrl.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, src_rig)
    ctrl.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, tgt_rig)
    ctrl.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    # Align the target's retarget pose to the source's (A-pose vs T-pose differences).
    ctrl.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    unreal.EditorAssetLibrary.save_loaded_asset(rtg)
    return rtg


def gather_anims(args):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    found = []
    for folder in args["anims"]:
        registry.scan_paths_synchronous([folder], True)
        flt = unreal.ARFilter(package_paths=[folder], recursive_paths=True,
                              class_paths=[unreal.TopLevelAssetPath("/Script/Engine", "AnimSequence"),
                                           unreal.TopLevelAssetPath("/Script/Engine", "AnimMontage"),
                                           unreal.TopLevelAssetPath("/Script/Engine", "BlendSpace")],
                              recursive_classes=True)
        found.extend(registry.get_assets(flt))
    for path in args["anim"]:
        data = unreal.EditorAssetLibrary.find_asset_data(path)
        if data.is_valid():
            found.append(data)
    return found


def main():
    args = parse_args(sys.argv[1:])
    for key in ("source_mesh", "target_mesh", "out"):
        if not args[key]:
            print("ERROR: --{} is required".format(key.replace("_", "-")))
            return
    try:
        src_mesh = load(args["source_mesh"], "source mesh")
        tgt_mesh = load(args["target_mesh"], "target mesh")
        if args["retargeter"]:
            rtg = load(args["retargeter"], "retargeter")
        else:
            src_rig = make_ik_rig(src_mesh, args["out"], "IK_" + src_mesh.get_name())
            tgt_rig = make_ik_rig(tgt_mesh, args["out"], "IK_" + tgt_mesh.get_name())
            rtg = make_retargeter(src_rig, tgt_rig, args["out"], "RTG_{}_To_{}".format(src_mesh.get_name(), tgt_mesh.get_name()))
    except RuntimeError as e:
        print(str(e))
        return

    anims = gather_anims(args)
    if not anims:
        print("ERROR: no animation assets found in {}".format(args["anims"] + args["anim"]))
        return

    created = unreal.IKRetargetBatchOperation.duplicate_and_retarget(anims, src_mesh, tgt_mesh, rtg, "", "", "", args["suffix"], True)
    for data in created:
        src_path = "{}.{}".format(data.package_name, data.asset_name)
        dest = "{}/{}".format(args["out"], data.asset_name)
        if str(data.package_path) != args["out"] and not unreal.EditorAssetLibrary.does_asset_exist(dest):
            unreal.EditorAssetLibrary.rename_asset(src_path, dest)
            print("retargeted -> " + dest)
        else:
            print("retargeted -> " + src_path)
    unreal.EditorAssetLibrary.save_directory(args["out"])


main()
