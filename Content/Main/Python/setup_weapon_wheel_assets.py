"""
Weapon wheel assets. Run AFTER the C++ build (editor closed, or the editor's Python console). Re-runnable.

Creates / updates:
  Data/Input/Action/IA_WeaponWheel      boolean input action, added to IMC_HV (Tab / gamepad left shoulder) - add-only
  /Game/Main/Data/DA_Weapons            weapon list in WHEEL ORDER: Fists (row 0), Pistol. Kept if it already has rows.
  BP_HVPlayer.InventoryComponent.WeaponData = DA_Weapons
  BP_HVPlayerController.WeaponWheelAction   = IA_WeaponWheel

Results are also written to <Project>/Saved/WeaponWheelSetup.txt (the headless Python log is silent).

UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_weapon_wheel_assets.py"
"""
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

BP_DIR = "/Game/Main/Blueprint"
INPUT_DIR = BP_DIR + "/Data/Input"
IMC = INPUT_DIR + "/IMC/IMC_HV"
PLAYER_BP = BP_DIR + "/Character/Player/BP_HVPlayer"
CONTROLLER = BP_DIR + "/Data/PlayerController/BP_HVPlayerController"
DATA_DIR = "/Game/Main/Data"
DA_PKG = DATA_DIR + "/DA_Weapons"

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "WeaponWheelSetup.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVWHEEL " + line)
            print("HVWHEEL " + line)
            LINES.append(line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def make_key(name):
    key = unreal.Key()
    key.set_editor_property("key_name", name)
    return key


def setup_input():
    path = INPUT_DIR + "/Action/IA_WeaponWheel"
    if EAL.does_asset_exist(path):
        ia = unreal.load_asset(path)
    else:
        ia = TOOLS.create_asset("IA_WeaponWheel", INPUT_DIR + "/Action", unreal.InputAction, unreal.InputAction_Factory())
        log("created " + path)
    ia.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
    EAL.save_loaded_asset(ia)

    imc = unreal.load_asset(IMC)
    mapped = set()
    for mapping in imc.get_editor_property("mappings"):
        action = mapping.get_editor_property("action")
        if action:
            mapped.add(action.get_name())
    if "IA_WeaponWheel" in mapped:
        log("IA_WeaponWheel already mapped in IMC_HV; leaving it")
    else:
        for key in ("Tab", "Gamepad_LeftShoulder"):
            imc.map_key(ia, make_key(key))
        imc.modify()
        log("IMC_HV: IA_WeaponWheel = Tab / Gamepad_LeftShoulder")
    log("IMC_HV saved: {}".format(EAL.save_asset(IMC, only_if_is_dirty=False)))


def entry(wid, name, kind, overlay, mag=0, reserve=0, hide_ammo=False):
    e = unreal.HVWeaponEntry()
    e.set_editor_property("id", wid)
    e.set_editor_property("display_name", name)
    e.set_editor_property("kind", kind)
    e.set_editor_property("overlay_state", overlay)
    e.set_editor_property("magazine_size", mag)
    e.set_editor_property("start_reserve_ammo", reserve)
    e.set_editor_property("hide_ammo", hide_ammo)
    return e


def setup_weapons():
    if EAL.does_asset_exist(DA_PKG):
        da = unreal.load_asset(DA_PKG)
        if len(da.get_editor_property("weapons")) > 0:
            log("DA_Weapons exists; keeping your rows")
            return da
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVWeaponDataAsset)
        da = TOOLS.create_asset("DA_Weapons", DATA_DIR, unreal.HVWeaponDataAsset, factory)
        log("created " + DA_PKG)
    rows = [
        # Fists: melee data empty = keep the player's own DA_Melee_Player.
        entry("Fists", "Fists", unreal.HVWeaponKind.MELEE, unreal.ALS_OverlayState.DEFAULT, hide_ammo=True),
        entry("Pistol", "Pistol", unreal.HVWeaponKind.RANGED, unreal.ALS_OverlayState.PISTOL_ONE_HANDED, mag=12, reserve=60),
    ]
    da.set_editor_property("weapons", rows)
    EAL.save_loaded_asset(da)
    log("DA_Weapons ready ({} rows)".format(len(rows)))
    return da


def assign():
    log(BE.set_component_default(obj(PLAYER_BP), "InventoryComponent", "WeaponData", obj(DA_PKG)))
    log(BE.compile_and_save(obj(PLAYER_BP)))
    log(BE.set_class_default(obj(CONTROLLER), "WeaponWheelAction", obj(INPUT_DIR + "/Action/IA_WeaponWheel")))
    log(BE.compile_and_save(obj(CONTROLLER)))

    # Read back so a silent failure is visible.
    cls = unreal.load_object(None, obj(PLAYER_BP) + "_C")
    cdo = unreal.get_default_object(cls)
    inv = cdo.get_editor_property("inventory_component")
    log("check BP_HVPlayer InventoryComponent.WeaponData -> {}".format(inv.get_editor_property("weapon_data") if inv else "no component"))
    ccls = unreal.load_object(None, obj(CONTROLLER) + "_C")
    log("check BP_HVPlayerController.WeaponWheelAction -> {}".format(unreal.get_default_object(ccls).get_editor_property("weapon_wheel_action")))


try:
    setup_input()
    setup_weapons()
    assign()
    log("done")
except Exception as exc:  # noqa: BLE001 - report instead of dying silently
    log("FAILED: {}".format(exc))
    raise
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
