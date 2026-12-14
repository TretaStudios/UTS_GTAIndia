"""
Phase 1 mission assets (Docs/Mission/Architecture.md). Run AFTER the C++ build (editor closed, or the editor's
Python console). Safe to re-run: existing assets are kept; defaults and the dialogue table are re-applied.

Creates / updates:
  Data/Input/Action/IA_Interact, IA_Punch              input actions, added to IMC_HV (E / gamepad bottom, LMB / F / gamepad right)
  /Game/Main/Data/DT_Dialogue_Phase1                   DataTable (row struct FHVDialogueLine), filled from Dialogue_Phase1.json (UTF-8)
  /Game/Main/Data/DA_MissionPhase1                     mission steps + money + surrender fraction + dialogue table
  Blueprint/Character/NPC/BP_Bhai, BP_Shopkeeper       copies of BP_NPC reparented to AHVNPCCharacter / AHVShopkeeper (+ UHVDialogueComponent, since the 2026-11-26 hierarchy refactor)
  BP_HVGameMode.MissionData = DA_MissionPhase1
  BP_HVPlayerController.InteractAction / PunchAction

UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_mission_assets.py"
"""
import io
import os

import unreal

BE = unreal.BlueprintEditTools
AB = unreal.AnimBlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

BP_DIR = "/Game/Main/Blueprint"
INPUT_DIR = BP_DIR + "/Data/Input"
IMC = INPUT_DIR + "/IMC/IMC_HV"
NPC_DIR = BP_DIR + "/Character/NPC"
BP_NPC = NPC_DIR + "/BP_NPC"
BP_BHAI = NPC_DIR + "/BP_Bhai"
BP_SHOP = NPC_DIR + "/BP_Shopkeeper"
CONTROLLER = BP_DIR + "/Data/PlayerController/BP_HVPlayerController"
GAMEMODE = BP_DIR + "/Data/Gamemode/BP_HVGameMode"
DATA_DIR = "/Game/Main/Data"
DT_PKG = DATA_DIR + "/DT_Dialogue_Phase1"
DA_PKG = DATA_DIR + "/DA_MissionPhase1"

JSON_PATH = os.path.join(unreal.Paths.project_content_dir(), "Main", "Data", "Dialogue_Phase1.json")

# Input actions -> keys. Keyboard for PIE, gamepad keys so touch-interface style devices can send them.
ACTIONS = {
    # E/Q/G are the user's debug appearance keys in IMC_HV, so Interact is F (and Punch is the left mouse button).
    "IA_Interact": ["F", "Gamepad_FaceButton_Bottom"],
    "IA_Punch": ["LeftMouseButton", "Gamepad_FaceButton_Right"],
}

# Mission steps (objective text is Hinglish from Dialogue_Draft.md; the stub steps are English placeholders).
# step id, objective, complete-on event, next step
STEPS = [
    ("TalkToBhai", "Bhai se baat karo", "Mission_AcceptHafta", "CollectHafta"),
    ("CollectHafta", "Kirana dukaan se hafta vasool karo", "Hafta_Collected", "ReturnToBhai"),
    ("ReturnToBhai", "Bhai ke paas wapas jao", "Mission_HaftaComplete", "WaitForNight"),
    ("WaitForNight", "Raat ka intezaar karo", "Raid_Start", "GangWar"),
    ("GangWar", "Gang war (Phase 2 - coming later)", "Raid_Complete", "Complete"),
    ("Complete", "Mission complete", "None", "None"),
    ("Failed", "Mission failed", "None", "None"),
]

