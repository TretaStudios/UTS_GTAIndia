"""
Places the Phase 1 mission actors in L_Lane (ONLY that map; PlayArea is the user's). Re-runnable: it deletes
and re-spawns only actors tagged HVMission. Run setup_mission_assets.py first.

  BP_Bhai        near the PlayerStart (X 0-5 m area), turned to face it
  BP_Shopkeeper  in front of the Sharma Kirana Store (X ~ 4650, left side), facing the lane

Positions are plain numbers below - nudge the actors in the editor afterwards, or edit them here and re-run.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/setup_mission_lane.py"
"""
import math

import unreal

MAP_PATH = "/Game/Main/Maps/L_Lane"
TAG = "HVMission"
BHAI_BP = "/Game/Main/Blueprint/Character/NPC/BP_Bhai.BP_Bhai_C"
SHOP_BP = "/Game/Main/Blueprint/Character/NPC/BP_Shopkeeper.BP_Shopkeeper_C"

# Offsets from the PlayerStart for Bhai; absolute X/Y for Gupta (kirana front, left side of the lane = -Y).
BHAI_OFFSET = (250.0, 220.0)
SHOP_XY = (4650.0, -480.0)

actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(text):
    unreal.log("HVMISSIONLANE " + str(text))
    print("HVMISSIONLANE " + str(text))


def face(from_xy, to_xy):
    return math.degrees(math.atan2(to_xy[1] - from_xy[1], to_xy[0] - from_xy[0]))


def spawn(bp_path, label, x, y, z, yaw):
    cls = unreal.load_object(None, bp_path)
    if not cls:
        raise RuntimeError("missing " + bp_path + " - run setup_mission_assets.py first")
    actor = actors_sub.spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, yaw))
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    actor.set_actor_label(label)
    log("spawned {} at ({:.0f}, {:.0f}, {:.0f}) yaw {:.0f}".format(label, x, y, z, yaw))
    return actor


if not level_sub.load_level(MAP_PATH):
    raise RuntimeError("cannot load " + MAP_PATH)

# Remove the previous run's actors.
for actor in list(actors_sub.get_all_level_actors()):
    if unreal.Name(TAG) in actor.tags:
        actors_sub.destroy_actor(actor)

starts = [a for a in actors_sub.get_all_level_actors() if isinstance(a, unreal.PlayerStart)]
if starts:
    origin = starts[0].get_actor_location()
else:
    origin = unreal.Vector(300.0, 0.0, 110.0)
    log("no PlayerStart found; using the default (300, 0, 110)")

# Capsule half-height is ~90 cm; the PlayerStart already sits at standing height, so reuse its Z.
bhai_xy = (origin.x + BHAI_OFFSET[0], origin.y + BHAI_OFFSET[1])
spawn(BHAI_BP, "HV_Bhai", bhai_xy[0], bhai_xy[1], origin.z, face(bhai_xy, (origin.x, origin.y)))
spawn(SHOP_BP, "HV_Shopkeeper", SHOP_XY[0], SHOP_XY[1], origin.z, face(SHOP_XY, (SHOP_XY[0], 0.0)))

level_sub.save_current_level()
log("done - L_Lane saved")
