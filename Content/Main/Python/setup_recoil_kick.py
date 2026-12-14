"""
M3b: pistol recoil as a RIGID UPPER-BODY KICK (user decision 2026-11-26), replacing Pistol_Fire_Additive for firing.

Why: Pistol_Fire's kick is almost all arm-joint bending (upper arms 20-28 deg, hands ~25 deg, spine 1.7 deg). ALS
pitches the arms for up/down aim, so any arm-joint delta (local OR mesh space) points somewhere else at high/low aim
-> the hands drift. Rotating only spine_03, AFTER the aim offset (DefaultSlot = last node of ABP_HVPlayer), moves the
arms + gun together, so the kick looks the same at every aim angle.

Generates (re-runnable; your Pistol_Fire / Pistol_Fire_Montage are only READ):
  /Game/Main/Anims/AnimationSequence/Player/Pistol/Pistol_Recoil_Additive  - only a spine_03 track: kicks up KICK_DEG
        in RISE_TIME, back to 0 by RETURN_TIME (smooth). Local-space additive, base = its own frame 0.
  /Game/Main/Anims/Montage/Player/Pistol/Pistol_Recoil_Montage            - DefaultSlot only, one 'Fire' notify at
        FIRE_NOTIFY_TIME, fast blend in/out. Copied from your Pistol_Fire_Montage (other settings kept).
  DA_Weapon_Pistol.FireMontage -> Pistol_Recoil_Montage

Tune below, then run again.
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Results: <Project>/Saved/RecoilKick.txt
"""
import math
import os

import unreal

# --- Tuning -----------------------------------------------------------------------------------------------------
KICK_DEG = 6.0           # muzzle-up kick of the whole upper body (degrees)
KICK_BACK_DEG = 0.0      # optional small twist (+ = toward the gun hand side); 0 = straight up
RISE_TIME = 0.06         # s to reach the peak
RETURN_TIME = 0.35       # s until fully back
FIRE_NOTIFY_TIME = 0.01  # the bullet leaves here (C++ waits max FireNotifyTimeout 0.15 s)
BLEND_IN = 0.03
BLEND_OUT = 0.08
# -----------------------------------------------------------------------------------------------------------------

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary

SRC_SEQ = "/Game/Main/Anims/AnimationSequence/Player/Pistol/Pistol_Fire"
SRC_MON = "/Game/Main/Anims/Montage/Player/Pistol/Pistol_Fire_Montage"
ALS_POSE = "/ALSV4_CPP/AdvancedLocomotionV4/CharacterAssets/MannequinSkeleton/AnimationExamples/Overlay/Pistol/ALS_Props_Pistol_2H_Poses"
ALS_POSE_TIME = 0.18  # the standing aim pose used by ABP_HVPlayer's Pistol_2H_Aiming state
RECOIL_SEQ = "/Game/Main/Anims/AnimationSequence/Player/Pistol/Pistol_Recoil_Additive"
RECOIL_MON = "/Game/Main/Anims/Montage/Player/Pistol/Pistol_Recoil_Montage"
DA_PISTOL = "/Game/Main/Data/Weapons/DA_Weapon_Pistol"
KICK_BONE = "spine_03"
PARENT_CHAIN = ["root", "pelvis", "spine_01", "spine_02"]
HAND_CHAIN_AFTER = ["clavicle_r", "upperarm_r", "lowerarm_r", "hand_r"]

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "RecoilKick.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVRECOIL " + line)
            print("HVRECOIL " + line)
            LINES.append(line)


def chain_transform(anim, chain, t, override=None):
    tr = unreal.Transform()
    for b in chain:
        local = override[b] if override and b in override else AL.get_bone_pose_for_time(anim, b, t, False)
        tr = local.multiply(tr)
    return tr


def kick_curve(t):
    """0 -> 1 (smoothstep) in RISE_TIME, then 1 -> 0 (smoothstep) by RETURN_TIME."""
    def smooth(x):
        x = max(0.0, min(1.0, x))
        return x * x * (3 - 2 * x)
    if t <= RISE_TIME:
        return smooth(t / RISE_TIME)
    return 1.0 - smooth((t - RISE_TIME) / max(0.001, RETURN_TIME - RISE_TIME))


def quat_axis_angle(axis, deg):
    h = math.radians(deg) * 0.5
    s = math.sin(h)
    return unreal.Quat(axis.x * s, axis.y * s, axis.z * s, math.cos(h))


def qmul(a, b):
    """Hamilton product a*b (apply b, then a) - same convention as FQuat operator*."""
    return unreal.Quat(
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z)


def make_vec(v):
    return unreal.Vector(v.x, v.y, v.z)


def make_quat(q):
    return unreal.Quat(q.x, q.y, q.z, q.w)


