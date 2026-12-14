"""
ALS AnimBP preparation and trim (HAFTA_POC_PLAN_v4.md section 3.4), using the project's BlueprintTools plugin.

Step 1 (M0, safe, always runs):
  - duplicates the ALS plugin's ALS_AnimBP to /Game/Main/Anims/ABP_HVPlayer (once; never overwrites)
  - exports the copy to <Project>/Saved/BlueprintText/ABP_HVPlayer/ (_summary.txt lists SLOT / STATEMACHINE / COSTLY)

Step 2 (M1, only with --apply): applies RECIPE to the COPY, re-exporting between edits (node ids shift after
each bypass), then compile_and_save. RECIPE is filled in M1 after reading the export - never guessed.

Run (editor closed):
  UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<Project>/Content/Main/Python/trim_als_animbp.py [--apply]" -unattended -nosplash -nullrhi
"""
import os
import sys

import unreal

SOURCE = "/ALSV4_CPP/AdvancedLocomotionV4/CharacterAssets/MannequinSkeleton/ALS_AnimBP.ALS_AnimBP"
COPY_PKG = "/Game/Main/Anims/ABP_HVPlayer"
COPY = COPY_PKG + ".ABP_HVPlayer"
OUT = os.path.join(unreal.Paths.project_saved_dir(), "BlueprintText")

AB = unreal.AnimBlueprintEditTools
BE = unreal.BlueprintEditTools

# Each entry: (action, graph, match, extra)
#   ("bypass", "<graph>", "<node title substring>", "<input pin or ''>")
#   ("set",    "<graph>", "<node title substring>", ("<property path>", "<value>"))
#   ("remove_state", "<state machine graph>", "<state name>", None)
#   ("flags", None, None, (multithreaded, warn_bp_usage))
RECIPE = [
    # M1 (from the M0 export, _summary.txt COSTLY lines): remove the whole FootIK chain. The C++ side
    # (per-frame foot/pelvis traces in UALSCharacterAnimInstance::UpdateFootIK) is switched off with the
    # bEnableFootIK class default below. HandIK is kept for now (pistol two-hand pose decided in M3); the
    # AnimGraph spine/pelvis ModifyBone nodes drive aiming and are kept.
    ("bypass", "FootIK", "Two Bone IK - Bone: Foot_L", ""),
    ("bypass", "FootIK", "Two Bone IK - Bone: Foot_R", ""),
    ("bypass", "FootIK", "Bone: ik_foot_l", ""),
    ("bypass", "FootIK", "Bone: ik_foot_r", ""),
    ("bypass", "FootIK", "Bone: VB ik_foot_l_Offset", ""),
    ("bypass", "FootIK", "Bone: VB ik_foot_r_Offset", ""),
    ("bypass", "FootIK", "Bone: Pelvis", ""),
    ("bypass", "FootIK", "Bone: VB ik_knee_target_l", ""),
    ("bypass", "FootIK", "Bone: VB ik_knee_target_r", ""),
    ("flags", None, None, (True, False)),
    ("classdefault", None, "bEnableFootIK", "False"),
]


def log(line):
    print(line.rstrip())
    unreal.log(line.rstrip())


def export():
    report = AB.export_anim_blueprint(COPY, OUT)
    log(report)
    return os.path.join(OUT, "ABP_HVPlayer")


def find_node(folder, graph, title_part):
    """Returns 'N<i>' of the first node in <graph>.txt whose title contains title_part (case-insensitive)."""
    path = os.path.join(folder, "".join(c if c.isalnum() or c in "_-" else "_" for c in graph) + ".txt")
    if not os.path.exists(path):
        return None
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("[N") and title_part.lower() in line.lower():
                return line[1:line.index("]")]
    return None


def apply_recipe():
    folder = export()
    for action, graph, match, extra in RECIPE:
        if action == "flags":
            log(AB.set_anim_blueprint_flags(COPY, extra[0], extra[1]))
            continue
        if action == "classdefault":
            log(BE.set_class_default(COPY, match, extra))
            continue
        if action == "remove_state":
            log(AB.remove_state(COPY, graph, match))
            folder = export()
            continue
        ref = find_node(folder, graph, match)
        if not ref:
            log("SKIP: no node matching '{}' in {}".format(match, graph))
            continue
        if action == "bypass":
            log(AB.bypass_pose_node(COPY, graph, ref, extra or ""))
            folder = export()
        elif action == "set":
            log(AB.set_anim_node_property(COPY, graph, ref, extra[0], extra[1]))
    log(BE.compile_and_save(COPY))
    export()


def main():
    if not unreal.EditorAssetLibrary.does_asset_exist(COPY_PKG):
        log(AB.duplicate_asset(SOURCE, COPY_PKG))
    else:
        log("ABP_HVPlayer already exists; not duplicated again")
    if "--apply" in sys.argv[1:]:
        if not RECIPE:
            log("RECIPE is empty: read the export and fill it in M1 first")
        apply_recipe()
    else:
        export()
        log("List only: " + AB.list_slot_names(COPY))


main()
