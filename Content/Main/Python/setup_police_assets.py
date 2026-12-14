"""
Phase 1b "Heat" assets + L_Lane placement (Docs/Police/Plan.md). Run AFTER the C++ build. Re-runnable:
assets are updated in place; level actors tagged HVPolice are deleted and re-spawned.

Assets
  /Game/Main/Data/DT_Barks_Police          DataTable (FHVDialogueLine) from Barks_Police.json (UTF-8)
  /Game/Main/Data/DA_PoliceTuning          UHVPoliceTuning: every number + the Hinglish description pieces
  <Gupta's folder>/DA_Melee_Cop            copy of DA_Melee_Gupta, 8 damage per hit (lathi stand-in: fists)
  Blueprint/Character/NPC/BP_Cop           copy of BP_NPC -> AHVCop (khaki, melee, cop AI controller)
  Blueprint/Character/NPC/BP_Witness       copy of BP_NPC_Civ + UHVWitnessComponent
  Blueprint/Police/BP_HVPhoneBooth         AHVPhoneBooth with an engine cube + "PCO" sign (blockout, no art)
  BP_HVGameMode.PoliceTuning, DA_MissionPhase1.FailTitles / RestartFromCheckpointText

L_Lane (only that map): 2 witnesses near Gupta, the booth, the cop at a chowki spot, 4 patrol TargetPoints,
checkpoints AfterHafta (outside the shop) and AfterPistol (next to Bhai). Positions are numbers below - nudge
the actors in the editor afterwards, or edit them here and re-run.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_police_assets.py"
"""
import io
import math
import os

import unreal

BE = unreal.BlueprintEditTools
AB = unreal.AnimBlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

DATA_DIR = "/Game/Main/Data"
DT_PKG = DATA_DIR + "/DT_Barks_Police"
DA_PKG = DATA_DIR + "/DA_PoliceTuning"
MISSION_DA = DATA_DIR + "/DA_MissionPhase1"
NPC_DIR = "/Game/Main/Blueprint/Character/NPC"
BP_NPC = NPC_DIR + "/BP_NPC"
BP_CIV = NPC_DIR + "/BP_NPC_Civ"
BP_COP = NPC_DIR + "/BP_Cop"
BP_WIT = NPC_DIR + "/BP_Witness"
BP_BOOTH = "/Game/Main/Blueprint/Police/BP_HVPhoneBooth"
GAMEMODE = "/Game/Main/Blueprint/Data/Gamemode/BP_HVGameMode"
MAP_PATH = "/Game/Main/Maps/L_Lane"
TAG = "HVPolice"

JSON_PATH = os.path.join(unreal.Paths.project_content_dir(), "Main", "Data", "Barks_Police.json")

# --- Hinglish pieces (approved 2026-11-27, Docs/Police/Lines_Draft.md) ---
SHIRT_TEXTS = {"Red": "Laal shirt", "Blue": "Neeli shirt", "White": "Safed shirt", "Green": "Hari shirt", "Yellow": "Peeli shirt"}
HEADGEAR_TEXTS = {"None": "bina helmet", "Helmet": "helmet pehna tha", "Cap": "topi pehni thi"}
TEXTS = {
    "hud_prefix": "Police ko pata hai: ",
    "wanted_heading": "WANTED",
    "face_open_text": "chehra dekha hai",
    "face_covered_text": "chehra dhaka tha",
    "unknown_look_text": "hulia pata nahi",
    "report_toast": "Kisi ne police ko khabar kar di!",
    "silenced_toast": "Gawah chup ho gaya.",
}

