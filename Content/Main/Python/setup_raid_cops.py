"""
M5 gaps (Docs/Combat/Plan_M5_Gaps.md): Phase 2 raid-cop assets. Run AFTER the C++ build. Safe to re-run:
existing assets are kept, empty slots are filled, class defaults are refreshed.

  /Game/Main/Data/DA_RaidTuning                       UHVRaidTuning (C++ defaults) + Raid Cop Class; set on BP_HVGameMode
  .../Character/NPC/BP_Cop_Raid                        child of BP_NPC: Police team, AI controller = HVRaidCopAIController,
                                                       gun = DA_Weapon_Pistol_Cop (the Phase 1b cop pistol asset, 10 dmg)
  .../Weapons/DA_Weapon_Pistol_Gang                    damage put back to the player's pistol damage: the ally damage
                                                       scale is now DA_GangTuning.FollowerDamageScale (0.5), so halving the
                                                       gun asset as well would give 0.25.
It does NOT touch Phase 1b (BP_Cop, BT_Cop, DA_PoliceTuning).

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Result also written to <Project>/Saved/RaidCops.txt.
"""
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

DATA_DIR = "/Game/Main/Data"
DA_PKG = DATA_DIR + "/DA_RaidTuning"
NPC_DIR = "/Game/Main/Blueprint/Character/NPC"
PARENT_PKG = NPC_DIR + "/BP_NPC"
RAID_PKG = NPC_DIR + "/BP_Cop_Raid"
RAID = RAID_PKG + ".BP_Cop_Raid"
WEAPON_DIR = "/Game/Main/Blueprint/Data/DataAssets/Weapons"
PISTOL_PKG = WEAPON_DIR + "/DA_Weapon_Pistol"
GANG_PISTOL_PKG = WEAPON_DIR + "/DA_Weapon_Pistol_Gang"
GAMEMODE_PKG = "/Game/Main/Blueprint/Data/Gamemode/BP_HVGameMode"
GAMEMODE = GAMEMODE_PKG + ".BP_HVGameMode"

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "RaidCops.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVRAID " + line)
            print("HVRAID " + line)
            LINES.append(line)


def find_asset(name):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in reg.get_assets_by_path("/Game/Main", recursive=True):
        if str(data.asset_name) == name:
            return str(data.package_name)
    return None


def fix_gang_pistol():
    """Followers' damage is scaled in C++ now (DA_GangTuning.FollowerDamageScale): un-halve the gang pistol asset."""
    if not (EAL.does_asset_exist(PISTOL_PKG) and EAL.does_asset_exist(GANG_PISTOL_PKG)):
        log("gang pistol / player pistol not found - nothing to fix")
        return
    pistol = unreal.load_asset(PISTOL_PKG)
    gang = unreal.load_asset(GANG_PISTOL_PKG)
    full = pistol.get_editor_property("damage")
    now = gang.get_editor_property("damage")
    if abs(now - full * 0.5) < 0.01:
        gang.set_editor_property("damage", full)
        EAL.save_loaded_asset(gang)
        log("{} damage {} -> {} (ally x0.5 now comes from DA_GangTuning.FollowerDamageScale)".format(GANG_PISTOL_PKG, now, full))
    else:
        log("{} damage is {} (player pistol {}) - left as it is".format(GANG_PISTOL_PKG, now, full))


def setup_raid_bp():
    gun_pkg = find_asset("DA_Weapon_Pistol_Cop") or find_asset("DA_Weapon_Cop")
    if not gun_pkg:
        log("WARNING: no cop pistol asset (DA_Weapon_Pistol_Cop) found - BP_Cop_Raid has no gun; run setup_police_v2.py first")
    if not EAL.does_asset_exist(RAID_PKG):
        parent = unreal.load_asset(PARENT_PKG)
        if not parent:
            log("ERROR: cannot load " + PARENT_PKG)
            return None
        log(BE.create_blueprint(RAID_PKG, parent.generated_class().get_path_name()))
    else:
        log(RAID_PKG + " exists - defaults refreshed")
    log(BE.set_class_default(RAID, "AIControllerClass", "/Script/GTAIndia.HVRaidCopAIController"))
    log(BE.set_class_default(RAID, "AutoPossessAI", "PlacedInWorldOrSpawned"))
    log(BE.set_class_default(RAID, "Team", "Police"))
    log(BE.set_class_default(RAID, "DisplayName", 'INVTEXT("Police")'))
    log(BE.set_class_default(RAID, "bSelfDefense", "False"))  # the raid brain handles being hit itself
    if gun_pkg:
        log(BE.set_class_default(RAID, "GunData", "{0}.{1}".format(gun_pkg, gun_pkg.split("/")[-1])))
    log(BE.compile_and_save(RAID))
    return unreal.load_asset(RAID_PKG)


def setup_tuning(raid_bp):
    if EAL.does_asset_exist(DA_PKG):
        da = unreal.load_asset(DA_PKG)
        log(DA_PKG + " exists - kept (empty slots filled)")
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVRaidTuning)
        da = TOOLS.create_asset("DA_RaidTuning", DATA_DIR, unreal.HVRaidTuning, factory)
        log("created " + DA_PKG)
    if raid_bp and not da.get_editor_property("raid_cop_class"):
        da.set_editor_property("raid_cop_class", raid_bp.generated_class())
    EAL.save_loaded_asset(da)

    bp = unreal.load_asset(GAMEMODE_PKG)
    cdo = unreal.get_default_object(bp.generated_class())
    if cdo.get_editor_property("raid_tuning"):
        log("BP_HVGameMode.RaidTuning already set - kept")
        return
    log(BE.set_class_default(GAMEMODE, "RaidTuning", DA_PKG + ".DA_RaidTuning"))
    log(BE.compile_and_save(GAMEMODE))


try:
    fix_gang_pistol()
    raid = setup_raid_bp()
    setup_tuning(raid)
    log("done")
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
