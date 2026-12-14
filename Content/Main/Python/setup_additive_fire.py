"""
M3b: pistol fire as ADDITIVE recoil on top of the ALS two-hand pistol pose (user-approved 2026-11-26).

Why: Pistol_Fire_Montage plays a full pose on Arm L/Arm R/Spine/Head + the 'Curves' slot. In ABP_HVPlayer the
'Curves' slot replaces ALL layering curves, and Pistol_Fire lacks Enable_SpineRotation / Layering_Spine(_Add) /
Enable_HandIK_L ... so during each shot the aim spine rotation switched off; its arm pose is also 30-55 deg away from
ALS_Props_Pistol_2H_Poses. An additive copy only adds the kick, so ALS keeps the stance, curves and aim.

REBUILDS every run from YOUR CURRENT assets (your originals are never modified):
  Pistol_Fire          -> Pistol_Fire_Additive          (Mesh Space rotation additive, base = its frame 0, no curves)
  Pistol_Fire_Montage  -> Pistol_Fire_Additive_Montage  (tracks Arm L, Arm R, Spine; no 'Curves'; still lead-in
                                                          trimmed; your Fire notify kept at the same moment of the kick;
                                                          your blend in/out kept)
and sets DA_Weapon_Pistol.FireMontage to the new montage. Edit your originals, then just run this again.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   close the anim/montage tabs, then Output Log > Python:  py "<this file>"
Results: <Project>/Saved/AdditiveFire.txt
"""
import os
import re

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary

SEQ_SRC = "/Game/Main/Anims/AnimationSequence/Player/Pistol/Pistol_Fire"
SEQ_ADD = "/Game/Main/Anims/AnimationSequence/Player/Pistol/Pistol_Fire_Additive"
MON_SRC = "/Game/Main/Anims/Montage/Player/Pistol/Pistol_Fire_Montage"
MON_ADD = "/Game/Main/Anims/Montage/Player/Pistol/Pistol_Fire_Additive_Montage"
DA_PISTOL = "/Game/Main/Data/Weapons/DA_Weapon_Pistol"
SLOTS = ["Arm L", "Arm R", "Spine"]

# Kick detection: the still lead-in ends when the right hand has moved this far (cm, relative to spine_03).
KICK_THRESHOLD_CM = 0.5
KICK_LEAD = 0.02          # start this much before the detected kick
MIN_NOTIFY_TIME = 0.01    # never put Fire at exactly 0
# C++ waits at most DA_Weapon_Pistol.FireNotifyTimeout (0.15 s) for the Fire notify, so it must stay early.
MAX_NOTIFY_TIME = 0.12

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "AdditiveFire.txt")
LINES = []
CH_R = ["root", "pelvis", "spine_01", "spine_02", "spine_03", "clavicle_r", "upperarm_r", "lowerarm_r", "hand_r"]
CH_S = ["root", "pelvis", "spine_01", "spine_02", "spine_03"]


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVFIRE " + line)
            print("HVFIRE " + line)
            LINES.append(line)


def comp(anim, chain, t):
    tr = unreal.Transform()
    for b in chain:
        tr = AL.get_bone_pose_for_time(anim, b, t, False).multiply(tr)
    return tr


def hand_rel(anim, t):
    return comp(anim, CH_S, t).inverse_transform_location(comp(anim, CH_R, t).translation)


def find_kick_start(anim):
    """First time the right hand moves > KICK_THRESHOLD_CM from frame 0 (spine-relative); 0 if never."""
    length = anim.get_play_length()
    base = hand_rel(anim, 0.0)
    steps = max(1, int(length / 0.01))
    for i in range(1, steps + 1):
        t = length * i / steps
        if (hand_rel(anim, t) - base).length() > KICK_THRESHOLD_CM:
            return t
    return 0.0


def notify_times(report, name="Fire"):
    return [float(x) for x in re.findall(re.escape(name) + r"@([\d.]+)s", str(report))]


