"""
ONE modular mission marker (the GTA pink circle). Run AFTER the C++ build. Re-runnable.

How it works: each mission step in DA_MissionPhase1 has MarkerTargetId ("Bhai", "Gupta", or empty = hidden).
Any actor with a UHVMarkerPointComponent whose TargetId matches gets the marker. BP_Bhai / BP_Shopkeeper have the
component built in (MarkerTargetId property). The single marker in the level moves there on every step change.

This script:
  - sets MarkerTargetId on BP_Bhai ("Bhai") and BP_Shopkeeper ("Gupta")
  - sets MarkerTargetId on the steps of DA_MissionPhase1 (STEP_TARGETS below)
  - makes /Game/Main/Blueprint/Mission/BP_MissionMarker if missing (OPEN IT: set MarkerMesh > Static Mesh + Material)
  - L_Lane: removes the old per-target markers, places ONE HV_MissionMarker

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary

MAP_PATH = "/Game/Main/Maps/L_Lane"
BP_PKG = "/Game/Main/Blueprint/Mission/BP_MissionMarker"
BP_CLASS = BP_PKG + ".BP_MissionMarker_C"
DA_PKG = "/Game/Main/Data/DA_MissionPhase1"
NPC_DIR = "/Game/Main/Blueprint/Character/NPC/"
MARKER_TAG = "HVMarker"

NPC_IDS = (("BP_Bhai", "Bhai"), ("BP_Shopkeeper", "Gupta"))
# step id -> where the marker goes (anything not listed = hidden)
STEP_TARGETS = {"TalkToBhai": "Bhai", "CollectHafta": "Gupta", "ReturnToBhai": "Bhai"}

actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(text):
    unreal.log("HVMARKER " + str(text))
    print("HVMARKER " + str(text))


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


if not EAL.does_asset_exist(BP_PKG):
    log(BE.create_blueprint(BP_PKG, "/Script/GTAIndia.HVMissionMarker"))
    log(BE.compile_and_save(obj(BP_PKG)))
else:
    log(BP_PKG + " exists; keeping it")

for name, ident in NPC_IDS:
    log(BE.set_component_default(obj(NPC_DIR + name), "MarkerPoint", "TargetId", ident))  # MarkerPoint = Blueprint component since the 2026-11-26 refactor
    log(BE.compile_and_save(obj(NPC_DIR + name)))

da = unreal.load_asset(DA_PKG)
steps = list(da.get_editor_property("steps"))
for step in steps:
    sid = str(step.get_editor_property("step_id"))
    step.set_editor_property("marker_target_id", unreal.Name(STEP_TARGETS.get(sid, "")))
da.set_editor_property("steps", steps)
EAL.save_loaded_asset(da)
log("steps: " + str([(str(s.get_editor_property("step_id")), str(s.get_editor_property("marker_target_id"))) for s in steps]))

if not level_sub.load_level(MAP_PATH):
    raise RuntimeError("cannot load " + MAP_PATH)

for actor in list(actors_sub.get_all_level_actors()):
    if unreal.Name(MARKER_TAG) in actor.tags:
        actors_sub.destroy_actor(actor)

cls = unreal.load_object(None, BP_CLASS)
bhai = next((a for a in actors_sub.get_all_level_actors() if a.get_actor_label() == "HV_Bhai"), None)
loc = bhai.get_actor_location() if bhai else unreal.Vector(0.0, 0.0, 100.0)
marker = actors_sub.spawn_actor_from_class(cls, loc)  # position is irrelevant: it jumps to the target on BeginPlay
marker.set_actor_label("HV_MissionMarker")
marker.set_editor_property("tags", [unreal.Name(MARKER_TAG)])

level_sub.save_current_level()
log("done")
