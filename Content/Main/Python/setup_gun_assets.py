"""
M3 gun assets. Run AFTER the C++ build (editor closed, or the editor's Python console). Re-runnable, add-only.

Creates / updates:
  /Game/Main/Data/Weapons/DA_Weapon_Pistol          UHVGunDataAsset (stats; created once, YOUR edits are kept on re-run)
  /Game/Main/Blueprint/Weapons/BP_Weapon_Pistol     child of AHVWeaponBase  (set the mesh + FX in its events, see Docs/Weapons/Handover.md)
  /Game/Main/Blueprint/Weapons/BP_Pickup_Pistol     child of AHVWeaponPickup (set the static mesh)
  DA_Weapon_Pistol.WeaponClass / PickupClass        -> the two Blueprints
  DA_Weapons "Pistol" row .GunData                  -> DA_Weapon_Pistol

No art is created or modified (no meshes, particles, sounds, anims): those need your approval and the Fab pack.
Results are also written to <Project>/Saved/GunSetup.txt.

UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   close the BP tabs first, then Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_gun_assets.py"
"""
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

DATA_DIR = "/Game/Main/Data/Weapons"
BP_DIR = "/Game/Main/Blueprint/Weapons"
DA_GUN = DATA_DIR + "/DA_Weapon_Pistol"
BP_WEAPON = BP_DIR + "/BP_Weapon_Pistol"
BP_PICKUP = BP_DIR + "/BP_Pickup_Pistol"
DA_WEAPONS = "/Game/Main/Data/Gameplay/DA_Weapons"

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "GunSetup.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVGUN " + line)
            print("HVGUN " + line)
            LINES.append(line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def ensure_gun_data():
    if EAL.does_asset_exist(DA_GUN):
        log("DA_Weapon_Pistol exists; keeping your values")
        return unreal.load_asset(DA_GUN)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.HVGunDataAsset)
    da = TOOLS.create_asset("DA_Weapon_Pistol", DATA_DIR, unreal.HVGunDataAsset, factory)
    # Plan v4 6.3 / 7 defaults (the C++ defaults already match; set the identity explicitly).
    da.set_editor_property("weapon_id", "Pistol")
    da.set_editor_property("overlay_state", unreal.ALS_OverlayState.PISTOL_ONE_HANDED)
    da.set_editor_property("allow_single", True)
    da.set_editor_property("allow_auto", True)
    da.set_editor_property("allow_burst", False)
    da.set_editor_property("default_fire_mode", unreal.HVFireMode.SINGLE)
    EAL.save_loaded_asset(da)
    log("created " + DA_GUN)
    return da


def ensure_bp(path, parent):
    if EAL.does_asset_exist(path):
        log(path.split("/")[-1] + " exists")
        return
    log(BE.create_blueprint(obj(path), parent))


def run():
    da = ensure_gun_data()
    ensure_bp(BP_WEAPON, "/Script/GTAIndia.HVWeaponBase")
    ensure_bp(BP_PICKUP, "/Script/GTAIndia.HVWeaponPickup")

    # Data asset -> Blueprint classes.
    weapon_cls = unreal.load_object(None, obj(BP_WEAPON) + "_C")
    pickup_cls = unreal.load_object(None, obj(BP_PICKUP) + "_C")
    da.set_editor_property("weapon_class", weapon_cls)
    da.set_editor_property("pickup_class", pickup_cls)
    EAL.save_loaded_asset(da)
    log("DA_Weapon_Pistol: WeaponClass={} PickupClass={}".format(weapon_cls, pickup_cls))

    # Blueprints -> data asset.
    log(BE.set_class_default(obj(BP_WEAPON), "GunData", obj(DA_GUN)))
    log(BE.compile_and_save(obj(BP_WEAPON)))
    log(BE.set_class_default(obj(BP_PICKUP), "GunData", obj(DA_GUN)))
    log(BE.compile_and_save(obj(BP_PICKUP)))

    # Wheel list: the Pistol row points at the gun asset.
    wheel = unreal.load_asset(DA_WEAPONS)
    rows = list(wheel.get_editor_property("weapons"))
    found = False
    for row in rows:
        if str(row.get_editor_property("id")) == "Pistol":
            row.set_editor_property("gun_data", da)
            found = True
    if not found:
        e = unreal.HVWeaponEntry()
        e.set_editor_property("id", "Pistol")
        e.set_editor_property("display_name", "Pistol")
        e.set_editor_property("kind", unreal.HVWeaponKind.RANGED)
        e.set_editor_property("overlay_state", unreal.ALS_OverlayState.PISTOL_ONE_HANDED)
        e.set_editor_property("gun_data", da)
        rows.append(e)
        log("DA_Weapons had no Pistol row: added one")
    wheel.set_editor_property("weapons", rows)
    EAL.save_loaded_asset(wheel)
    log("DA_Weapons: Pistol.GunData = DA_Weapon_Pistol")

    for r in wheel.get_editor_property("weapons"):
        log("check DA_Weapons row {} -> gun_data {}".format(r.get_editor_property("id"), r.get_editor_property("gun_data")))


try:
    run()
    log("done")
except Exception as exc:  # noqa: BLE001 - report instead of dying silently
    log("FAILED: {}".format(exc))
    raise
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
