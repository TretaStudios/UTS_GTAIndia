"""
Puts the police manager actor in L_Lane: HV_PoliceSpawner (class AHVPoliceSpawner).

It spawns the havaldar when the game starts and every backup later, so no HV_Havaldar has to be placed in the level.
  - HavaldarClass = BP_Cop        (change it in Details to any cop Blueprint)
  - PatrolRoute   = HV_PatrolRoute (clear it in Details = the havaldar roams the NavMesh around the spawner)

What the script does (re-runnable, never touches your own actors):
  - If HV_PoliceSpawner already exists: only fills EMPTY HavaldarClass / PatrolRoute, nothing else.
  - Else: places it where HV_PoliceSpawn is (same position and rotation) and removes that old marker, because the
    spawner replaces it. With no HV_PoliceSpawn it uses your HV_Police point.
  - Warns when a havaldar is still placed in the level (he would double up with the spawned one): delete him by hand.

Needs the C++ built first (AHVPoliceSpawner). Run with the editor open (Remote Execution) or closed:
  UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

MAP_PATH = "/Game/Main/Maps/L_Lane"
BP_COP = "/Game/Main/Blueprint/Character/NPC/BP_Cop"
TAG = "HVPoliceV2"
LABEL = "HV_PoliceSpawner"


def log(text):
    unreal.log("HVSPAWNER " + text)
    print("HVSPAWNER " + text)


def main():
    actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_sub.load_level(MAP_PATH):
        raise RuntimeError("cannot load " + MAP_PATH)

    actors = list(actors_sub.get_all_level_actors())
    by_label = {a.get_actor_label(): a for a in actors}
    # BP_Cop may have been moved into a sub folder: look for it by name when the default path is gone.
    cop_path = BP_COP
    if not unreal.EditorAssetLibrary.does_asset_exist(cop_path):
        found = [p for p in unreal.EditorAssetLibrary.list_assets("/Game/Main", recursive=True, include_folder=False)
                 if p.split("/")[-1].split(".")[0] == "BP_Cop"]
        if not found:
            raise RuntimeError("cannot find BP_Cop under /Game/Main")
        cop_path = found[0].split(".")[0]
    cop_class = unreal.load_object(None, cop_path + "." + cop_path.split("/")[-1] + "_C")
    route = by_label.get("HV_PatrolRoute")
    if not cop_class:
        raise RuntimeError("cannot load " + cop_path)
    log("havaldar Blueprint: " + cop_path)

    spawner = next((a for a in actors if isinstance(a, unreal.HVPoliceSpawner)), None)
    if spawner:
        log("{} already exists: only empty slots are filled".format(spawner.get_actor_label()))
    else:
        old = by_label.get("HV_PoliceSpawn")
        base = old or by_label.get("HV_Police")
        if not base:
            raise RuntimeError("no HV_PoliceSpawn or HV_Police to place the spawner at: add an HVPoliceSpawner by hand")
        loc = base.get_actor_location()
        rot = base.get_actor_rotation()
        spawner = actors_sub.spawn_actor_from_class(unreal.HVPoliceSpawner, loc, rot)
        spawner.set_actor_label(LABEL)
        spawner.set_editor_property("tags", [unreal.Name(TAG)])
        spawner.set_folder_path("Gameplay/PoliceV2")
        log("placed {} at ({:.0f}, {:.0f}, {:.0f})".format(LABEL, loc.x, loc.y, loc.z))
        if old and isinstance(old, unreal.HVPoliceSpawnPoint) and not isinstance(old, unreal.HVPoliceSpawner):
            actors_sub.destroy_actor(old)
            log("removed the old HV_PoliceSpawn (the spawner replaces it)")

    if not spawner.get_editor_property("havaldar_class"):
        spawner.set_editor_property("havaldar_class", cop_class)
        log("HavaldarClass = BP_Cop")
    if not spawner.get_editor_property("patrol_route"):
        if route:
            spawner.set_editor_property("patrol_route", route)
            log("PatrolRoute = HV_PatrolRoute")
        else:
            log("no HV_PatrolRoute in the level: PatrolRoute stays empty (he roams the NavMesh)")

    for cop in actors:
        if isinstance(cop, unreal.HVCop) and cop.get_editor_property("cop_role") == unreal.HVCopRole.HAVALDAR:
            log("WARNING: a havaldar is still placed ({}): delete it, the spawner makes him".format(cop.get_actor_label()))

    level_sub.save_current_level()
    log("done")


main()
