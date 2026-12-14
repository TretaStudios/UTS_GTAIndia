"""
Ammo drops (gang war) set-up. Run AFTER the C++ build. Re-runnable: an existing DA_AmmoDrops is kept (your tuning stays).

  - /Game/Main/Data/DA_AmmoDrops (UHVAmmoDropTuning), C++ defaults (Pistol 6-12 rounds, 50 %, pool 3)
  - DA_RaidEncounter -> Ammo Drops = DA_AmmoDrops

No art is created: the box is the engine cube placeholder from AHVAmmoPickup's C++ constructor.

Editor open: Output Log -> Python -> exec(open(r"<this file>").read())
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

DATA_DIR = "/Game/Main/Data"
DA_DROPS = DATA_DIR + "/DA_AmmoDrops"
DA_RAID = DATA_DIR + "/DA_RaidEncounter"


def log(text):
    unreal.log("HVAMMO " + str(text))
    print("HVAMMO " + str(text))


drops = unreal.load_asset(DA_DROPS) if EAL.does_asset_exist(DA_DROPS) else None
if drops is None:
    drops = TOOLS.create_asset("DA_AmmoDrops", DATA_DIR, unreal.HVAmmoDropTuning, None)
    log("created " + DA_DROPS)
    EAL.save_loaded_asset(drops)
else:
    log("kept existing " + DA_DROPS)

raid = unreal.load_asset(DA_RAID)
if raid is None:
    log("WARNING: " + DA_RAID + " not found - run setup_raid_encounter.py first, then this again.")
else:
    raid.set_editor_property("ammo_drops", drops)
    EAL.save_loaded_asset(raid)
    log("DA_RaidEncounter.AmmoDrops = DA_AmmoDrops")

log("done")
