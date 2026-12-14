"""
Cover v2 step D (Docs/Combat/Plan_Cover_v2.md): gang ally assets. Safe to re-run: existing assets are kept,
empty slots are filled, the bark table is re-imported from the JSON.

  /Game/Main/Data/DT_Barks_Gang          DataTable (FHVDialogueLine) from Content/Main/Data/Barks_Gang.json (UTF-8)
  /Game/Main/Data/DA_GangTuning          UHVGangTuning (C++ defaults) + Bark Table + Ally Class; set on BP_HVGameMode
  .../DataAssets/Weapons/DA_Weapon_Pistol_Gang   copy of DA_Weapon_Pistol, HALF damage (allies help, you get the kills)
  .../Character/NPC/Gang/BP_Gang_Ally    child of BP_NPC_Gang, AI controller = HVGangAIController, gun = the above

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Result also written to <Project>/Saved/GangAllies.txt.
"""
import io
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

DATA_DIR = "/Game/Main/Data"
DT_PKG = DATA_DIR + "/DT_Barks_Gang"
DA_PKG = DATA_DIR + "/DA_GangTuning"
JSON_PATH = os.path.join(unreal.Paths.project_content_dir(), "Main", "Data", "Barks_Gang.json")
WEAPON_DIR = "/Game/Main/Blueprint/Data/DataAssets/Weapons"
PISTOL_PKG = WEAPON_DIR + "/DA_Weapon_Pistol"
GANG_PISTOL_PKG = WEAPON_DIR + "/DA_Weapon_Pistol_Gang"
GANG_DIR = "/Game/Main/Blueprint/Character/NPC/Gang"
PARENT_PKG = GANG_DIR + "/BP_NPC_Gang"
ALLY_PKG = GANG_DIR + "/BP_Gang_Ally"
ALLY = ALLY_PKG + ".BP_Gang_Ally"
GAMEMODE_PKG = "/Game/Main/Blueprint/Data/Gamemode/BP_HVGameMode"
GAMEMODE = GAMEMODE_PKG + ".BP_HVGameMode"

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "GangAllies.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVGANG " + line)
            print("HVGANG " + line)
            LINES.append(line)


def setup_barks():
    struct = unreal.HVDialogueLine.static_struct()
    if EAL.does_asset_exist(DT_PKG):
        dt = unreal.load_asset(DT_PKG)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", struct)
        dt = TOOLS.create_asset("DT_Barks_Gang", DATA_DIR, unreal.DataTable, factory)
        log("created " + DT_PKG)
    with io.open(JSON_PATH, "r", encoding="utf-8") as handle:
        text = handle.read()
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, text, struct)
    EAL.save_loaded_asset(dt)
    log("barks import ok: {}".format(ok))
    return dt


def setup_gang_pistol():
    if EAL.does_asset_exist(GANG_PISTOL_PKG):
        log(GANG_PISTOL_PKG + " exists - kept")
        return unreal.load_asset(GANG_PISTOL_PKG)
    gun = EAL.duplicate_asset(PISTOL_PKG, GANG_PISTOL_PKG)
    if not gun:
        log("ERROR: could not copy " + PISTOL_PKG)
        return None
    damage = gun.get_editor_property("damage")
    gun.set_editor_property("damage", damage * 0.5)
    EAL.save_loaded_asset(gun)
    log("created {} (damage {} -> {})".format(GANG_PISTOL_PKG, damage, damage * 0.5))
    return gun


def setup_ally_bp(gun):
    if not EAL.does_asset_exist(ALLY_PKG):
        parent = unreal.load_asset(PARENT_PKG)
        if not parent:
            log("ERROR: cannot load " + PARENT_PKG)
            return
        log(BE.create_blueprint(ALLY_PKG, parent.generated_class().get_path_name()))
    else:
        log(ALLY_PKG + " exists - defaults refreshed")
    log(BE.set_class_default(ALLY, "AIControllerClass", "/Script/GTAIndia.HVGangAIController"))
    log(BE.set_class_default(ALLY, "AutoPossessAI", "PlacedInWorldOrSpawned"))
    if gun:
        log(BE.set_class_default(ALLY, "GunData", GANG_PISTOL_PKG + "." + GANG_PISTOL_PKG.split("/")[-1]))
    log(BE.compile_and_save(ALLY))


def setup_tuning(dt):
    if EAL.does_asset_exist(DA_PKG):
        da = unreal.load_asset(DA_PKG)
        log(DA_PKG + " exists - kept (empty slots filled)")
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVGangTuning)
        da = TOOLS.create_asset("DA_GangTuning", DATA_DIR, unreal.HVGangTuning, factory)
        log("created " + DA_PKG)
    if not da.get_editor_property("bark_table"):
        da.set_editor_property("bark_table", dt)
    ally_class = unreal.load_asset(ALLY_PKG)
    if ally_class and not da.get_editor_property("ally_class"):
        da.set_editor_property("ally_class", ally_class.generated_class())
    EAL.save_loaded_asset(da)

    bp = unreal.load_asset(GAMEMODE_PKG)
    cdo = unreal.get_default_object(bp.generated_class())
    if cdo.get_editor_property("gang_tuning"):
        log("BP_HVGameMode.GangTuning already set - kept")
        return
    log(BE.set_class_default(GAMEMODE, "GangTuning", DA_PKG + ".DA_GangTuning"))
    log(BE.compile_and_save(GAMEMODE))


try:
    table = setup_barks()
    pistol = setup_gang_pistol()
    setup_ally_bp(pistol)
    setup_tuning(table)
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
