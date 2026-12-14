"""
M3b: own camera + gun stance + montage-driven pistol. Run AFTER the C++ build. Re-runnable.

Does:
  1. /Game/Main/Data/Camera/DA_CameraProfiles (UHVCameraProfileSet, GTA V values) - created once, your edits kept.
  2. BP_HVPlayer: CameraRig.Profiles = DA_CameraProfiles.
  3. BP_HVPlayerController: PlayerCameraManagerClass = PlayerCameraManager (the ALS camera manager is no longer used).
  4. BP_HVPlayer: functions OnUpdateHeldObject / OnUpdateHeldObjectAnimations rewired so ALS never attaches its own
     gun mesh (entry -> ClearHeldObject; the old switch/AttachToHand nodes are removed).
  5. DA_Weapon_Pistol: PistolTwoHanded, attach bone, muzzle offset, fire shake, montages from
     /Game/Main/Anims/Montage/Player/Pistol, notify names (code defaults). BP_Weapon_Pistol / BP_Pickup_Pistol mesh = M9.
  6. Rifle stub: DA_Weapon_Rifle, BP_Weapon_Rifle, BP_Pickup_Rifle (SK_AR4_X). Not added to DA_Weapons.

Never touches the montages / meshes themselves, ALS_AnimBP, or Content/Marketplace.
Results: <Project>/Saved/CameraSetup.txt

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   close BP_HVPlayer / BP_HVPlayerController / weapon tabs, then Output Log > Python:  py "<this file>"
"""
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

CAM_DIR = "/Game/Main/Data/Camera"
DA_CAM = CAM_DIR + "/DA_CameraProfiles"
BP_PLAYER = "/Game/Main/Blueprint/Character/Player/BP_HVPlayer"
BP_PC = "/Game/Main/Blueprint/Data/PlayerController/BP_HVPlayerController"

DATA_DIR = "/Game/Main/Data/Weapons"
BP_DIR = "/Game/Main/Blueprint/Weapons"
DA_PISTOL = DATA_DIR + "/DA_Weapon_Pistol"
BP_W_PISTOL = BP_DIR + "/BP_Weapon_Pistol"
BP_P_PISTOL = BP_DIR + "/BP_Pickup_Pistol"
DA_RIFLE = DATA_DIR + "/DA_Weapon_Rifle"
BP_W_RIFLE = BP_DIR + "/BP_Weapon_Rifle"
BP_P_RIFLE = BP_DIR + "/BP_Pickup_Rifle"

