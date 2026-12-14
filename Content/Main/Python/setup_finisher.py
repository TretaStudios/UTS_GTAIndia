"""
Cinematic finisher assets (Docs/Combat/Handover_Finisher.md). Re-runnable.

1. Corrected COPIES of the paired anims in /Game/Main/Anims/Finisher/ (your originals are never touched):
     AS_Finisher05_Attacker  <- anim_Finisher_Attack_05, root turned +90 deg (authored facing +X; ALS faces +Y)
     AS_Finisher05_Victim    <- anim_Finisher_Victim_05, root turned -90 deg (he faces the attacker, -X in the source)
   Root motion ON on both, so the capsules really move (the victim flies ~3 m back and stops at walls).
   Every run re-turns the copies from the originals (safe to repeat). The turn is applied to the root's children
   too, because root motion pins the root itself to its ref pose.
2. Montages AM_Finisher05_Attacker / AM_Finisher05_Victim on DefaultSlot (full body, the slot melee uses).
3. Measures from the copies: attacker travel, victim travel, the impact moment (victim starts flying) and when he
   comes to rest (death time).
4. DA_Finishers (/Game/Main/Blueprint/Data/Gameplay/Combat/): created with one row "DropKick05". On a re-run only the
   montages + measured travel are refreshed; your tuned times / offsets / camera values are kept.
5. Prints the slot names of every AnimBP under /Game/Main/Anims/ABP (DefaultSlot must be in the player's AND the NPCs').

Editor closed:
  UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open: Plugins/BlueprintTools/Scripts/ue_remote.py run Content/Main/Python/setup_finisher.py
Close any open tab of these assets first.
"""
import unreal

EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary
ABT = unreal.AnimBlueprintEditTools
BE = unreal.BlueprintEditTools
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

SRC_DIR = "/Game/Main/Anims/AnimationSequence/Player/Attack/"
DST_DIR = "/Game/Main/Anims/Finisher"
DA_DIR = "/Game/Main/Blueprint/Data/Gameplay/Combat"
DA_PKG = DA_DIR + "/DA_Finishers"
ROW_ID = "DropKick05"

PAIRS = [
    # source, copy, montage, yaw turn
    ("anim_Finisher_Attack_05", "AS_Finisher05_Attacker", "AM_Finisher05_Attacker", 90.0),
    ("anim_Finisher_Victim_05", "AS_Finisher05_Victim", "AM_Finisher05_Victim", -90.0),
]
SLOT = "DefaultSlot"


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVFINISH " + line)


def corrected_copy(src_name, dst_name, yaw):
    """Always re-turned FROM the untouched original, so a re-run never stacks turns. The turn goes on the root's
    children too (pelvis...): with root motion on, the root is pinned to its ref pose, so turning only the root
    (the first version of this script) left the visible body facing sideways."""
    src = SRC_DIR + src_name
    dst = DST_DIR + "/" + dst_name
    if not EAL.does_asset_exist(dst):
        if not EAL.duplicate_asset(src, dst):
            raise RuntimeError("duplicate failed: " + src)
    seq = unreal.load_asset(dst)
    log(ABT.rotate_sequence_yaw(unreal.load_asset(src), seq, yaw, True))
    EAL.save_loaded_asset(seq)
    return seq


def root_y(seq, t):
    return AL.get_bone_pose_for_time(seq, "root", t, False).translation.y


def measure(att, vic):
    """Travel along +Y (ALS forward) and the impact / rest moments from the victim's root speed (30 Hz samples)."""
    length = vic.get_play_length()
    a_travel = root_y(att, att.get_play_length()) - root_y(att, 0.0)
    v_travel = -(root_y(vic, length) - root_y(vic, 0.0))  # he flies backward = -Y
    dt = 1.0 / 30.0
    impact, rest = None, None
    prev = root_y(vic, 0.0)
    t = dt
    while t <= length:
        cur = root_y(vic, t)
        speed = abs(cur - prev) / dt
        if impact is None and t > 0.5 and speed > 150.0:
            impact = max(0.0, t - dt)
        elif impact is not None and rest is None and speed < 15.0 and t > impact + 0.3:
            rest = t
        prev = cur
        t += dt
    impact = impact if impact is not None else length * 0.5
    death = min((rest if rest is not None else length - 0.4) + 0.05, length - 0.3)
    return a_travel, v_travel, impact, death, length