# BP_Bhai / BP_Shopkeeper: StepId -> dialogue row. (UE text format for a TMap of FName -> FName.)
BHAI_ROWS = '(("TalkToBhai","Bhai_01"),("CollectHafta","Bhai_Idle"),("ReturnToBhai","Bhai_R1"))'
SHOP_ROWS = '(("CollectHafta","Shop_01"),("ReturnToBhai","Shop_Idle"),("WaitForNight","Shop_Idle"))'


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVMISSION " + line)
            print("HVMISSION " + line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def make_key(name):
    key = unreal.Key()
    key.set_editor_property("key_name", name)
    return key


def ensure_asset(name, folder, cls, factory):
    path = "{}/{}".format(folder, name)
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    asset = TOOLS.create_asset(name, folder, cls, factory)
    log("created " + path)
    return asset


def setup_input():
    actions = {}
    for name in ACTIONS:
        ia = ensure_asset(name, INPUT_DIR + "/Action", unreal.InputAction, unreal.InputAction_Factory())
        ia.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
        EAL.save_loaded_asset(ia)
        actions[name] = ia
    imc = unreal.load_asset(IMC)
    # Add-only: keep whatever the user already mapped in IMC_HV.
    mapped = set()
    for mapping in imc.get_editor_property("mappings"):
        action = mapping.get_editor_property("action")
        if action:
            mapped.add(action.get_name())
    for name, keys in ACTIONS.items():
        if name in mapped:
            log(name + " already mapped in IMC_HV; leaving it")
            continue
        for key in keys:
            imc.map_key(actions[name], make_key(key))
        log("IMC_HV: {} = {}".format(name, "/".join(keys)))
    imc.modify()
    log("IMC_HV saved: {}".format(EAL.save_asset(IMC, only_if_is_dirty=False)))


def setup_dialogue_table():
    struct = unreal.HVDialogueLine.static_struct()
    if EAL.does_asset_exist(DT_PKG):
        dt = unreal.load_asset(DT_PKG)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", struct)
        dt = TOOLS.create_asset("DT_Dialogue_Phase1", DATA_DIR, unreal.DataTable, factory)
        log("created " + DT_PKG)
    with io.open(JSON_PATH, "r", encoding="utf-8") as handle:
        text = handle.read()
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, text, struct)
    log("dialogue import ok: {} (details in the log above)".format(ok))
    EAL.save_loaded_asset(dt)
    # UTF-8 check: the rupee sign and the ellipsis must survive the import.
    lines = unreal.DataTableFunctionLibrary.get_data_table_column_as_string(dt, "Line")
    log("rows: {}".format(len(lines)))
    for line in lines:
        if "2000" in line:
            log("check: " + ascii(line))
    return dt


def setup_data_asset(dt):
    if EAL.does_asset_exist(DA_PKG):
        da = unreal.load_asset(DA_PKG)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVMissionDataAsset)
        da = TOOLS.create_asset("DA_MissionPhase1", DATA_DIR, unreal.HVMissionDataAsset, factory)
        log("created " + DA_PKG)
    steps = []
    for step_id, objective, event, nxt in STEPS:
        step = unreal.HVMissionStep()
        step.set_editor_property("step_id", step_id)
        step.set_editor_property("objective_text", objective)
        step.set_editor_property("complete_on_event", event)
        step.set_editor_property("next_step_id", nxt)
        steps.append(step)
    da.set_editor_property("steps", steps)
    da.set_editor_property("first_step_id", "TalkToBhai")
    da.set_editor_property("start_money", 300)
    da.set_editor_property("hafta_amount", 2000)
    da.set_editor_property("surrender_health_fraction", 0.3)
    da.set_editor_property("dialogue_table", dt)
    EAL.save_loaded_asset(da)
    log("DA_MissionPhase1 ready ({} steps)".format(len(steps)))
    return da


def duplicate(src_pkg, dst_pkg):
    if EAL.does_asset_exist(dst_pkg):
        log(dst_pkg + " exists; keeping it")
        return
    log(AB.duplicate_asset(obj(src_pkg), dst_pkg))


def setup_npc(pkg, parent_class, team, color, rows):
    duplicate(BP_NPC, pkg)
    bp = obj(pkg)
    log(BE.reparent_blueprint(bp, parent_class))
    log(BE.set_class_default(bp, "Team", team))
    log(BE.set_class_default(bp, "TeamColor", color))
    # Talk lives in a UHVDialogueComponent now (AHVMissionNPC is gone). add_component is a no-op error if it exists.
    log(BE.add_component(bp, "/Script/GTAIndia.HVDialogueComponent", "DialogueComponent"))
    log(BE.set_component_default(bp, "DialogueComponent", "StepDialogueRows", rows))
    log(BE.set_component_default(bp, "DialogueComponent", "PromptText", 'INVTEXT("Baat karo")'))
    log(BE.compile_and_save(bp))
    # Read it back: the map text format is the one thing that may need a manual fix.
    cls = unreal.load_object(None, bp + "_C")
    cdo = unreal.get_default_object(cls)
    log("{} ready (dialogue values: read them back with export_character_state.py)".format(pkg.split("/")[-1]))


def setup_blueprints():
    setup_npc(BP_BHAI, "/Script/GTAIndia.HVNPCCharacter", "Gang", "(R=0.35,G=0.10,B=0.45,A=1.0)", BHAI_ROWS)
    setup_npc(BP_SHOP, "/Script/GTAIndia.HVShopkeeper", "Civilian", "(R=0.75,G=0.65,B=0.30,A=1.0)", SHOP_ROWS)

    log(BE.set_class_default(obj(GAMEMODE), "MissionData", obj(DA_PKG)))
    log(BE.compile_and_save(obj(GAMEMODE)))

    log(BE.set_class_default(obj(CONTROLLER), "InteractAction", obj(INPUT_DIR + "/Action/IA_Interact")))
    log(BE.set_class_default(obj(CONTROLLER), "PunchAction", obj(INPUT_DIR + "/Action/IA_Punch")))
    log(BE.compile_and_save(obj(CONTROLLER)))


setup_input()
table = setup_dialogue_table()
setup_data_asset(table)
setup_blueprints()
log("done")
