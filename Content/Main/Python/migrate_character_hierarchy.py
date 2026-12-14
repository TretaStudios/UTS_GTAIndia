"""
Character hierarchy refactor (Docs/Architecture/CharacterHierarchy.md), asset side. Run AFTER the C++ build (editor
closed) and AFTER export_character_state.py captured Saved/PreHierarchySnapshot/state.json. Idempotent.

  BP_Bhai        : parent AHVMissionNPC (gone) -> AHVNPCCharacter (CoreRedirect already loads it so)
  BP_Shopkeeper  : parent AHVShopkeeper (now an AHVNPCCharacter child)
  Both           : + DialogueComponent (UHVDialogueComponent) + MarkerPoint (UHVMarkerPointComponent), old values carried over
  BP_HVPlayer, BP_NPC and BP_NPC_* children: re-saved against the new base class, no edits.
  L_Lane         : re-saved so the placed instances serialise the new components.

Then: run export_character_state.py --out <state_after.json> and verify_character_state.py to diff the values.

UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import json
import os
import re

import unreal

BE = unreal.BlueprintEditTools
PROJECT = unreal.Paths.project_dir()
STATE = os.path.join(PROJECT, "Saved", "PreHierarchySnapshot", "state.json")
NPC_DIR = "/Game/Main/Blueprint/Character/NPC/"
MAP_PATH = "/Game/Main/Maps/L_Lane"

# (blueprint name, parent class to make sure of)
MISSION_NPCS = [("BP_Bhai", "/Script/GTAIndia.HVNPCCharacter"), ("BP_Shopkeeper", "/Script/GTAIndia.HVShopkeeper")]
RESAVE_ONLY = ["/Game/Main/Blueprint/Character/Player/BP_HVPlayer", NPC_DIR + "BP_NPC", NPC_DIR + "BP_NPC_Action",
               NPC_DIR + "BP_NPC_Action_Police", NPC_DIR + "BP_NPC_Civ", NPC_DIR + "BP_NPC_Gang"]


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVMIGRATE " + line)
            print("HVMIGRATE " + line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def text_literal(s):
    return 'INVTEXT("{}")'.format(s.replace('"', '\\"'))


def map_literal(json_text):
    """'{"A": "x", "B": "y"}' -> UE text format (("A","x"),("B","y"))"""
    pairs = json.loads(json_text)
    return "(" + ",".join('("{}","{}")'.format(k, v) for k, v in pairs.items()) + ")"


def set_component(bp, comp, prop, value):
    result = BE.set_component_default(bp, comp, prop, value)
    log("{}.{}.{} = {} -> {}".format(bp.split(".")[-1], comp, prop, value, result))


with open(STATE) as handle:
    state = json.load(handle)

for name, parent in MISSION_NPCS:
    pkg = NPC_DIR + name
    bp = obj(pkg)
    old = state["blueprints"][name]
    log("--- " + name)
    log(BE.reparent_blueprint(bp, parent))  # may say "already"; harmless
    # Idempotent: a stray DialogueComponent1 (name clash on an earlier run) is removed; existing components are kept.
    log(BE.remove_component(bp, "DialogueComponent1"))
    cdo = unreal.get_default_object(unreal.load_object(None, bp + "_C"))
    for comp_class, comp_name, var in (("HVDialogueComponent", "DialogueComponent", "dialogue_component"),
                                       ("HVMarkerPointComponent", "MarkerPoint", "marker_point")):
        try:
            exists = cdo.get_editor_property(var) is not None
        except Exception:
            exists = False
        if exists:
            log("{} already on {}".format(comp_name, name))
        else:
            log(BE.add_component(bp, "/Script/GTAIndia." + comp_class, comp_name))

    # Team: the old AHVMissionNPC constructor defaulted Bhai to Gang, so the BP never stored it. The new parent
    # (AHVNPCCharacter) defaults to Police, so store the value explicitly. (Shopkeeper's ctor sets Civilian itself.)
    if name == "BP_Bhai":
        log(BE.set_class_default(bp, "Team", "Gang"))

    # DisplayName moved to the base class (actor-level default).
    log(BE.set_class_default(bp, "DisplayName", text_literal(old["display_name"])))

    # Dialogue values: old actor-level -> DialogueComponent.
    set_component(bp, "DialogueComponent", "StepDialogueRows", map_literal(old["step_dialogue_rows"]))
    if old.get("idle_row", "None") not in ("None", ""):
        set_component(bp, "DialogueComponent", "IdleRow", old["idle_row"])
    set_component(bp, "DialogueComponent", "PromptText", text_literal(old["prompt_text"]))

    # Marker: TargetId was MarkerTargetId, location was whatever the marker session set.
    set_component(bp, "MarkerPoint", "TargetId", old["marker_target_id"])
    match = re.search(r"x: ([-\d.]+), y: ([-\d.]+), z: ([-\d.]+)", old["[marker_point]"]["relative_location"])
    set_component(bp, "MarkerPoint", "RelativeLocation", "(X={},Y={},Z={})".format(*match.groups()))

    log(BE.compile_and_save(bp))

for pkg in RESAVE_ONLY:
    log("resave " + pkg)
    log(BE.compile_and_save(obj(pkg)))

level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if level_sub.load_level(MAP_PATH):
    log("saved " + MAP_PATH + ": " + str(level_sub.save_current_level()))
else:
    log("ERROR cannot load " + MAP_PATH)
log("done")
