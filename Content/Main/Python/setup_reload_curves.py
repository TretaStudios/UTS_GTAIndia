"""
M3b: pistol reload with a FREE LEFT HAND (user-approved 2026-11-26).

Why: ABP_HVPlayer's HandIK layer pins hand_l to the gun with weight Enable_HandIK_L x Layering_Arm_L (ALS C++,
UpdateLayerValues). The ALS two-hand pistol pose keeps both at 1. Reload_Pistol has NO curves and its montage has no
'Curves' track, so ALS's values stay on during the reload and the left hand can't leave the gun to fetch the mag.

Builds (re-runnable; your Reload_Pistol / Reload_Pistol_Montage are only READ):
  Reload_Pistol_HV          copy of your anim + ALS layering curves: every curve at the ALS two-hand AIM value
                            (sampled from ALS_Props_Pistol_2H_Poses), except
                              Enable_HandIK_L  : fades out in HANDIK_FADE_OUT, back in during the last HANDIK_FADE_IN
                              Arm L/R          : Layering_Arm=1, _Add=0 (no base pose mixed in), _LS=1 (follows spine)
                              Layering_Hand_L/R: 1 (hands from your reload pose)
  Reload_Pistol_HV_Montage  copy of your montage; tracks Head, Spine, Arm L, Arm R + 'Curves' (all play the new anim);
                            your notifies (e.g. ReloadRefill) are kept
  DA_Weapon_Pistol.ReloadMontage -> Reload_Pistol_HV_Montage

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Results: <Project>/Saved/ReloadCurves.txt
"""
import os

import unreal

# --- Tuning -----------------------------------------------------------------------------------------------------
HANDIK_FADE_OUT = 0.10   # s: left hand lets go of the gun
HANDIK_FADE_IN = 0.15    # s before the end: left hand back on the gun
ALS_POSE_TIME = 0.18     # standing aim pose used by ABP_HVPlayer's Pistol_2H_Aiming state
# -----------------------------------------------------------------------------------------------------------------

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary
FLOAT = unreal.RawCurveTrackTypes.RCT_FLOAT

SRC_SEQ = "/Game/Main/Anims/AnimationSequence/Player/Pistol/Reload_Pistol"
SRC_MON = "/Game/Main/Anims/Montage/Player/Pistol/Reload_Pistol_Montage"
NEW_SEQ = "/Game/Main/Anims/AnimationSequence/Player/Pistol/Reload_Pistol_HV"
NEW_MON = "/Game/Main/Anims/Montage/Player/Pistol/Reload_Pistol_HV_Montage"
ALS_POSE = "/ALSV4_CPP/AdvancedLocomotionV4/CharacterAssets/MannequinSkeleton/AnimationExamples/Overlay/Pistol/ALS_Props_Pistol_2H_Poses"
DA_PISTOL = "/Game/Main/Data/Weapons/DA_Weapon_Pistol"
SLOTS = ["Head", "Spine", "Arm L", "Arm R", "Curves"]

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "ReloadCurves.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVRELOAD " + line)
            print("HVRELOAD " + line)
            LINES.append(line)


def sample(anim, curve, t):
    """Value of a float curve at t (linear between keys)."""
    keys = AL.get_float_keys(anim, curve)
    times, values = list(keys[0]), list(keys[1])
    if not times:
        return 0.0
    if t <= times[0]:
        return values[0]
    for i in range(1, len(times)):
        if t <= times[i]:
            a = (t - times[i - 1]) / max(1e-6, times[i] - times[i - 1])
            return values[i - 1] + (values[i] - values[i - 1]) * a
    return values[-1]


def fresh_copy(src, dst):
    if EAL.does_asset_exist(dst):
        EAL.delete_asset(dst)
    EAL.duplicate_asset(src, dst)
    log("rebuilt {} from {}".format(dst.split("/")[-1], src.split("/")[-1]))
    return unreal.load_asset(dst)


def run():
    als = unreal.load_asset(ALS_POSE)
    values = {}
    for c in AL.get_animation_curve_names(als, FLOAT):
        values[str(c)] = sample(als, str(c), ALS_POSE_TIME)
    # Overrides for the reload.
    hand_ik_aim = values.get("Enable_HandIK_L", 1.0)
    for side in ("L", "R"):
        values["Layering_Arm_" + side] = 1.0
        values["Layering_Arm_" + side + "_Add"] = 0.0
        values["Layering_Arm_" + side + "_LS"] = 1.0
        values["Layering_Hand_" + side] = 1.0
    log("ALS 2H aim values: " + ", ".join("{}={:.2f}".format(k, v) for k, v in sorted(values.items())))

    seq = fresh_copy(SRC_SEQ, NEW_SEQ)
    AL.remove_all_curve_data(seq)
    length = seq.get_play_length()
    for name, v in sorted(values.items()):
        AL.add_curve(seq, name, FLOAT, False)
        if name == "Enable_HandIK_L":
            t_out = min(HANDIK_FADE_OUT, length * 0.3)
            t_in = max(t_out, length - HANDIK_FADE_IN)
            AL.add_float_curve_keys(seq, name, [0.0, t_out, t_in, length], [hand_ik_aim, 0.0, 0.0, hand_ik_aim])
        else:
            AL.add_float_curve_keys(seq, name, [0.0, length], [v, v])
    EAL.save_loaded_asset(seq)
    log("Reload_Pistol_HV: {:.2f} s, {} curves, Enable_HandIK_L {:.2f} -> 0 by {:.2f} s, back to {:.2f} at {:.2f} s".format(
        length, len(AL.get_animation_curve_names(seq, FLOAT)), hand_ik_aim, min(HANDIK_FADE_OUT, length * 0.3),
        hand_ik_aim, length))

    mon = fresh_copy(SRC_MON, NEW_MON)
    log(BE.set_montage_slot_tracks(mon, seq, SLOTS, 0.0, -1.0))
    mon = unreal.load_asset(NEW_MON)
    log("slots: {}".format([str(s) for s in AL.get_montage_slot_names(mon)]))

    da = unreal.load_asset(DA_PISTOL)
    da.set_editor_property("reload_montage", mon)
    EAL.save_loaded_asset(da)
    log("DA_Weapon_Pistol.ReloadMontage = Reload_Pistol_HV_Montage")


try:
    run()
    log("done")
except Exception as exc:  # noqa: BLE001
    log("FAILED: {}".format(exc))
    raise
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