# --- L_Lane spots (X along the lane, Y across: shop side is -Y). Gupta stands at ~(4650, -480). ---
WITNESS_SPOTS = [  # (x, y, yaw) - both look toward the kirana shop
    (4150.0, -120.0, -40.0),   # close (~6 m): sees shirt + headgear + face
    (4950.0, 420.0, -110.0),   # across the lane (~10 m): shirt + headgear
]
BOOTH = (3000.0, 560.0, -90.0)        # PCO booth on the right side, call spot faces the lane
COP = (6500.0, 320.0, 180.0)          # chowki corner, facing back down the lane
PATROL = [(6000.0, 0.0), (4300.0, 120.0), (2600.0, -80.0), (1200.0, 0.0)]
CHECKPOINT_HAFTA = (4300.0, 0.0, 180.0)


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVPOLICE " + line)
            print("HVPOLICE " + line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def find_asset(name):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in reg.get_assets_by_path("/Game/Main", recursive=True):
        if str(data.asset_name) == name:
            return str(data.package_name)
    return None


def duplicate(src_pkg, dst_pkg):
    if EAL.does_asset_exist(dst_pkg):
        log(dst_pkg + " exists; keeping it")
        return
    log(AB.duplicate_asset(obj(src_pkg), dst_pkg))


# ---------------------------------------------------------------- data

def setup_bark_table():
    struct = unreal.HVDialogueLine.static_struct()
    if EAL.does_asset_exist(DT_PKG):
        dt = unreal.load_asset(DT_PKG)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", struct)
        dt = TOOLS.create_asset("DT_Barks_Police", DATA_DIR, unreal.DataTable, factory)
        log("created " + DT_PKG)
    with io.open(JSON_PATH, "r", encoding="utf-8") as handle:
        text = handle.read()
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, text, struct)
    EAL.save_loaded_asset(dt)
    lines = unreal.DataTableFunctionLibrary.get_data_table_column_as_string(dt, "Line")
    log("barks import ok: {} rows: {}".format(ok, len(lines)))
    for line in lines:
        if "500" in line:
            log("UTF-8 check: " + ascii(line))
    return dt


def setup_tuning(dt):
    if EAL.does_asset_exist(DA_PKG):
        da = unreal.load_asset(DA_PKG)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVPoliceTuning)
        da = TOOLS.create_asset("DA_PoliceTuning", DATA_DIR, unreal.HVPoliceTuning, factory)
        log("created " + DA_PKG)
    da.set_editor_property("bark_table", dt)
    shirts = {}
    for key, value in SHIRT_TEXTS.items():
        shirts[getattr(unreal.HVShirtColor, key.upper())] = value
    da.set_editor_property("shirt_texts", shirts)
    da.set_editor_property("headgear_texts", {unreal.Name(k): v for k, v in HEADGEAR_TEXTS.items()})
    for prop, value in TEXTS.items():
        da.set_editor_property(prop, value)
    EAL.save_loaded_asset(da)
    log("DA_PoliceTuning ready")
    return da


def setup_mission_texts():
    pkg = MISSION_DA if EAL.does_asset_exist(MISSION_DA) else find_asset("DA_MissionPhase1")
    da = unreal.load_asset(pkg) if pkg else None
    if not da:
        log("WARNING: DA_MissionPhase1 not found (run setup_mission_assets.py)")
        return
    log("mission data: " + pkg)
    da.set_editor_property("fail_titles", {unreal.Name("Arrested"): "Giraftaar!"})
    da.set_editor_property("restart_from_checkpoint_text", "Checkpoint se shuru karo")
    EAL.save_loaded_asset(da)
    log("DA_MissionPhase1: fail titles + checkpoint restart text")


def setup_cop_melee():
    gupta = find_asset("DA_Melee_Gupta")
    if not gupta:
        log("WARNING: DA_Melee_Gupta not found - BP_Cop gets no melee data")
        return None
    folder = gupta.rsplit("/", 1)[0]
    cop = folder + "/DA_Melee_Cop"
    if not EAL.does_asset_exist(cop):
        EAL.duplicate_asset(gupta, cop)
        log("created " + cop)
    da = unreal.load_asset(cop)
    attacks = da.get_editor_property("attacks")
    for attack in attacks:
        attack.set_editor_property("damage", 8.0)  # plan section 7: cop dmg per hit 8
    da.set_editor_property("attacks", attacks)
    EAL.save_loaded_asset(da)
    return cop


# ---------------------------------------------------------------- blueprints

