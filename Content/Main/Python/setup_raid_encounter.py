"""
Phase 2 "Gang War at the Adda" set-up (Docs/Mission/Plan_Phase2_PoliceRaid_GangWar.md, package G). Run AFTER the C++
build. Re-runnable: existing assets/actors are kept and updated; texts the user already edited are NOT overwritten
(FORCE_TEXTS = True overwrites them).

This script:
  - /Game/Main/Data/DA_RaidEncounter (UHVRaidEncounterTuning): texts + raid cop class -> BP_HVGameMode.RaidEncounterTuning
  - DT_Barks_Gang: re-imported from Content/Main/Data/Barks_Gang.json (7 new raid lines)
  - /Game/Main/Data/DT_Dialogue_GangWar from Dialogue_GangWar.json (Raid_Intro, EventTag Raid_Start)
  - DA_Mission_GangWar: steps GoToAdda -> EscortToVan -> RaidComplete, its own dialogue table, card {Cops}/{Time},
    end screen after the card, fail title BhaiDied, restart caption, NextMission cleared
  - BP_MoneyBhai DialogueComponent.StepDialogueRows += GoToAdda -> Raid_Intro (existing pairs kept)
  - L_Basti (actors tagged HVRaid): AHVEncounterManager, 3 AHVZoneTrigger at the Zone.Trigger markers, AHVGetawayVan at
    Van.Interact, a "Raid.Restart" TargetPoint 2 m in front of Bhai.Adda3F (kept if it already exists: move it freely)

All Hinglish lines are the plan's drafts (rule 7: they live in assets, never in C++).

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
DA_RAID = DATA_DIR + "/DA_RaidEncounter"
DT_BARKS = DATA_DIR + "/DT_Barks_Gang"
DT_GANGWAR = DATA_DIR + "/DT_Dialogue_GangWar"
DA_MISSION = "/Game/Main/Blueprint/Data/Gameplay/Mission/DA_Mission_GangWar"
GAMEMODE = "/Game/Main/Blueprint/Data/Gamemode/BP_HVGameMode"
BP_BHAI = "/Game/Main/Blueprint/Character/NPC/Gang/BP_MoneyBhai"
BP_COP_RAID = "/Game/Main/Blueprint/Character/NPC/BP_Cop_Raid"
MAP_PATH = "/Game/Main/Maps/L_Basti"
JSON_DIR = os.path.join(unreal.Paths.project_content_dir(), "Main", "Data")
RAID_TAG = "HVRaid"
RESTART_ID = "Raid.Restart"
BHAI_SPOT_ID = "Bhai.Adda3F"
FORCE_TEXTS = False

# --- Draft lines (Roman Hinglish, from the plan) ---
OBJ_GO_TO_ADDA = "Bhai ke paas adde pe jao"            # "Go to Bhai at the adda"
OBJ_ESCORT = "Bhai ko van tak le chalo"                 # "Take Bhai to the van"
OBJ_COMPLETE = "Van mein baitho"                        # (shown only for a moment before the card)
ZONE_CLEARED = "Aage badho!"                            # "Move ahead!"
VAN_PROMPT = "Van mein baitho"                          # "Get in the van"
VAN_BLOCKED = "Bhai ko saath lao"                       # "Bring Bhai along"
FAIL_BHAI = "BHAI MARA GAYA"                            # "Bhai is dead"
RESTART_CAPTION = "Adde se dobara"                      # "Again from the adda"
CARD_TITLE = "GANG WAR AT THE ADDA"
CARD_DETAILS = ["Police giraye: {Cops}", "Waqt: {Time}"]  # "Cops dropped", "Time"
END_TITLE = "KAHANI JAARI HAI..."                       # "The story continues..."

STEPS = [  # id, objective, complete-on event, next step, marker target, completes mission
    ("GoToAdda", OBJ_GO_TO_ADDA, "Raid_Start", "EscortToVan", "Bhai", False),
    ("EscortToVan", OBJ_ESCORT, "Raid_VanReached", "RaidComplete", "Van", False),
    ("RaidComplete", OBJ_COMPLETE, "None", "None", "None", True),
]

errors = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVRAID " + line)
            print("HVRAID " + line)


def warn(text):
    log("WARNING: " + str(text))


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def set_text(o, prop, value):
    """Sets an FText property unless it already has a (user) value."""
    if FORCE_TEXTS or not str(o.get_editor_property(prop)):
        o.set_editor_property(prop, unreal.Text(value))


def ensure_asset(path, cls, factory):
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    folder, name = path.rsplit("/", 1)
    asset = TOOLS.create_asset(name, folder, cls, factory)
    log("created " + path)
    return asset


def data_asset(path, cls):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return ensure_asset(path, cls, factory)


def fill_table(path, json_name):
    struct = unreal.HVDialogueLine.static_struct()
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", struct)
    dt = ensure_asset(path, unreal.DataTable, factory)
    with io.open(os.path.join(JSON_DIR, json_name), "r", encoding="utf-8") as handle:
        text = handle.read()
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, text, struct)
    if not ok:
        errors.append("import failed: " + json_name)
    EAL.save_loaded_asset(dt)
    rows = unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)
    log("{}: import ok={} rows={}".format(path.split("/")[-1], ok, len(rows)))
    return dt


def bp_log(result, what):
    log("{}: {}".format(what, result))
    if "error" in str(result).lower() or "fail" in str(result).lower():
        errors.append(what + ": " + str(result))


# ---------------------------------------------------------------- tuning asset
raid = data_asset(DA_RAID, unreal.HVRaidEncounterTuning)
set_text(raid, "zone_cleared_text", ZONE_CLEARED)
set_text(raid, "van_prompt_text", VAN_PROMPT)
set_text(raid, "van_blocked_text", VAN_BLOCKED)
cop_class = unreal.load_class(None, obj(BP_COP_RAID) + "_C") if EAL.does_asset_exist(BP_COP_RAID) else None
if cop_class:
    try:
        raid.set_editor_property("raid_cop_class", cop_class)
    except Exception as exc:  # noqa - left empty, the encounter falls back to DA_RaidTuning's class
        warn("RaidCopClass not set ({}); DA_RaidTuning's class is used".format(exc))
else:
    warn(BP_COP_RAID + " missing; DA_RaidTuning's class is used")
EAL.save_loaded_asset(raid)
bp_log(BE.set_class_default(obj(GAMEMODE), "RaidEncounterTuning", obj(DA_RAID)), "BP_HVGameMode.RaidEncounterTuning")
bp_log(BE.compile_and_save(obj(GAMEMODE)), "BP_HVGameMode compile")

# ---------------------------------------------------------------- lines
fill_table(DT_BARKS, "Barks_Gang.json")
dt_gangwar = fill_table(DT_GANGWAR, "Dialogue_GangWar.json")

# ---------------------------------------------------------------- mission
mission = unreal.load_asset(DA_MISSION)
if mission is None:
    raise RuntimeError("missing " + DA_MISSION + " (run setup_mission_chain.py first)")
old_text = {}
for step in mission.get_editor_property("steps"):
    old_text[str(step.get_editor_property("step_id"))] = str(step.get_editor_property("objective_text"))
steps = []
for sid, objective, event, nxt, marker, completes in STEPS:
    step = unreal.HVMissionStep()
    step.set_editor_property("step_id", unreal.Name(sid))
    keep = old_text.get(sid, "")
    step.set_editor_property("objective_text", unreal.Text(keep if (keep and not FORCE_TEXTS) else objective))
    step.set_editor_property("complete_on_event", unreal.Name(event))
    step.set_editor_property("next_step_id", unreal.Name(nxt))
    step.set_editor_property("marker_target_id", unreal.Name(marker))
    step.set_editor_property("completes_mission", completes)
    steps.append(step)
mission.set_editor_property("steps", steps)
mission.set_editor_property("first_step_id", unreal.Name("GoToAdda"))
mission.set_editor_property("dialogue_table", dt_gangwar)
set_text(mission, "mission_title", CARD_TITLE)
if FORCE_TEXTS or not list(mission.get_editor_property("passed_details")):
    mission.set_editor_property("passed_details", [unreal.Text(t) for t in CARD_DETAILS])
mission.set_editor_property("show_end_screen_after_card", True)
set_text(mission, "end_screen_title", END_TITLE)
set_text(mission, "restart_from_checkpoint_text", RESTART_CAPTION)
titles = dict(mission.get_editor_property("fail_titles"))
key = unreal.Name("BhaiDied")
if FORCE_TEXTS or key not in titles or not str(titles[key]):
    titles[key] = unreal.Text(FAIL_BHAI)
mission.set_editor_property("fail_titles", titles)
try:
    mission.set_editor_property("next_mission", None)  # the slice ends here
except Exception as exc:  # noqa
    warn("could not clear NextMission: {}".format(exc))
EAL.save_loaded_asset(mission)
log("DA_Mission_GangWar: GoToAdda -> EscortToVan -> RaidComplete, table DT_Dialogue_GangWar")

# ---------------------------------------------------------------- level (needed for the Bhai component read too)
if not level_sub.load_level(MAP_PATH):
    raise RuntimeError("cannot load " + MAP_PATH)

# ---------------------------------------------------------------- Bhai's talk row
# Blueprint-added components only exist on actors: read the current map off a throw-away spawn (never saved).
bhai_cls = unreal.load_class(None, obj(BP_BHAI) + "_C")
pairs = {}
if bhai_cls:
    temp = actors_sub.spawn_actor_from_class(bhai_cls, unreal.Vector(0, 0, 50000))
    if temp:
        comps = temp.get_components_by_class(unreal.HVDialogueComponent)
        if comps:
            for k, v in dict(comps[0].get_editor_property("step_dialogue_rows")).items():
                pairs[str(k)] = str(v)
            override = comps[0].get_editor_property("dialogue_table_override")
            if override:
                warn("BP_MoneyBhai has a DialogueTableOverride ({}): Raid_Intro must be in it".format(override.get_name()))
        else:
            warn("BP_MoneyBhai has no HVDialogueComponent")
        actors_sub.destroy_actor(temp)
    pairs["GoToAdda"] = "Raid_Intro"
    literal = "(" + ",".join('("{}","{}")'.format(k, v) for k, v in pairs.items()) + ")"
    bp_log(BE.set_component_default(obj(BP_BHAI), "DialogueComponent", "StepDialogueRows", literal), "BP_MoneyBhai rows")
    bp_log(BE.compile_and_save(obj(BP_BHAI)), "BP_MoneyBhai compile")
else:
    errors.append("missing " + BP_BHAI)

# Placed Bhai instances may override the map: add the row there too.
for actor in actors_sub.get_all_level_actors():
    if bhai_cls and actor.get_class() == bhai_cls:
        for comp in actor.get_components_by_class(unreal.HVDialogueComponent):
            rows = dict(comp.get_editor_property("step_dialogue_rows"))
            if rows.get(unreal.Name("GoToAdda")) != unreal.Name("Raid_Intro"):
                rows[unreal.Name("GoToAdda")] = unreal.Name("Raid_Intro")
                comp.set_editor_property("step_dialogue_rows", rows)
                log("placed " + actor.get_actor_label() + ": GoToAdda -> Raid_Intro")

# ---------------------------------------------------------------- level actors


def has_tag(actor, tag):
    return unreal.Name(tag) in list(actor.tags)


def tag_value(actor, prefix):
    for t in actor.tags:
        s = str(t)
        if s.startswith(prefix):
            return s[len(prefix):]
    return None


def add_tags(actor, *tags):
    current = list(actor.tags)
    for t in tags:
        if unreal.Name(t) not in current:
            current.append(unreal.Name(t))
    actor.set_editor_property("tags", current)


def place_layout_markers():
    """L_Basti lost its build_basti.py raid markers (hand-edited level): put them back from basti_layout.json.
    Same tags as build_basti.py (HVMarker, <Type>, zone:N, tier:x) + HVRaid. Only runs when none exist; move them freely."""
    import json
    with io.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "basti_layout.json"), "r", encoding="utf-8-sig") as handle:
        layout = json.load(handle)
    wanted = [mk for mk in layout["markers"] if mk["type"] in ("Spawn.Police", "Van", "Van.Interact")]
    for z in layout["zones"]:
        wanted.append({"type": "Zone.Trigger", "label": "Z{}".format(z["id"]), "pos": z["trigger"], "zone": z["id"]})
        wanted.append({"type": "Checkpoint", "label": "CP{}".format(z["id"]), "pos": z["checkpoint"], "zone": z["id"]})
    placed = []
    for n, mk in enumerate(wanted):
        loc = unreal.Vector(mk["pos"][0] * 100.0, mk["pos"][1] * 100.0, mk.get("z", 0) * 100.0 + 50.0)
        a = actors_sub.spawn_actor_from_class(unreal.TargetPoint, loc, unreal.Rotator(0, 0, mk.get("facing", 0.0)))
        tags = ["HVMarker", RAID_TAG, mk["type"]]
        for k in ("zone", "tier", "label"):
            if k in mk:
                tags.append("{}:{}".format(k, mk[k]))
        a.set_editor_property("tags", [unreal.Name(t) for t in tags])
        a.set_actor_label("Raid_{}_{}".format(mk["type"].replace(".", "_"), mk.get("label", n)))
        a.set_folder_path("Raid/Markers")
        placed.append(a)
    log("placed {} raid markers from basti_layout.json (check them against the level)".format(len(placed)))


if not [a for a in actors_sub.get_all_level_actors() if has_tag(a, "Spawn.Police")]:
    place_layout_markers()

all_actors = actors_sub.get_all_level_actors()
markers = [a for a in all_actors if has_tag(a, "HVMarker")]
raid_actors = [a for a in all_actors if has_tag(a, RAID_TAG)]


def existing(cls):
    return [a for a in raid_actors if isinstance(a, cls)]


def spawn(cls, location, rotation, label):
    actor = actors_sub.spawn_actor_from_class(cls, location, rotation)
    actor.set_actor_label(label)
    add_tags(actor, RAID_TAG)
    actor.set_folder_path("Raid")
    log("placed " + label + " at " + str(location))
    return actor


# Encounter manager
if existing(unreal.HVEncounterManager):
    log("encounter manager exists")
else:
    spawn(unreal.HVEncounterManager, unreal.Vector(0, 0, 200), unreal.Rotator(0, 0, 0), "HV_EncounterManager")

# Zone triggers (one per Zone.Trigger marker; the box is 4 m deep along the road, 24 m across, 6 m tall)
have_zones = {a.get_editor_property("zone_index") for a in existing(unreal.HVZoneTrigger)}
trigger_markers = [m for m in markers if has_tag(m, "Zone.Trigger")]
if len(trigger_markers) < 3:
    warn("only {} Zone.Trigger markers in {}".format(len(trigger_markers), MAP_PATH))
for m in trigger_markers:
    zone = int(tag_value(m, "zone:") or 0)
    if zone <= 0:
        warn("Zone.Trigger marker without a zone tag: " + m.get_actor_label())
        continue
    if zone in have_zones:
        log("zone trigger {} exists".format(zone))
        continue
    loc = m.get_actor_location()
    t = spawn(unreal.HVZoneTrigger, unreal.Vector(loc.x, loc.y, loc.z + 250.0), m.get_actor_rotation(), "HV_ZoneTrigger_{}".format(zone))
    t.set_editor_property("zone_index", zone)
    have_zones.add(zone)

# Van door
if existing(unreal.HVGetawayVan):
    log("getaway van exists")
else:
    van_markers = [m for m in markers if has_tag(m, "Van.Interact")] or [m for m in markers if has_tag(m, "Van")]
    if van_markers:
        loc = van_markers[0].get_actor_location()
        spawn(unreal.HVGetawayVan, unreal.Vector(loc.x, loc.y, loc.z + 50.0), van_markers[0].get_actor_rotation(), "HV_GetawayVan")
    else:
        errors.append("no Van.Interact / Van marker in " + MAP_PATH)

# Restart spot: 2 m in front of Bhai.Adda3F. The encounter finds it by the actor tag "Raid.Restart".
restart = [a for a in all_actors if has_tag(a, RESTART_ID)]
if restart:
    log("Raid.Restart exists at " + str(restart[0].get_actor_location()) + " (kept)")
else:
    spot = None
    for a in all_actors:
        if isinstance(a, unreal.Pawn):
            continue
        for comp in a.get_components_by_class(unreal.HVMarkerPointComponent):
            if str(comp.get_editor_property("target_id")) == BHAI_SPOT_ID:
                spot = (comp.get_world_location(), a.get_actor_rotation(), a.get_actor_forward_vector())
                break
        if spot:
            break
    if spot is None:
        warn("no '{}' marker found: place a TargetPoint tagged '{}' on the adda 3F by hand".format(BHAI_SPOT_ID, RESTART_ID))
    else:
        loc, rot, fwd = spot
        pos = unreal.Vector(loc.x + fwd.x * 200.0, loc.y + fwd.y * 200.0, loc.z)
        tp = spawn(unreal.TargetPoint, pos, unreal.Rotator(0, 0, rot.yaw), "HV_RaidRestart")
        add_tags(tp, RESTART_ID)

level_sub.save_current_level()

if errors:
    for e in errors:
        log("ERROR: " + e)
    raise RuntimeError("setup_raid_encounter finished with {} error(s)".format(len(errors)))
log("done")
