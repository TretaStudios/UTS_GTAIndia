"""
Splits the NPC AnimBP by role (user decision 2026-11-25) and removes foot IK completely from the NPC ones.

  /Game/Main/Anims/ABP_HVNPC_Armed   gang + police + allies.  Overlay states kept: Default, Masculine, Feminine,
                                     Hands Tied, Rifle, Pistol 1H, Pistol 2H
  /Game/Main/Anims/ABP_HVNPC_Civ     civilians.               Overlay states kept: Default, Masculine, Feminine,
                                     Hands Tied, Injured, Box, Barrel
  Both: the FootIK linked layer node is bypassed out of the AnimGraph (no foot IK work at all, not even the
  empty layer call) and the ik_foot_root ModifyBone nodes in both locomotion-cycle graphs are bypassed.
  (bEnableFootIK=False is already set, so the C++ side does no foot traces either.)

  /Game/Main/Blueprint/Character/NPC/BP_NPC      -> now uses ABP_HVNPC_Armed
  /Game/Main/Blueprint/Character/NPC/BP_NPC_Civ  -> NEW copy of BP_NPC, ABP_HVNPC_Civ, Team = Civilian
The old /Game/Main/Anims/ABP_HVNPC is left untouched as a fallback. ABP_HVPlayer and the ALS plugin assets are never edited.
Enum values are untouched (rule 4): an overlay that an AnimBP doesn't have simply stays in the Default pose.

Run from the editor Output Log (Cmd box):   py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_npc_abps.py"
or headless with the editor CLOSED:         UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Close any open AnimBP/Blueprint tabs for these assets first. Re-runnable: existing copies are kept, steps that are
already done report SKIP.
"""
import os

import unreal

AB = unreal.AnimBlueprintEditTools
BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary

OUT = os.path.join(unreal.Paths.project_saved_dir(), "BlueprintText")
SRC_ABP_PKG = "/Game/Main/Anims/ABP_HVNPC"
NPC_BP_PKG = "/Game/Main/Blueprint/Character/NPC/BP_NPC"
CIV_BP_PKG = "/Game/Main/Blueprint/Character/NPC/BP_NPC_Civ"

ALL_OVERLAYS = ["Binoculars", "Torch", "Box", "Barrel", "Masculine", "Feminine", "Injured", "Hands Tied",
                "Rifle", "Pistol 1H", "Pistol 2H", "Bow", "Default"]
ARMED_KEEP = ["Default", "Masculine", "Feminine", "Hands Tied", "Rifle", "Pistol 1H", "Pistol 2H"]
CIV_KEEP = ["Default", "Masculine", "Feminine", "Hands Tied", "Injured", "Box", "Barrel"]


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVNPCABP " + line)
            print("HVNPCABP " + line)


def find_node(folder, graph, title_part):
    """'N<i>' of the first node in <graph>.txt whose title line contains title_part, else None."""
    name = "".join(c if c.isalnum() or c in "_-" else "_" for c in graph) + ".txt"
    path = os.path.join(folder, name)
    if not os.path.exists(path):
        return None
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("[N") and title_part.lower() in line.lower():
                return line[1:line.index("]")]
    return None


def bypass(abp, folder_name, graph, title_part):
    """Bypass the first node matching; re-export after (node ids shift). Returns False when nothing to do."""
    folder = os.path.join(OUT, folder_name)
    ref = find_node(folder, graph, title_part)
    if not ref:
        log("SKIP: no '{}' in {} (already removed?)".format(title_part, graph))
        return False
    log(AB.bypass_pose_node(abp, graph, ref, ""))
    AB.export_anim_blueprint(abp, OUT)
    return True


def build_abp(pkg, keep):
    abp = obj(pkg)
    name = pkg.split("/")[-1]
    if not EAL.does_asset_exist(pkg):
        log(AB.duplicate_asset(obj(SRC_ABP_PKG), pkg))
    else:
        log(name + " exists; continuing on it")
    AB.export_anim_blueprint(abp, OUT)

    # 1. Foot IK out completely.
    bypass(abp, name, "AnimGraph", "FootIK")
    while bypass(abp, name, "(N) Locomotion Cycles", "ik_foot_root"):
        pass
    while bypass(abp, name, "(CLF) Locomotion Cycles", "ik_foot_root"):
        pass

    # 2. Overlay states this role never uses.
    for state in ALL_OVERLAYS:
        if state not in keep:
            log(AB.remove_state(abp, "Overlay States", state))

    log(BE.set_class_default(abp, "bEnableFootIK", "False"))
    log(AB.set_anim_blueprint_flags(abp, True, False))
    log(BE.compile_and_save(abp))
    AB.export_anim_blueprint(abp, OUT)
    return abp


armed = build_abp("/Game/Main/Anims/ABP_HVNPC_Armed", ARMED_KEEP)
civ = build_abp("/Game/Main/Anims/ABP_HVNPC_Civ", CIV_KEEP)

# BP_NPC (armed) and a new BP_NPC_Civ.
log(BE.set_component_default(obj(NPC_BP_PKG), "CharacterMesh0", "AnimClass", armed + "_C"))
log(BE.compile_and_save(obj(NPC_BP_PKG)))
if not EAL.does_asset_exist(CIV_BP_PKG):
    log(AB.duplicate_asset(obj(NPC_BP_PKG), CIV_BP_PKG))
bp = obj(CIV_BP_PKG)
log(BE.set_component_default(bp, "CharacterMesh0", "AnimClass", civ + "_C"))
log(BE.set_class_default(bp, "Team", "Civilian"))
log(BE.set_class_default(bp, "bApplyTeamColor", "False"))
log(BE.compile_and_save(bp))
log("done - read the compile reports above; check the Overlay States graph in each ABP")