def make_montage(seq, name, blend_in, blend_out):
    path = DST_DIR + "/" + name
    if EAL.does_asset_exist(path):
        mon = unreal.load_asset(path)
    else:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property("source_animation", seq)
        mon = TOOLS.create_asset(name, DST_DIR, unreal.AnimMontage, factory)
    log(BE.set_montage_slot_tracks(mon, seq, [SLOT], 0.0, -1.0))
    mon = unreal.load_asset(path)
    for prop, value in (("blend_in", blend_in), ("blend_out", blend_out)):
        blend = mon.get_editor_property(prop)
        blend.set_editor_property("blend_time", value)
        mon.set_editor_property(prop, blend)
    EAL.save_loaded_asset(mon)
    log("{}: {:.2f} s, slot {}, blend {:.2f}/{:.2f}".format(name, mon.get_play_length(), SLOT, blend_in, blend_out))
    return mon


def report_slots():
    for path in EAL.list_assets("/Game/Main/Anims/ABP", recursive=True):
        pkg = path.split(".")[0]
        data = EAL.find_asset_data(pkg)
        if data.asset_class_path.asset_name != "AnimBlueprint":
            continue
        slots = ABT.list_slot_names(pkg)
        has = any(line.split("\t")[-1].strip() == SLOT for line in str(slots).splitlines())
        log("{}: DefaultSlot {}".format(pkg.split("/")[-1], "YES" if has else "MISSING  <-- finisher anims won't show on this AnimBP"))


def run():
    att_seq = corrected_copy(*PAIRS[0][0:2], PAIRS[0][3])
    vic_seq = corrected_copy(*PAIRS[1][0:2], PAIRS[1][3])
    a_travel, v_travel, impact, death, length = measure(att_seq, vic_seq)
    log("measured: attacker travel {:.0f} cm, victim travel {:.0f} cm, impact {:.2f} s, death {:.2f} s, length {:.2f} s".format(
        a_travel, v_travel, impact, death, length))
    att_mon = make_montage(att_seq, PAIRS[0][2], 0.2, 0.25)
    vic_mon = make_montage(vic_seq, PAIRS[1][2], 0.2, 0.2)

    created = False
    if EAL.does_asset_exist(DA_PKG):
        da = unreal.load_asset(DA_PKG)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVFinisherDataAsset)
        da = TOOLS.create_asset("DA_Finishers", DA_DIR, unreal.HVFinisherDataAsset, factory)
        created = True

    rows = list(da.get_editor_property("finishers"))
    row = None
    for r in rows:
        if str(r.get_editor_property("id")) == ROW_ID:
            row = r
    fresh = row is None
    if fresh:
        row = unreal.HVFinisherEntry()
        row.set_editor_property("id", ROW_ID)
        row.set_editor_property("required_weapon", unreal.HVFinisherWeapon.FISTS)
        row.set_editor_property("victim_distance", 75.0)
        row.set_editor_property("victim_side_offset", 0.0)
        row.set_editor_property("victim_yaw", 180.0)
        row.set_editor_property("impact_time", round(impact, 2))
        row.set_editor_property("death_time", round(death, 2))
        row.set_editor_property("impact_shake", unreal.HVCameraShake_Heavy.static_class())
        rows.append(row)
    row.set_editor_property("attacker_montage", att_mon)
    row.set_editor_property("victim_montage", vic_mon)
    row.set_editor_property("attacker_travel", round(a_travel, 0))
    row.set_editor_property("victim_travel", round(max(v_travel, 0.0), 0))
    if not fresh:
        rows = [row if str(r.get_editor_property("id")) == ROW_ID else r for r in rows]
    da.set_editor_property("finishers", rows)

    # One-time move to the 2026-12-04 defaults (only if still on the old ones, so your own tuning is kept):
    # 2 clean hits open the window (3rd press = finisher); higher + farther camera shots.
    cdo = unreal.get_default_object(unreal.HVFinisherDataAsset)
    if da.get_editor_property("required_perfect_hits") == 3:
        da.set_editor_property("required_perfect_hits", 2)
        log("required_perfect_hits 3 -> 2 (3rd hit = finisher)")
    old_names = {"LowSideRight", "LowSideLeft", "ThreeQuarterFront", "OverShoulder"}
    names = {str(s.get_editor_property("name")) for s in da.get_editor_property("shots")}
    if names == old_names or not names:
        da.set_editor_property("shots", cdo.get_editor_property("shots"))
        log("camera shots reset to the new higher / farther defaults")
    EAL.save_loaded_asset(da)
    log("{} {} (row {} {})".format("created" if created else "updated", DA_PKG, ROW_ID, "new" if fresh else "kept your tuning"))
    report_slots()


try:
    run()
    log("done")
except Exception as exc:  # noqa
    log("ERROR " + str(exc))
    raise
