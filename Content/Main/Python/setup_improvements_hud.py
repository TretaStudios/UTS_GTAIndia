"""
Improvements group (a) set-up (Docs/Plan_Improvements_2026-12-03.md A1-A5). Run AFTER the C++ build, editor closed.
Re-runnable: assets are kept and updated; texts / styles the user already edited are NOT overwritten (FORCE = True does).

This script:
  - /Game/Main/Data/DA_ScreenMarkers (UHVScreenMarkerStyleSet): styles "Destination" (green, "{Meters} M" above) and
    "Alert" (orange, pulsing, over the head), WitnessStateStyles Witnessed/RunningToPhone/Calling -> Alert
    -> BP_HVGameMode.MarkerStyles. Icons stay EMPTY on purpose: the C++ draws a tinted placeholder shape
    (no engine texture is a hexagon; real icons need art approval first).
  - A1: NextMissionCountdownFormat on every mission in the chain that has a NextMission
  - A2: BossTargetId on Gupta's fight step (Phase 1) and on the raid's EscortToVan step (Bhai), then checks that a
        character carrying each marker id exists in L_Basti (the level is NOT saved)
  - A5: DT_Barks_Gang re-imported from Content/Main/Data/Barks_Gang.json (5 friendly-fire lines);
        DA_GangTuning's new friendly-fire values are logged (their C++ defaults already hold the row names)

All Hinglish lines are drafts for Ankush to approve (rule 7: they live in assets / JSON, never in C++).

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import io
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

DATA_DIR = "/Game/Main/Data"
DA_MARKERS = DATA_DIR + "/DA_ScreenMarkers"
DT_BARKS = DATA_DIR + "/DT_Barks_Gang"
GAMEMODE = "/Game/Main/Blueprint/Data/Gamemode/BP_HVGameMode"
MAP_PATH = "/Game/Main/Maps/L_Basti"
JSON_DIR = os.path.join(unreal.Paths.project_content_dir(), "Main", "Data")
FORCE = False

# --- Draft line (Roman Hinglish) ---
COUNTDOWN_FORMAT = u"{Title} — {Time} mein"  # "{Title} - in {Time}"

# Boss bar: (step ids to try in order, marker id). The first step id found in the mission gets it.
GUPTA_STEPS = ["FightGupta", "ShopFight", "Fight", "CollectHafta"]
BHAI_STEPS = ["EscortToVan"]

errors = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVIMPROVE " + line)
            print("HVIMPROVE " + line)


def warn(text):
    log("WARNING: " + str(text))


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def bp_log(result, what):
    log("{}: {}".format(what, result))
    if "error" in str(result).lower() or "fail" in str(result).lower():
        errors.append(what + ": " + str(result))


def ensure_asset(path, cls, factory):
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path), False
    folder, name = path.rsplit("/", 1)
    asset = TOOLS.create_asset(name, folder, cls, factory)
    log("created " + path)
    return asset, True


# ---------------------------------------------------------------- A3/A4 marker styles
factory = unreal.DataAssetFactory()
factory.set_editor_property("data_asset_class", unreal.HVScreenMarkerStyleSet)
markers, created = ensure_asset(DA_MARKERS, unreal.HVScreenMarkerStyleSet, factory)


def make_style(tint, size, show_distance, clamp, fade_near, max_distance, offset_z, pulse):
    s = unreal.HVScreenMarkerStyle()
    s.set_editor_property("tint", unreal.LinearColor(*tint))
    s.set_editor_property("size", unreal.Vector2D(size, size))
    s.set_editor_property("show_distance", show_distance)
    s.set_editor_property("distance_format", unreal.Text("{Meters} M"))
    s.set_editor_property("distance_font_size", 16)
    s.set_editor_property("distance_above_icon", True)
    s.set_editor_property("clamp_to_edge", clamp)
    s.set_editor_property("arrow_size", unreal.Vector2D(14.0, 14.0))
    s.set_editor_property("fade_near", fade_near)
    s.set_editor_property("max_distance", max_distance)
    s.set_editor_property("world_offset", unreal.Vector(0.0, 0.0, offset_z))
    s.set_editor_property("pulse", pulse)
    s.set_editor_property("pulse_scale", 0.15)
    return s


styles = dict(markers.get_editor_property("styles"))
if FORCE or unreal.Name("Destination") not in styles:
    # Reference look: green, "19 M" above, constant size, edge clamp + arrow, fades out at ~3 m.
    styles[unreal.Name("Destination")] = make_style((0.2, 0.9, 0.3, 1.0), 28.0, True, True, 300.0, 0.0, 100.0, 0.0)
if FORCE or unreal.Name("Alert") not in styles:
    # Witness about to call the police: orange, pulsing, above the head (over the call bar), 40 m range.
    styles[unreal.Name("Alert")] = make_style((1.0, 0.45, 0.1, 1.0), 24.0, False, True, 0.0, 4000.0, 200.0, 2.0)
markers.set_editor_property("styles", styles)
markers.set_editor_property("destination_style_id", unreal.Name("Destination"))
witness_map = dict(markers.get_editor_property("witness_state_styles"))
if FORCE or not witness_map:
    witness_map = {
        unreal.HVWitnessState.WITNESSED: unreal.Name("Alert"),
        unreal.HVWitnessState.RUNNING_TO_PHONE: unreal.Name("Alert"),
        unreal.HVWitnessState.CALLING: unreal.Name("Alert"),
    }
    markers.set_editor_property("witness_state_styles", witness_map)
EAL.save_loaded_asset(markers)
log("DA_ScreenMarkers: styles={} witness states={}".format(
    [str(k) for k in markers.get_editor_property("styles").keys()],
    [str(k) for k in markers.get_editor_property("witness_state_styles").keys()]))
bp_log(BE.set_class_default(obj(GAMEMODE), "MarkerStyles", obj(DA_MARKERS)), "BP_HVGameMode.MarkerStyles")
bp_log(BE.compile_and_save(obj(GAMEMODE)), "BP_HVGameMode compile")

# ---------------------------------------------------------------- mission chain (A1 + A2)
gm_cls = unreal.load_class(None, obj(GAMEMODE) + "_C")
gm_cdo = unreal.get_default_object(gm_cls) if gm_cls else None
first = gm_cdo.get_editor_property("mission_data") if gm_cdo else None
if first is None:
    errors.append("BP_HVGameMode.MissionData is empty")

DA_GANGWAR = "/Game/Main/Blueprint/Data/Gameplay/Mission/DA_Mission_GangWar"
chain = []
mission = first
while mission is not None and mission not in chain and len(chain) < 8:
    chain.append(mission)
    mission = mission.get_editor_property("next_mission")  # soft reference: Python hands back the object
if not [m for m in chain if m.get_name() == "DA_Mission_GangWar"] and EAL.does_asset_exist(DA_GANGWAR):
    chain.append(unreal.load_asset(DA_GANGWAR))  # in case the soft reference was not resolved

boss_done = {"Gupta": None, "Bhai": None}
for m in chain:
    steps = list(m.get_editor_property("steps"))
    ids = [str(s.get_editor_property("step_id")) for s in steps]
    log("{}: steps {}".format(m.get_name(), ids))
    # A1 countdown (only missions that chain on)
    if m.get_editor_property("next_mission"):
        if FORCE or not str(m.get_editor_property("next_mission_countdown_format")):
            m.set_editor_property("next_mission_countdown_format", unreal.Text(COUNTDOWN_FORMAT))
        log("{}: NextMissionCountdownFormat = '{}'".format(m.get_name(), m.get_editor_property("next_mission_countdown_format")))
    # A2 boss bars
    for marker_id, candidates in (("Gupta", GUPTA_STEPS), ("Bhai", BHAI_STEPS)):
        if boss_done[marker_id]:
            continue
        for sid in candidates:
            if sid in ids:
                step = steps[ids.index(sid)]
                step.set_editor_property("boss_target_id", unreal.Name(marker_id))
                boss_done[marker_id] = "{}.{}".format(m.get_name(), sid)
                break
    m.set_editor_property("steps", steps)
    EAL.save_loaded_asset(m)
for marker_id, where in boss_done.items():
    if where:
        log("BossTargetId '{}' set on {}".format(marker_id, where))
    else:
        errors.append("no step found for boss '{}'".format(marker_id))

# ---------------------------------------------------------------- A5 lines + tuning
struct = unreal.HVDialogueLine.static_struct()
if not EAL.does_asset_exist(DT_BARKS):
    errors.append("missing " + DT_BARKS + " (run setup_gang_roles.py first)")
else:
    dt = unreal.load_asset(DT_BARKS)
    with io.open(os.path.join(JSON_DIR, "Barks_Gang.json"), "r", encoding="utf-8") as handle:
        text = handle.read()
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, text, struct)
    if not ok:
        errors.append("import failed: Barks_Gang.json")
    EAL.save_loaded_asset(dt)
    rows = [str(r) for r in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
    log("DT_Barks_Gang: import ok={} rows={}".format(ok, len(rows)))
    for need in ("Gang_FriendlyFire_1", "Gang_FriendlyFire_2", "Gang_FriendlyFire_3", "Bhai_FriendlyFire", "Bhai_FFWarning"):
        if need not in rows:
            errors.append("DT_Barks_Gang has no row " + need)

gang = gm_cdo.get_editor_property("gang_tuning") if gm_cdo else None
if gang is None:
    warn("BP_HVGameMode.GangTuning empty: the C++ defaults are used (friendly fire damage OFF, war at 4 hits in 6 s)")
else:
    if gang.get_editor_property("bark_table") is None and EAL.does_asset_exist(DT_BARKS):
        gang.set_editor_property("bark_table", unreal.load_asset(DT_BARKS))
    EAL.save_loaded_asset(gang)
    log("{}: FriendlyFireDamage={} PersonalGrudge={} Cooldown={} Rows={} Bhai={} / {} WarHits={} in {}s".format(
        gang.get_name(),
        gang.get_editor_property("friendly_fire_damage"),
        gang.get_editor_property("personal_grudge_on_friendly_fire"),
        gang.get_editor_property("friendly_fire_bark_cooldown"),
        [str(r) for r in gang.get_editor_property("friendly_fire_bark_rows")],
        gang.get_editor_property("bhai_friendly_fire_bark_row"),
        gang.get_editor_property("bhai_warning_bark_row"),
        gang.get_editor_property("bhai_war_hit_count"),
        gang.get_editor_property("bhai_war_hit_window")))

# ---------------------------------------------------------------- verify the boss ids in the level (not saved)
if level_sub.load_level(MAP_PATH):
    found = {"Gupta": [], "Bhai": []}
    for actor in actors_sub.get_all_level_actors():
        if not actor.get_components_by_class(unreal.HVHealthComponent):
            continue
        for comp in actor.get_components_by_class(unreal.HVMarkerPointComponent):
            tid = str(comp.get_editor_property("target_id"))
            if tid in found:
                found[tid].append(actor.get_actor_label())
        for tid in found:
            if unreal.Name(tid) in list(actor.tags) and actor.get_actor_label() not in found[tid]:
                found[tid].append(actor.get_actor_label() + " (tag)")
    for tid, labels in found.items():
        if labels:
            log("boss id '{}' -> {}".format(tid, labels))
        else:
            warn("no character with marker id / tag '{}' in L_Basti: the boss bar stays hidden".format(tid))
else:
    warn("cannot load " + MAP_PATH + " to verify the boss ids")

if errors:
    for e in errors:
        log("ERROR: " + e)
    raise RuntimeError("setup_improvements_hud finished with {} error(s)".format(len(errors)))
log("done")