def setup_blueprints(tuning, cop_melee):
    # Cop
    duplicate(BP_NPC, BP_COP)
    bp = obj(BP_COP)
    log(BE.reparent_blueprint(bp, "/Script/GTAIndia.HVCop"))
    log(BE.set_class_default(bp, "AIControllerClass", "/Script/GTAIndia.HVCopAIController"))
    log(BE.set_class_default(bp, "AutoPossessAI", "PlacedInWorldOrSpawned"))
    log(BE.set_class_default(bp, "Team", "Police"))
    log(BE.set_class_default(bp, "CombatStyle", "Melee"))
    log(BE.set_class_default(bp, "TeamColor", "(R=0.55,G=0.48,B=0.30,A=1.0)"))
    log(BE.set_class_default(bp, "DisplayName", 'INVTEXT("Havaldar")'))
    if cop_melee:
        log(BE.set_component_default(bp, "CombatComponent", "MeleeData", obj(cop_melee)))
    log(BE.compile_and_save(bp))

    # Witness
    duplicate(BP_CIV, BP_WIT)
    bp = obj(BP_WIT)
    log(BE.set_class_default(bp, "Team", "Civilian"))
    log(BE.set_class_default(bp, "DisplayName", 'INVTEXT("Raahgir")'))
    log(BE.add_component(bp, "/Script/GTAIndia.HVWitnessComponent", "WitnessComponent"))
    log(BE.compile_and_save(bp))

    # Phone booth (engine cube, no new art)
    if not EAL.does_asset_exist(BP_BOOTH):
        log(BE.create_blueprint(BP_BOOTH, "/Script/GTAIndia.HVPhoneBooth"))
    bp = obj(BP_BOOTH)
    # Mesh (engine cube), its size and place are C++ defaults in AHVPhoneBooth (setting StaticMesh from text trips an ensure).
    log(BE.set_component_default(bp, "Sign", "Text", 'INVTEXT("PCO")'))
    log(BE.set_component_default(bp, "Sign", "TextRenderColor", "(R=255,G=220,B=40,A=255)"))
    log(BE.compile_and_save(bp))

    # Game mode
    log(BE.set_class_default(obj(GAMEMODE), "PoliceTuning", obj(DA_PKG)))
    log(BE.compile_and_save(obj(GAMEMODE)))


# ---------------------------------------------------------------- level

def place_level():
    actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_sub.load_level(MAP_PATH):
        raise RuntimeError("cannot load " + MAP_PATH)
    for actor in list(actors_sub.get_all_level_actors()):
        if unreal.Name(TAG) in actor.tags:
            actors_sub.destroy_actor(actor)

    starts = [a for a in actors_sub.get_all_level_actors() if isinstance(a, unreal.PlayerStart)]
    origin = starts[0].get_actor_location() if starts else unreal.Vector(300.0, 0.0, 110.0)
    char_z = origin.z            # capsule centre height (same as Bhai / Gupta)
    ground_z = origin.z - 92.0   # floor under the PlayerStart
    bhai = next((a for a in actors_sub.get_all_level_actors() if a.get_actor_label() == "HV_Bhai"), None)

    def spawn(cls, label, x, y, z, yaw):
        actor = actors_sub.spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, yaw))
        actor.set_editor_property("tags", [unreal.Name(TAG)])
        actor.set_actor_label(label)
        log("spawned {} at ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f}".format(label, x, y, z, yaw))
        return actor

    wit_cls = unreal.load_object(None, obj(BP_WIT) + "_C")
    for i, (x, y, yaw) in enumerate(WITNESS_SPOTS):
        w = spawn(wit_cls, "HV_Witness_{}".format(i + 1), x, y, char_z, yaw)
        if i == 1:
            # The second witness is a woman: her runner lines still come from the Aadmi rows (only one runner).
            comp = w.get_component_by_class(unreal.HVWitnessComponent)
            if comp:
                comp.set_editor_property("cower_line", "Wit_Cower")

    spawn(unreal.load_object(None, obj(BP_BOOTH) + "_C"), "HV_PhoneBooth", BOOTH[0], BOOTH[1], ground_z, BOOTH[2])

    points = []
    for i, (x, y) in enumerate(PATROL):
        points.append(spawn(unreal.TargetPoint, "HV_CopPatrol_{}".format(i + 1), x, y, ground_z, 0.0))
    cop = spawn(unreal.load_object(None, obj(BP_COP) + "_C"), "HV_Havaldar", COP[0], COP[1], char_z, COP[2])
    cop.set_editor_property("patrol_points", points)
    cop.set_editor_property("loop_patrol", False)  # ping-pong along the lane

    cp = spawn(unreal.HVCheckpoint, "HV_Checkpoint_AfterHafta", CHECKPOINT_HAFTA[0], CHECKPOINT_HAFTA[1], char_z, CHECKPOINT_HAFTA[2])
    cp.set_editor_property("checkpoint_id", "AfterHafta")
    # Next to Bhai: on the PlayerStart (always a free spot), facing him.
    yaw = starts[0].get_actor_rotation().yaw if starts else 0.0
    if bhai:
        b = bhai.get_actor_location()
        yaw = math.degrees(math.atan2(b.y - origin.y, b.x - origin.x))
    cp = spawn(unreal.HVCheckpoint, "HV_Checkpoint_AfterPistol", origin.x, origin.y, char_z, yaw)
    cp.set_editor_property("checkpoint_id", "AfterPistol")

    level_sub.save_current_level()
    log("L_Lane saved")


table = setup_bark_table()
tuning = setup_tuning(table)
setup_mission_texts()
melee = setup_cop_melee()
setup_blueprints(tuning, melee)
place_level()
log("done")
