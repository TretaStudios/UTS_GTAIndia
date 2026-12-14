"""
Cover v2 step F (Docs/Combat/Plan_Cover_v2.md): Bhai's gang roles. Safe to re-run.

  DT_Barks_Gang   re-imported from Content/Main/Data/Barks_Gang.json (adds Gang_Grudge / Gang_BhaiAttacked / Gang_Forget)
  BP_NPC_Gang     AI controller = HVGangAIController, Gang Role = Guard, Team = Gang, gun = DA_Weapon_Pistol_Gang if empty
                  (Bhai's bodyguards placed in the level are instances of it)
  BP_Gang_Ally    Gang Role = Follower (child of BP_NPC_Gang, so it must say so itself)
  BP_MoneyBhai    Gang Role = Boss, Team = Gang (his own AI controller and dialogue are NOT changed)

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Result also written to <Project>/Saved/GangRoles.txt.
"""
import io
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary

DT_PKG = "/Game/Main/Data/DT_Barks_Gang"
JSON_PATH = os.path.join(unreal.Paths.project_content_dir(), "Main", "Data", "Barks_Gang.json")
GANG_DIR = "/Game/Main/Blueprint/Character/NPC/Gang"
GANG_PISTOL = "/Game/Main/Blueprint/Data/DataAssets/Weapons/DA_Weapon_Pistol_Gang.DA_Weapon_Pistol_Gang"
GANG_CONTROLLER = "/Script/GTAIndia.HVGangAIController"

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "GangRoles.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVGANGROLE " + line)
            print("HVGANGROLE " + line)
            LINES.append(line)


def cdo_of(name):
    bp = unreal.load_asset(GANG_DIR + "/" + name)
    if not bp:
        log("ERROR: cannot load {}/{}".format(GANG_DIR, name))
        return None, None
    return GANG_DIR + "/" + name + "." + name, unreal.get_default_object(bp.generated_class())


def describe(name):
    path, cdo = cdo_of(name)
    if not cdo:
        return
    controller = cdo.get_editor_property("ai_controller_class")
    gun = cdo.get_editor_property("gun_data")
    log("  {}: role {}, team {}, controller {}, gun {}".format(
        name, cdo.get_editor_property("gang_role"), cdo.get_editor_property("team"),
        controller.get_name() if controller else "None", gun.get_name() if gun else "None"))


def reimport_barks():
    dt = unreal.load_asset(DT_PKG)
    if not dt:
        log("ERROR: {} missing - run setup_gang_allies.py first".format(DT_PKG))
        return
    with io.open(JSON_PATH, "r", encoding="utf-8") as handle:
        text = handle.read()
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, text, unreal.HVDialogueLine.static_struct())
    EAL.save_loaded_asset(dt)
    log("barks re-import ok: {}".format(ok))


def setup_guard():
    path, cdo = cdo_of("BP_NPC_Gang")
    if not cdo:
        return
    log(BE.set_class_default(path, "AIControllerClass", GANG_CONTROLLER))
    log(BE.set_class_default(path, "AutoPossessAI", "PlacedInWorldOrSpawned"))
    log(BE.set_class_default(path, "GangRole", "Guard"))
    log(BE.set_class_default(path, "Team", "Gang"))
    if not cdo.get_editor_property("gun_data"):
        log(BE.set_class_default(path, "GunData", GANG_PISTOL))  # "always guns"
    log(BE.compile_and_save(path))


def setup_follower():
    path, cdo = cdo_of("BP_Gang_Ally")
    if not cdo:
        return
    log(BE.set_class_default(path, "GangRole", "Follower"))
    log(BE.compile_and_save(path))


def setup_boss():
    path, cdo = cdo_of("BP_MoneyBhai")
    if not cdo:
        return
    if not hasattr(cdo, "gang_role") and "gang_role" not in dir(cdo):
        log("ERROR: BP_MoneyBhai is not an HVNPCCharacter (no Gang Role) - set it by hand")
        return
    old_team = cdo.get_editor_property("team")
    log(BE.set_class_default(path, "GangRole", "Boss"))
    log(BE.set_class_default(path, "Team", "Gang"))
    log("BP_MoneyBhai team was {} -> Gang (the player's hits count as friendly fire)".format(old_team))
    log(BE.compile_and_save(path))


try:
    reimport_barks()
    setup_guard()
    setup_follower()
    setup_boss()
    log("after:")
    for bp_name in ("BP_NPC_Gang", "BP_Gang_Ally", "BP_MoneyBhai"):
        describe(bp_name)
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
