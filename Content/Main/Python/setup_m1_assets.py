"""
M1 asset setup (HAFTA_POC_PLAN_v4.md section 8, M1) - run with the editor CLOSED, after the C++ build.

Creates in /Game/Main/Blueprint (the user's existing folder):
  Data/IA_HV_CycleShirt, IA_HV_CycleHeadgear, IA_HV_ToggleFaceCover, IMC_HV   (debug appearance keys)
  BP_HVPlayer            duplicate of ALS_CharacterBP -> reparented to AHVPlayerCharacter, Debug+Mantle components removed,
                         mesh anim class -> /Game/Main/Anims/ABP_HVPlayer, placeholder helmet/cap/gamchha meshes
  BP_HVPlayerController  duplicate of ALS_Player_Controller -> reparented to AHVPlayerController (keeps ALS IMCs + camera)
  BP_HVGameMode          duplicate of ALS_GameMode_SP -> reparented to AHVGameMode, pawn/controller = the two above

Safe to re-run: duplicates are skipped if they already exist (never overwritten); defaults are re-applied.

UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<Project>/Content/Main/Python/setup_m1_assets.py" -unattended -nosplash -nullrhi
"""
import unreal

BE = unreal.BlueprintEditTools
AB = unreal.AnimBlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

BP_DIR = "/Game/Main/Blueprint"
DATA_DIR = BP_DIR + "/Data"
ALS = "/ALSV4_CPP/AdvancedLocomotionV4/Blueprints"

# The user reorganised these on 2026-11-24 (subfolders under Blueprint/).
PLAYER = BP_DIR + "/Character/Player/BP_HVPlayer"
CONTROLLER = BP_DIR + "/Data/PlayerController/BP_HVPlayerController"
GAMEMODE = BP_DIR + "/Data/Gamemode/BP_HVGameMode"
ANIM_CLASS = "/Game/Main/Anims/ABP_HVPlayer.ABP_HVPlayer_C"

# Debug appearance keys: keyboard for PIE, gamepad keys so touch-interface buttons can send them on the phone.
ACTIONS = {
    # F5-F7 (not Q/E/G): ALS's debug context uses Q. F1 (dev menu) is added by setup_devmenu_assets.py.
    "IA_HV_CycleShirt": ["F5", "Gamepad_FaceButton_Top"],
    "IA_HV_CycleHeadgear": ["F6", "Gamepad_FaceButton_Left"],
    "IA_HV_ToggleFaceCover": ["F7", "Gamepad_DPad_Up"],
}


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVSETUP " + line)
            print("HVSETUP " + line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def ensure_asset(name, folder, cls, factory):
    path = "{}/{}".format(folder, name)
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    asset = TOOLS.create_asset(name, folder, cls, factory)
    log("created " + path)
    return asset


def make_key(name):
    key = unreal.Key()
    key.set_editor_property("key_name", name)
    return key


def setup_input():
    actions = {}
    for name in ACTIONS:
        ia = ensure_asset(name, DATA_DIR, unreal.InputAction, unreal.InputAction_Factory())
        ia.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
        EAL.save_loaded_asset(ia)
        actions[name] = ia
    imc = ensure_asset("IMC_HV", DATA_DIR, unreal.InputMappingContext, unreal.InputMappingContext_Factory())
    imc.unmap_all()
    for name, keys in ACTIONS.items():
        for key in keys:
            imc.map_key(actions[name], make_key(key))
    EAL.save_loaded_asset(imc)
    log("IMC_HV mapped: " + ", ".join("{}={}".format(n, "/".join(k)) for n, k in ACTIONS.items()))


def duplicate(src_pkg, dst_pkg):
    if EAL.does_asset_exist(dst_pkg):
        log(dst_pkg + " exists; keeping it")
        return
    log(AB.duplicate_asset(obj(src_pkg), dst_pkg))


def setup_player():
    duplicate(ALS + "/CharacterLogic/ALS_CharacterBP", PLAYER)
    bp = obj(PLAYER)
    log(BE.reparent_blueprint(bp, "/Script/GTAIndia.HVPlayerCharacter"))
    # Mantle traces every jump and the debug component draws/ticks; neither is used in the slice (plan section 3.3).
    log(BE.remove_component(bp, "MantleComponent"))
    log(BE.remove_component(bp, "DebugComponent"))
    log(BE.set_component_default(bp, "CharacterMesh0", "AnimClass", ANIM_CLASS))
    # Placeholder headgear (engine shapes) - tweak the offsets in BP_HVPlayer > Hafta|Appearance.
    log(BE.set_class_default(bp, "HelmetMesh", "/Engine/BasicShapes/Sphere.Sphere"))
    log(BE.set_class_default(bp, "HelmetOffset", "(Rotation=(X=0,Y=0,Z=0,W=1),Translation=(X=12,Y=2,Z=0),Scale3D=(X=0.27,Y=0.27,Z=0.25))"))
    log(BE.set_class_default(bp, "CapMesh", "/Engine/BasicShapes/Sphere.Sphere"))
    log(BE.set_class_default(bp, "CapOffset", "(Rotation=(X=0,Y=0,Z=0,W=1),Translation=(X=17,Y=2,Z=0),Scale3D=(X=0.10,Y=0.26,Z=0.24))"))
    log(BE.set_class_default(bp, "FaceCoverMesh", "/Engine/BasicShapes/Cube.Cube"))
    log(BE.set_class_default(bp, "FaceCoverOffset", "(Rotation=(X=0,Y=0,Z=0,W=1),Translation=(X=2,Y=10,Z=0),Scale3D=(X=0.10,Y=0.04,Z=0.19))"))
    log(BE.compile_and_save(bp))


def setup_controller():
    duplicate(ALS + "/CharacterLogic/ALS_Player_Controller", CONTROLLER)
    bp = obj(CONTROLLER)
    log(BE.reparent_blueprint(bp, "/Script/GTAIndia.HVPlayerController"))
    log(BE.set_class_default(bp, "HVInputMappingContext", obj(DATA_DIR + "/IMC_HV")))
    log(BE.set_class_default(bp, "CycleShirtAction", obj(DATA_DIR + "/IA_HV_CycleShirt")))
    log(BE.set_class_default(bp, "CycleHeadgearAction", obj(DATA_DIR + "/IA_HV_CycleHeadgear")))
    log(BE.set_class_default(bp, "ToggleFaceCoverAction", obj(DATA_DIR + "/IA_HV_ToggleFaceCover")))
    log(BE.compile_and_save(bp))


def setup_gamemode():
    duplicate(ALS + "/GameModes/ALS_GameMode_SP", GAMEMODE)
    bp = obj(GAMEMODE)
    log(BE.reparent_blueprint(bp, "/Script/GTAIndia.HVGameMode"))
    log(BE.set_class_default(bp, "DefaultPawnClass", obj(PLAYER) + "_C"))
    log(BE.set_class_default(bp, "PlayerControllerClass", obj(CONTROLLER) + "_C"))
    log(BE.compile_and_save(bp))


setup_input()
setup_player()
setup_controller()
setup_gamemode()
log("done")
