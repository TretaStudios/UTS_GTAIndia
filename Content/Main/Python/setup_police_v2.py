"""
Police v2 assets + L_Lane placement (Docs/Police/Plan_v2.md). Run AFTER the C++ build. Re-runnable.
It never deletes or moves your own actors: only actors tagged HVPoliceV2 are re-made, and the placed havaldar only
gets its PatrolRoute set.

Assets
  DT_Barks_Police                re-imported from Barks_Police.json (new v2 lines are drafts - see Lines_Draft.md)
  /Game/Main/Blueprint/Police/AI/BB_Cop, BT_Cop   built by UHVCopBehaviorTreeLibrary.BuildCopTree (open BT_Cop to see it)
  DA_Weapon_Pistol_Cop           copy of the player's DA_Weapon_Pistol, 10 damage (cop pistol)
  BP_Cop                         BehaviorTree = BT_Cop
  BP_Cop_GuardLathi              Blueprint CHILD of BP_Cop: Role Guard (lathi = DA_Melee_Cop from BP_Cop)
  BP_Cop_GuardPistol             Blueprint CHILD of BP_Cop: Role Guard + GunData DA_Weapon_Pistol_Cop
  BP_Witness                     re-made as a Blueprint CHILD of BP_NPC_Civ (+ WitnessComponent); L_Lane witnesses swapped
  BP_NPC, BP_NPC_Civ             AI Controller Class = HVNPCAIController (self-defense)
  BP_Bhai                        bSelfDefense off (story NPC)
  DA_PoliceTuning                BackupClass = BP_Cop

L_Lane (tag HVPoliceV2)
  HV_PatrolRoute   spline through your HV_Patrol_1..N points (or the old HV_CopPatrol_N), given to the havaldar
  HV_PoliceSpawn   at your HV_Police point (backup havaldar appears here)
  HV_PoliceZone    around HV_Spot_Chowki (radius 15 m)
  HV_Guard_Lathi / HV_Guard_Pistol   next to HV_Spot_Chowki
  HV_SafeSpot_1..3 where scared witnesses run (move them!)

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import io
import os
import re

import unreal

BE = unreal.BlueprintEditTools
AB = unreal.AnimBlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

DATA_DIR = "/Game/Main/Data"
DT_PKG = DATA_DIR + "/DT_Barks_Police"
DA_TUNING = DATA_DIR + "/DA_PoliceTuning"
AI_DIR = "/Game/Main/Blueprint/Police/AI"
BB_PKG = AI_DIR + "/BB_Cop"
BT_PKG = AI_DIR + "/BT_Cop"
NPC_DIR = "/Game/Main/Blueprint/Character/NPC"
BP_NPC = NPC_DIR + "/BP_NPC"
BP_CIV = NPC_DIR + "/BP_NPC_Civ"
BP_BHAI = NPC_DIR + "/BP_Bhai"
BP_COP = NPC_DIR + "/BP_Cop"
BP_GUARD_LATHI = NPC_DIR + "/BP_Cop_GuardLathi"
BP_GUARD_PISTOL = NPC_DIR + "/BP_Cop_GuardPistol"
BP_WIT = NPC_DIR + "/BP_Witness"
BP_WIT_NEW = NPC_DIR + "/BP_WitnessNew"
MAP_PATH = "/Game/Main/Maps/L_Lane"
TAG = "HVPoliceV2"
JSON_PATH = os.path.join(unreal.Paths.project_content_dir(), "Main", "Data", "Barks_Police.json")

# Safe spots (x, y) - on the lane, away from the shop. Move them in the editor afterwards.
SAFE_SPOTS = [(1200.0, 250.0), (3400.0, -300.0), (5800.0, 300.0)]
GUARD_OFFSET = 250.0  # cm left / right of HV_Spot_Chowki


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVPOLICE2 " + line)
            print("HVPOLICE2 " + line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def cls(pkg):
    return obj(pkg) + "_C"


def find_asset(name):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in reg.get_assets_by_path("/Game/Main", recursive=True):
        if str(data.asset_name) == name:
            return str(data.package_name)
    return None


# ---------------------------------------------------------------- data

def reimport_barks():
    dt = unreal.load_asset(DT_PKG)
    if not dt:
        log("WARNING: DT_Barks_Police missing (run setup_police_assets.py first)")
        return
    struct = unreal.HVDialogueLine.static_struct()
    with io.open(JSON_PATH, "r", encoding="utf-8") as handle:
        text = handle.read()
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, text, struct)
    EAL.save_loaded_asset(dt)
    log("barks re-import ok: {} ({} rows)".format(ok, len(unreal.DataTableFunctionLibrary.get_data_table_column_as_string(dt, "Line"))))


def setup_behavior_tree():
    if EAL.does_asset_exist(BB_PKG):
        bb = unreal.load_asset(BB_PKG)
    else:
        bb = TOOLS.create_asset("BB_Cop", AI_DIR, unreal.BlackboardData, unreal.BlackboardDataFactory())
        log("created " + BB_PKG)
    if EAL.does_asset_exist(BT_PKG):
        bt = unreal.load_asset(BT_PKG)
    else:
        bt = TOOLS.create_asset("BT_Cop", AI_DIR, unreal.BehaviorTree, unreal.BehaviorTreeFactory())
        log("created " + BT_PKG)
    log(unreal.HVCopBehaviorTreeLibrary.build_cop_tree(bt, bb))
    EAL.save_loaded_asset(bb)
    EAL.save_loaded_asset(bt)
    return bt


def setup_cop_gun():
    src = find_asset("DA_Weapon_Pistol")
    if not src:
        log("WARNING: DA_Weapon_Pistol not found - the pistol guard has no gun")
        return None
    src_asset = unreal.load_asset(src)
    if not isinstance(src_asset, unreal.HVGunDataAsset):
        log("WARNING: {} is a {}, not an HVGunDataAsset - pistol guard has no gun".format(src, type(src_asset).__name__))
        return None
    dst = src.rsplit("/", 1)[0] + "/DA_Weapon_Pistol_Cop"
    if not EAL.does_asset_exist(dst):
        EAL.duplicate_asset(src, dst)
        log("created " + dst)
    gun = unreal.load_asset(dst)
    gun.set_editor_property("damage", 10.0)  # player pistol is 25: cops hurt, but you can survive a burst
    EAL.save_loaded_asset(gun)
    return dst


# ---------------------------------------------------------------- blueprints

def setup_blueprints(bt, gun):
    log(BE.set_class_default(obj(BP_COP), "BehaviorTree", obj(BT_PKG)))
    log(BE.set_class_default(obj(BP_COP), "CopRole", "Havaldar"))
    log(BE.compile_and_save(obj(BP_COP)))

    for path, label, pistol in ((BP_GUARD_LATHI, "Sipahi", False), (BP_GUARD_PISTOL, "Sipahi", True)):
        if not EAL.does_asset_exist(path):
            log(BE.create_blueprint(path, cls(BP_COP)))
        bp = obj(path)
        log(BE.set_class_default(bp, "CopRole", "Guard"))
        log(BE.set_class_default(bp, "DisplayName", 'INVTEXT("{}")'.format(label)))
        if pistol and gun:
            log(BE.set_class_default(bp, "GunData", obj(gun)))
        log(BE.compile_and_save(bp))

    # Self-defense controller for the civilian / test NPCs (their Blueprints store ALS's own controller class).
    for path in (BP_NPC, BP_CIV):
        log(BE.set_class_default(obj(path), "AIControllerClass", "/Script/GTAIndia.HVNPCAIController"))
        log(BE.compile_and_save(obj(path)))
    if EAL.does_asset_exist(BP_BHAI):
        log(BE.set_class_default(obj(BP_BHAI), "bSelfDefense", "False"))
        log(BE.compile_and_save(obj(BP_BHAI)))

    tuning = unreal.load_asset(DA_TUNING)
    if tuning:
        tuning.set_editor_property("backup_class", unreal.load_object(None, cls(BP_COP)))
        EAL.save_loaded_asset(tuning)
        log("DA_PoliceTuning.BackupClass = BP_Cop")


def witness_parent_name():
    # The asset registry keeps every Blueprint's parent class as a tag (no loading needed).
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in reg.get_assets_by_package_name(BP_WIT):
        value = str(data.get_tag_value("ParentClass") or "")
        return value.rstrip("'").split(".")[-1]
    return ""


def make_witness_child():
    """BP_Witness -> real Blueprint child of BP_NPC_Civ. Returns the class to use for the level witnesses."""
    try:
        parent = witness_parent_name()
    except Exception as exc:  # noqa
        parent = ""
        log("parent check failed ({}), re-making anyway".format(exc))
    if parent == "BP_NPC_Civ_C":
        log("BP_Witness is already a child of BP_NPC_Civ")
        return unreal.load_object(None, cls(BP_WIT)), None
    log("BP_Witness parent is '{}': making a child of BP_NPC_Civ".format(parent))
    if not EAL.does_asset_exist(BP_WIT_NEW):
        log(BE.create_blueprint(BP_WIT_NEW, cls(BP_CIV)))
        log(BE.add_component(obj(BP_WIT_NEW), "/Script/GTAIndia.HVWitnessComponent", "WitnessComponent"))
    bp = obj(BP_WIT_NEW)
    log(BE.set_class_default(bp, "Team", "Civilian"))
    log(BE.set_class_default(bp, "DisplayName", 'INVTEXT("Raahgir")'))
    log(BE.set_class_default(bp, "Bravery", "0.3"))
    log(BE.compile_and_save(bp))
    return unreal.load_object(None, cls(BP_WIT_NEW)), unreal.load_object(None, cls(BP_WIT))


def finish_witness_rename():
    """After the level no longer uses the old BP_Witness: delete it and give the child its name."""
    if not EAL.does_asset_exist(BP_WIT_NEW):
        return
    refs = EAL.find_package_referencers_for_asset(BP_WIT, False)
    refs = [r for r in refs if not str(r).startswith(BP_WIT)]
    if refs:
        log("WARNING: old BP_Witness still used by {} - kept; the new child stays BP_WitnessNew".format(refs))
        return
    if EAL.delete_asset(BP_WIT):
        log("old BP_Witness (copy) deleted")
        if EAL.rename_asset(BP_WIT_NEW, BP_WIT):
            log("BP_WitnessNew renamed to BP_Witness (child of BP_NPC_Civ)")


# ---------------------------------------------------------------- level

def place_level(witness_new_cls, witness_old_cls):
    actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_sub.load_level(MAP_PATH):
        raise RuntimeError("cannot load " + MAP_PATH)
    for actor in list(actors_sub.get_all_level_actors()):
        if unreal.Name(TAG) in actor.tags:
            actors_sub.destroy_actor(actor)
    actors = actors_sub.get_all_level_actors()
    by_label = {a.get_actor_label(): a for a in actors}

    starts = [a for a in actors if isinstance(a, unreal.PlayerStart)]
    origin = starts[0].get_actor_location() if starts else unreal.Vector(300.0, 0.0, 110.0)
    char_z = origin.z
    ground_z = origin.z - 92.0

    def spawn(cls_obj, label, loc, yaw=0.0, folder="Gameplay/PoliceV2"):
        actor = actors_sub.spawn_actor_from_class(cls_obj, loc, unreal.Rotator(0.0, 0.0, yaw))
        actor.set_editor_property("tags", [unreal.Name(TAG)])
        actor.set_actor_label(label)
        actor.set_folder_path(folder)
        log("spawned {} at ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f}".format(label, loc.x, loc.y, loc.z, yaw))
        return actor

    # Patrol route through the user's HV_Patrol_N points (number order), else the old HV_CopPatrol_N.
    def numbered(prefix):
        found = []
        for label, actor in by_label.items():
            m = re.match(r"^{}(\d+)$".format(prefix), label)
            if m:
                found.append((int(m.group(1)), actor))
        return [a for _, a in sorted(found, key=lambda t: t[0])]

    points = numbered("HV_Patrol_") or numbered("HV_CopPatrol_")
    route = None
    if points:
        locs = [p.get_actor_location() for p in points]
        route = spawn(unreal.HVPatrolRoute, "HV_PatrolRoute", locs[0])
        spline = route.get_component_by_class(unreal.SplineComponent)
        spline.set_spline_points(locs, unreal.SplineCoordinateSpace.WORLD, True)
        route.set_editor_property("ping_pong", True)
        log("route through {} points: {}".format(len(locs), ", ".join(p.get_actor_label() for p in points)))
    else:
        log("no HV_Patrol_N points: cops will roam around their post")

    havaldars = [a for a in actors if isinstance(a, unreal.HVCop) and a.get_editor_property("cop_role") == unreal.HVCopRole.HAVALDAR]
    for cop in havaldars:
        cop.set_editor_property("patrol_route", route)
        log("{}: PatrolRoute = {}".format(cop.get_actor_label(), route.get_actor_label() if route else "None (roam)"))

    # Backup spawn point at the user's HV_Police point.
    police_pt = by_label.get("HV_Police")
    chowki = by_label.get("HV_Spot_Chowki") or police_pt or (havaldars[0] if havaldars else None)
    if police_pt:
        loc = police_pt.get_actor_location()
        spawn(unreal.HVPoliceSpawnPoint, "HV_PoliceSpawn", unreal.Vector(loc.x, loc.y, char_z), police_pt.get_actor_rotation().yaw)
    else:
        log("WARNING: no HV_Police point - add an HVPoliceSpawnPoint by hand for backup cops")

    if chowki:
        c = chowki.get_actor_location()
        zone = spawn(unreal.HVPoliceZone, "HV_PoliceZone", unreal.Vector(c.x, c.y, ground_z))
        zone.set_editor_property("radius", 1500.0)
        yaw = chowki.get_actor_rotation().yaw
        right = unreal.MathLibrary.get_right_vector(unreal.Rotator(0.0, 0.0, yaw))
        for label, bp, side in (("HV_Guard_Lathi", BP_GUARD_LATHI, -1.0), ("HV_Guard_Pistol", BP_GUARD_PISTOL, 1.0)):
            pos = unreal.Vector(c.x + right.x * GUARD_OFFSET * side, c.y + right.y * GUARD_OFFSET * side, char_z)
            spawn(unreal.load_object(None, cls(bp)), label, pos, yaw)
    else:
        log("WARNING: no HV_Spot_Chowki / HV_Police - guards and zone not placed")

    for i, (x, y) in enumerate(SAFE_SPOTS):
        spawn(unreal.HVSafeSpot, "HV_SafeSpot_{}".format(i + 1), unreal.Vector(x, y, ground_z))

    # Witnesses -> the BP_NPC_Civ child (same place, label, tags, folder, lines).
    if witness_old_cls and witness_new_cls:
        for actor in list(actors_sub.get_all_level_actors()):
            if actor.get_class() != witness_old_cls:
                continue
            label = actor.get_actor_label()
            new = actors_sub.spawn_actor_from_class(witness_new_cls, actor.get_actor_location(), actor.get_actor_rotation())
            new.set_editor_property("tags", actor.tags)
            new.set_folder_path(actor.get_folder_path())
            old_comp = actor.get_component_by_class(unreal.HVWitnessComponent)
            new_comp = new.get_component_by_class(unreal.HVWitnessComponent)
            if old_comp and new_comp:
                for prop in ("saw_line", "runner_line", "calling_line", "reported_line", "caught_line", "scared_line", "cower_line", "gunshot_line"):
                    new_comp.set_editor_property(prop, old_comp.get_editor_property(prop))
            actors_sub.destroy_actor(actor)
            new.set_actor_label(label)
            log("witness {} -> {}".format(label, witness_new_cls.get_name()))

    level_sub.save_current_level()
    log("L_Lane saved")


reimport_barks()
tree = setup_behavior_tree()
gun_pkg = setup_cop_gun()
setup_blueprints(tree, gun_pkg)
wit_new, wit_old = make_witness_child()
place_level(wit_new, wit_old)
finish_witness_rename()
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
log("done")