M9 = "/Game/Main/Mesh/Gun/Pistol/M9"
AR4 = "/Game/Main/Mesh/Gun/Rifle/SK_AR4_X"
MONT = "/Game/Main/Anims/Montage/Player"
PISTOL_FIRE = MONT + "/Pistol/Pistol_Fire_Montage"
PISTOL_RELOAD = MONT + "/Pistol/Reload_Pistol_Montage"
PISTOL_EQUIP = MONT + "/Pistol/Pistol_Equip_Montage"
RIFLE_FIRE = MONT + "/Rifle/Rifle_Fire3_Montage"

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "CameraSetup.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVCAM " + line)
            print("HVCAM " + line)
            LINES.append(line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def load(pkg):
    a = unreal.load_asset(pkg)
    if not a:
        log("MISSING " + pkg)
    return a


def ensure_data_asset(path, cls):
    if EAL.does_asset_exist(path):
        log(path.split("/")[-1] + " exists; keeping your values")
        return unreal.load_asset(path), False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    folder, name = path.rsplit("/", 1)
    da = TOOLS.create_asset(name, folder, cls, factory)
    log("created " + path)
    return da, True


def ensure_bp(path, parent):
    if EAL.does_asset_exist(path):
        log(path.split("/")[-1] + " exists")
        return
    log(BE.create_blueprint(obj(path), parent))


# ------------------------------------------------------------------ camera

def setup_camera():
    da, _ = ensure_data_asset(DA_CAM, unreal.HVCameraProfileSet)
    EAL.save_loaded_asset(da)  # C++ defaults = the GTA V values from the plan
    log(BE.set_component_default(obj(BP_PLAYER), "CameraRig", "Profiles", obj(DA_CAM)))
    log(BE.compile_and_save(obj(BP_PLAYER)))
    log(BE.set_class_default(obj(BP_PC), "PlayerCameraManagerClass", "/Script/Engine.PlayerCameraManager"))
    log(BE.compile_and_save(obj(BP_PC)))
    pc_cls = unreal.load_object(None, obj(BP_PC) + "_C")
    log("check BP_HVPlayerController camera manager = {}".format(
        unreal.get_default_object(pc_cls).get_editor_property("player_camera_manager_class")))


# ------------------------------------------------------------------ ALS held object off

def nodes(graph):
    """[(index, title, guid)] from ListNodes (tab separated: index, title, x, y, w, h, guid)."""
    out = []
    text = str(BE.list_nodes(obj(BP_PLAYER), graph))
    for line in text.splitlines():
        parts = line.split("\t")
        if len(parts) >= 7:
            out.append((parts[0].strip(), parts[1].strip(), parts[6].strip()))
    return out, text


def find_graph(candidates):
    for g in candidates:
        found, text = nodes(g)
        if found:
            return g, found
        log("graph '{}' not found: {}".format(g, text[:120]))
    return None, []


def rewire_to_clear(candidates, keep_clear):
    graph, found = find_graph(candidates)
    if not graph:
        log("SKIP held-object edit: graph not found ({}). Editor step: open BP_HVPlayer > {} and wire the entry "
            "straight to 'Clear Held Object'.".format(candidates, candidates[0]))
        return
    log("graph {}: {} nodes".format(graph, len(found)))
    for i, t, g in found:
        log("  node {} '{}' {}".format(i, t, g))
    # The function entry node is titled like the graph (verified with ListNodes on BP_HVPlayer).
    entry = next((g for i, t, g in found if t == graph), None)
    clear = next((g for i, t, g in found if t.replace(" ", "") == "ClearHeldObject"), None)
    if len(found) <= 2 and (clear or not keep_clear):
        log(graph + " already rewired - nothing to do")
        return
    if not entry:
        log("SKIP: no entry node found in " + graph)
        return
    log(BE.unlink_nodes(obj(BP_PLAYER), graph, entry, "then", "", ""))
    if keep_clear:
        if not clear:
            added = str(BE.add_node(obj(BP_PLAYER), graph, "call:/Script/ALSV4_CPP.ALSCharacter:ClearHeldObject", 600, 0))
            log(added)
            clear = added.split()[-1] if added.startswith("OK") else None
        if clear:
            log(BE.link_nodes(obj(BP_PLAYER), graph, entry, "then", clear, "execute"))
    # Old Switch / AttachToHand / Cast nodes are now unreachable: remove them.
    for i, t, g in found:
        if g in (entry, clear):
            continue
        log(BE.remove_node(obj(BP_PLAYER), graph, g))


def held_object_off():
    rewire_to_clear(["OnUpdateHeldObject", "UpdateHeldObject"], True)
    rewire_to_clear(["OnUpdateHeldObjectAnimations", "UpdateHeldObjectAnimations"], False)
    log(BE.compile_and_save(obj(BP_PLAYER)))


# ------------------------------------------------------------------ guns

def set_gun_common(da, mesh_ok):
    da.set_editor_property("attach_socket", "VB RHS_ik_hand_gun")
    da.set_editor_property("fire_camera_shake", unreal.HVCameraShake_GunFire)
    da.set_editor_property("fire_shake_scale", 1.0)


def setup_pistol():
    da = load(DA_PISTOL)
    if not da:
        log("run setup_gun_assets.py first")
        return
    da.set_editor_property("overlay_state", unreal.ALS_OverlayState.PISTOL_TWO_HANDED)
    set_gun_common(da, True)
    da.set_editor_property("muzzle_socket", "Muzzle")  # M9 has none -> MuzzleLocalOffset below is used
    da.set_editor_property("muzzle_local_offset", unreal.Vector(0.0, 19.5, 4.0))
    da.set_editor_property("muzzle_local_rotation", unreal.Rotator(0.0, 0.0, 90.0))  # (roll, pitch, yaw): barrel +Y
    for prop, path in (("fire_montage", PISTOL_FIRE), ("reload_montage", PISTOL_RELOAD), ("equip_montage", PISTOL_EQUIP)):
        m = load(path)
        if m:
            da.set_editor_property(prop, m)
    EAL.save_loaded_asset(da)
    log("DA_Weapon_Pistol: PistolTwoHanded, VB RHS_ik_hand_gun, muzzle offset, GunFire shake, 3 montages")
    log("check muzzle rot = {}".format(da.get_editor_property("muzzle_local_rotation")))

    log(BE.set_component_default(obj(BP_W_PISTOL), "Mesh", "SkeletalMeshAsset", obj(M9)))
    log(BE.compile_and_save(obj(BP_W_PISTOL)))
    log(BE.set_component_default(obj(BP_P_PISTOL), "PickupSkeletalMesh", "SkeletalMeshAsset", obj(M9)))
    log(BE.compile_and_save(obj(BP_P_PISTOL)))


def setup_rifle():
    da, created = ensure_data_asset(DA_RIFLE, unreal.HVGunDataAsset)
    if created:
        da.set_editor_property("weapon_id", "Rifle")
        da.set_editor_property("overlay_state", unreal.ALS_OverlayState.RIFLE)
        da.set_editor_property("allow_single", True)
        da.set_editor_property("allow_auto", True)
        da.set_editor_property("allow_burst", True)
        da.set_editor_property("default_fire_mode", unreal.HVFireMode.AUTO)
        da.set_editor_property("damage", 20.0)
        da.set_editor_property("fire_interval", 0.11)
        da.set_editor_property("magazine_size", 30)
        da.set_editor_property("start_reserve", 90)
        da.set_editor_property("max_reserve", 210)
        da.set_editor_property("reload_time", 2.0)
        da.set_editor_property("hip_spread_deg", 5.0)
        da.set_editor_property("aim_spread_deg", 1.0)
        da.set_editor_property("muzzle_socket", "Muzzle")
        set_gun_common(da, True)
        m = load(RIFLE_FIRE)
        if m:
            da.set_editor_property("fire_montage", m)
    ensure_bp(BP_W_RIFLE, "/Script/GTAIndia.HVWeaponBase")
    ensure_bp(BP_P_RIFLE, "/Script/GTAIndia.HVWeaponPickup")
    da.set_editor_property("weapon_class", unreal.load_object(None, obj(BP_W_RIFLE) + "_C"))
    da.set_editor_property("pickup_class", unreal.load_object(None, obj(BP_P_RIFLE) + "_C"))
    EAL.save_loaded_asset(da)
    log(BE.set_class_default(obj(BP_W_RIFLE), "GunData", obj(DA_RIFLE)))
    log(BE.set_component_default(obj(BP_W_RIFLE), "Mesh", "SkeletalMeshAsset", obj(AR4)))
    log(BE.compile_and_save(obj(BP_W_RIFLE)))
    log(BE.set_class_default(obj(BP_P_RIFLE), "GunData", obj(DA_RIFLE)))
    log(BE.set_component_default(obj(BP_P_RIFLE), "PickupSkeletalMesh", "SkeletalMeshAsset", obj(AR4)))
    log(BE.compile_and_save(obj(BP_P_RIFLE)))
    log("Rifle stub ready (not in DA_Weapons; no reload/equip montages yet)")


try:
    setup_camera()
    held_object_off()
    setup_pistol()
    setup_rifle()
    log("done")
except Exception as exc:  # noqa: BLE001
    log("FAILED: {}".format(exc))
    raise
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