def set_fire_notify(mon, time_s):
    """One 'Fire' Play Montage Notify at time_s (our copy only; the notify track is cleared first)."""
    tracks = [str(t) for t in AL.get_animation_notify_track_names(mon)]
    track = tracks[0] if tracks else "1"
    if not tracks:
        AL.add_animation_notify_track(mon, track)
    for t in tracks:
        AL.remove_animation_notify_events_by_track(mon, t)
    notify = AL.add_animation_notify_event(mon, track, time_s, unreal.AnimNotify_PlayMontageNotify)
    if notify:
        notify.set_editor_property("notify_name", "Fire")
    log("Fire notify -> {:.3f} s ({})".format(time_s, "ok" if notify else "FAILED"))


def fresh_copy(src, dst):
    if EAL.does_asset_exist(dst):
        EAL.delete_asset(dst)
    EAL.duplicate_asset(src, dst)
    log("rebuilt {} from {}".format(dst.split("/")[-1], src.split("/")[-1]))
    return unreal.load_asset(dst)


def run():
    src = unreal.load_asset(SEQ_SRC)
    log("source {}: {:.3f} s, {} frames".format(src.get_name(), src.get_play_length(), AL.get_num_frames(src)))
    if AL.get_num_frames(src) < 3:
        raise RuntimeError("Pistol_Fire has < 3 frames - nothing to make a recoil from")

    # 1. Additive copy of the CURRENT Pistol_Fire.
    seq = fresh_copy(SEQ_SRC, SEQ_ADD)
    # MESH SPACE rotation offset (like ALS's own aim sweeps): the kick keeps its world direction whatever the arm pose.
    seq.set_editor_property("additive_anim_type", unreal.AdditiveAnimationType.AAT_ROTATION_OFFSET_MESH_SPACE)
    seq.set_editor_property("ref_pose_type", unreal.AdditiveBasePoseType.ABPT_ANIM_FRAME)
    seq.set_editor_property("ref_pose_seq", src)
    seq.set_editor_property("ref_frame_index", 0)
    AL.remove_all_curve_data(seq)  # layering curves would be ADDED to ALS's values
    EAL.save_loaded_asset(seq)
    log("Pistol_Fire_Additive: {:.3f} s, mesh-space additive, base frame 0, curves={}".format(
        seq.get_play_length(), len(AL.get_animation_curve_names(seq, unreal.RawCurveTrackTypes.RCT_FLOAT))))

    # 2. Where does the kick start in the CURRENT anim?
    kick = find_kick_start(src)
    trim = max(0.0, kick - KICK_LEAD)
    log("kick starts at {:.3f} s -> montage starts at {:.3f} s".format(kick, trim))

    # 3. Copy of the CURRENT montage; read your Fire notify time on the untrimmed copy first.
    mon = fresh_copy(MON_SRC, MON_ADD)
    report = BE.set_montage_slot_tracks(mon, seq, SLOTS, 0.0, -1.0)
    log(report)
    fire = notify_times(report)
    orig = fire[0] if fire else trim
    log("your Fire notify: {}".format("{:.3f} s".format(orig) if fire else "NOT FOUND (using the kick start)"))

    # 4. Trim and keep Fire on the same moment of the anim (clamped early, see MAX_NOTIFY_TIME).
    mon = unreal.load_asset(MON_ADD)
    BE.set_montage_slot_tracks(mon, seq, SLOTS, trim, -1.0)
    mon = unreal.load_asset(MON_ADD)
    wanted = orig - trim
    fire_t = min(MAX_NOTIFY_TIME, max(MIN_NOTIFY_TIME, wanted))
    if abs(fire_t - wanted) > 0.005:
        log("note: Fire would be at {:.3f} s after the trim; clamped to {:.3f} s so the C++ timeout doesn't fire first".format(wanted, fire_t))
    set_fire_notify(mon, fire_t)
    EAL.save_loaded_asset(mon)
    log(BE.set_montage_slot_tracks(mon, seq, SLOTS, trim, -1.0))  # final report
    log("blend in/out (yours) = {:.2f} / {:.2f}".format(mon.get_editor_property("blend_in").get_editor_property("blend_time"),
                                                     mon.get_editor_property("blend_out").get_editor_property("blend_time")))

    da = unreal.load_asset(DA_PISTOL)
    da.set_editor_property("fire_montage", mon)
    EAL.save_loaded_asset(da)
    log("DA_Weapon_Pistol.FireMontage = Pistol_Fire_Additive_Montage")


try:
    run()
    log("done")
except Exception as exc:  # noqa: BLE001
    log("FAILED: {}".format(exc))
    raise
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