def run():
    pose = unreal.load_asset(ALS_POSE)
    # Axis: the body's left-right axis (mesh X; the mannequin faces +Y), expressed in spine_02's frame (the parent).
    parent = chain_transform(pose, PARENT_CHAIN, ALS_POSE_TIME)
    base_local = AL.get_bone_pose_for_time(pose, KICK_BONE, ALS_POSE_TIME, False)
    lateral_cs = unreal.Vector(1.0, 0.0, 0.0)
    axis_local = parent.rotation.unrotate_vector(lateral_cs)
    axis_local.normalize()

    # Pick the sign that moves the right hand UP (muzzle kicks up).
    def hand_z(sign):
        delta = quat_axis_angle(axis_local, sign * KICK_DEG)
        t = unreal.Transform()
        t.translation = base_local.translation
        t.rotation = qmul(delta, base_local.rotation)
        t.scale3d = base_local.scale3d
        tr = chain_transform(pose, PARENT_CHAIN + [KICK_BONE] + HAND_CHAIN_AFTER, ALS_POSE_TIME, {KICK_BONE: t})
        return tr.translation.z
    z0 = chain_transform(pose, PARENT_CHAIN + [KICK_BONE] + HAND_CHAIN_AFTER, ALS_POSE_TIME).translation.z
    sign = 1.0 if hand_z(1.0) > hand_z(-1.0) else -1.0
    log("kick axis (spine_02 space) = ({:.2f},{:.2f},{:.2f}), sign {:+.0f}; hand rises {:.1f} cm at peak".format(
        axis_local.x, axis_local.y, axis_local.z, sign, hand_z(sign) - z0))

    # Sequence: copy of Pistol_Fire (skeleton + frame rate), all tracks replaced by one spine_03 track.
    if EAL.does_asset_exist(RECOIL_SEQ):
        EAL.delete_asset(RECOIL_SEQ)
    EAL.duplicate_asset(SRC_SEQ, RECOIL_SEQ)
    seq = unreal.load_asset(RECOIL_SEQ)
    AL.remove_all_curve_data(seq)
    ctrl = seq.controller
    ctrl.remove_all_bone_tracks()
    ctrl.add_bone_track(KICK_BONE)
    nkeys = AL.get_num_keys(seq)
    length = seq.get_play_length()
    pos, rot, scl = [], [], []
    twist_axis = parent.rotation.unrotate_vector(unreal.Vector(0.0, 0.0, 1.0))
    for i in range(nkeys):
        t = length * i / max(1, nkeys - 1)
        k = kick_curve(t)
        q = quat_axis_angle(axis_local, sign * KICK_DEG * k)
        if KICK_BACK_DEG:
            q = qmul(quat_axis_angle(twist_axis, KICK_BACK_DEG * k), q)
        r = qmul(q, base_local.rotation)
        pos.append(make_vec(base_local.translation))
        rot.append(make_quat(r))
        scl.append(make_vec(base_local.scale3d))
    ctrl.set_bone_track_keys(KICK_BONE, pos, rot, scl)
    seq.set_editor_property("additive_anim_type", unreal.AdditiveAnimationType.AAT_LOCAL_SPACE_BASE)
    seq.set_editor_property("ref_pose_type", unreal.AdditiveBasePoseType.ABPT_LOCAL_ANIM_FRAME)
    seq.set_editor_property("ref_frame_index", 0)
    EAL.save_loaded_asset(seq)
    tracks = [str(n) for n in AL.get_animation_track_names(seq)]
    log("Pistol_Recoil_Additive: {:.3f} s, {} keys, tracks {}, peak {:.1f} deg at {:.2f} s, back at {:.2f} s".format(
        length, nkeys, tracks, KICK_DEG, RISE_TIME, RETURN_TIME))

    # Montage: copy of your fire montage, DefaultSlot only, trimmed to the kick.
    if EAL.does_asset_exist(RECOIL_MON):
        EAL.delete_asset(RECOIL_MON)
    EAL.duplicate_asset(SRC_MON, RECOIL_MON)
    mon = unreal.load_asset(RECOIL_MON)
    end = min(length, RETURN_TIME + 0.05)
    BE.set_montage_slot_tracks(mon, seq, ["DefaultSlot"], 0.0, end)
    mon = unreal.load_asset(RECOIL_MON)
    tracks_n = [str(t) for t in AL.get_animation_notify_track_names(mon)]
    track = tracks_n[0] if tracks_n else "1"
    if not tracks_n:
        AL.add_animation_notify_track(mon, track)
    for tn in tracks_n:
        AL.remove_animation_notify_events_by_track(mon, tn)
    notify = AL.add_animation_notify_event(mon, track, FIRE_NOTIFY_TIME, unreal.AnimNotify_PlayMontageNotify)
    notify.set_editor_property("notify_name", "Fire")
    for prop, value in (("blend_in", BLEND_IN), ("blend_out", BLEND_OUT)):
        b = mon.get_editor_property(prop)
        b.set_editor_property("blend_time", value)
        mon.set_editor_property(prop, b)
    EAL.save_loaded_asset(mon)
    log(BE.set_montage_slot_tracks(mon, seq, ["DefaultSlot"], 0.0, end))  # report

    da = unreal.load_asset(DA_PISTOL)
    da.set_editor_property("fire_montage", mon)
    da.set_editor_property("fire_montage_play_rate", 1.0)
    EAL.save_loaded_asset(da)
    log("DA_Weapon_Pistol.FireMontage = Pistol_Recoil_Montage")


try:
    run()
    log("done")
except Exception as exc:  # noqa: BLE001
    log("FAILED: {}".format(exc))
    raise
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
