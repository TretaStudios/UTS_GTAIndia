"""
Mission 1 end + mission chain (Docs/Mission/Plan_Mission1End_BhaiRoute_Chain.md). Run AFTER the C++ build. Re-runnable.

This script:
  - DA_MissionPhase1:
      ReturnToBhai  bRequiresClean + WantedObjectiveText (clean gate)
      WaitForNight  bCompletesMission + OnEnterActions: MoveNPC Bhai -> Bhai.Adda3F (after the card), EscortNPC Bhai
      card texts (MissionTitle / PassedHeading / PassedDetails), NextMission = DA_Mission_GangWar, TransitionText,
      NightPreset = DA_Atmos_Night
  - creates DA_Mission_GangWar (placeholder: one step RaidStart, objective only; M6 fills it)
  - creates DA_Atmos_Night (night look; tune it in the editor)
  - L_Basti: adds the actor tag "HVSky" to the directional light, sky light and height fog (first of each) and makes
    the two lights Movable (a Static light can't change at runtime)

All Hinglish lines below are DRAFTS for the user's approval (rule 7: they live in assets, never in C++).
Existing non-empty texts are NOT overwritten (so the user's edits survive a re-run); FORCE_TEXTS = True overwrites.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

EAL = unreal.EditorAssetLibrary
DATA_DIR = "/Game/Main/Blueprint/Data/Gameplay/Mission"
DA_PHASE1 = DATA_DIR + "/DA_MissionPhase1"
DA_GANGWAR_NAME = "DA_Mission_GangWar"
DA_NIGHT_NAME = "DA_Atmos_Night"
MAP_PATH = "/Game/Main/Maps/L_Basti"
SKY_TAG = "HVSky"
FORCE_TEXTS = False

# --- Draft lines (Roman Hinglish) - user approves, then edit in the assets ---
WANTED_OBJECTIVE = "Pehle police se peecha chhudao"      # "First shake off the police"
MISSION1_TITLE = "HAFTA VASOOLI"
PASSED_HEADING = "MISSION PASSED"
PASSED_DETAILS = ["Hafta: ₹2000", "Mila: Pistol"]     # "Hafta: Rs 2000", "Got: Pistol"
TRANSITION_TEXT = "Raat ko..."                            # "At night..."
MISSION2_TITLE = "GANG WAR AT THE ADDA"
MISSION2_BANNER = "GANG WAR AT THE ADDA"
RAID_OBJECTIVE = "Adde ko bachao"                          # "Defend the adda" (placeholder until M6)

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(text):
    unreal.log("HVCHAIN " + str(text))
    print("HVCHAIN " + str(text))


def set_text(obj, prop, value):
    """Sets an FText property unless it already has a (user) value."""
    current = obj.get_editor_property(prop)
    if FORCE_TEXTS or not str(current):
        obj.set_editor_property(prop, unreal.Text(value))


def make_data_asset(name, cls):
    path = DATA_DIR + "/" + name
    if EAL.does_asset_exist(path):
        log(path + " exists; updating it")
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    asset = asset_tools.create_asset(name, DATA_DIR, cls, factory)
    log("created " + path)
    return asset


def action(kind, **fields):
    a = unreal.HVMissionAction()
    a.set_editor_property("type", kind)
    for key, value in fields.items():
        a.set_editor_property(key, value)
    return a


# ---------------------------------------------------------------- atmosphere preset
night = make_data_asset(DA_NIGHT_NAME, unreal.HVAtmospherePreset)
# C++ defaults are already a cheap moonlit look; nothing to set here (tune DA_Atmos_Night in the editor).
EAL.save_loaded_asset(night)

# ---------------------------------------------------------------- Mission 2 placeholder
gangwar = make_data_asset(DA_GANGWAR_NAME, unreal.HVMissionDataAsset)
if not list(gangwar.get_editor_property("steps")):
    step = unreal.HVMissionStep()
    step.set_editor_property("step_id", unreal.Name("RaidStart"))
    step.set_editor_property("objective_text", unreal.Text(RAID_OBJECTIVE))
    gangwar.set_editor_property("steps", [step])
    gangwar.set_editor_property("first_step_id", unreal.Name("RaidStart"))
set_text(gangwar, "mission_title", MISSION2_TITLE)
set_text(gangwar, "passed_heading", PASSED_HEADING)
set_text(gangwar, "start_banner_title", MISSION2_BANNER)
EAL.save_loaded_asset(gangwar)

# ---------------------------------------------------------------- Mission 1
da = unreal.load_asset(DA_PHASE1)
if da is None:
    raise RuntimeError("missing " + DA_PHASE1)
# Mission 2 reuses Mission 1's dialogue table until it gets its own.
if gangwar.get_editor_property("dialogue_table") is None:
    gangwar.set_editor_property("dialogue_table", da.get_editor_property("dialogue_table"))
    EAL.save_loaded_asset(gangwar)

steps = list(da.get_editor_property("steps"))
found = set()
for step in steps:
    sid = str(step.get_editor_property("step_id"))
    if sid == "ReturnToBhai":
        found.add(sid)
        step.set_editor_property("requires_clean", True)
        set_text(step, "wanted_objective_text", WANTED_OBJECTIVE)
    elif sid == "WaitForNight":
        found.add(sid)
        step.set_editor_property("completes_mission", True)
        step.set_editor_property("on_enter_actions", [
            action(unreal.HVMissionActionType.MOVE_NPC, npc_id=unreal.Name("Bhai"),
                   destination_id=unreal.Name("Bhai.Adda3F"), waypoint_ids=[], run_after_card=True),
            action(unreal.HVMissionActionType.ESCORT_NPC, leader_id=unreal.Name("Bhai"), run_after_card=True),
        ])
da.set_editor_property("steps", steps)
for need in ("ReturnToBhai", "WaitForNight"):
    if need not in found:
        log("WARNING: step " + need + " not found in DA_MissionPhase1")

set_text(da, "mission_title", MISSION1_TITLE)
set_text(da, "passed_heading", PASSED_HEADING)
if FORCE_TEXTS or not list(da.get_editor_property("passed_details")):
    da.set_editor_property("passed_details", [unreal.Text(t) for t in PASSED_DETAILS])
set_text(da, "transition_text", TRANSITION_TEXT)
da.set_editor_property("next_mission", gangwar)
da.set_editor_property("night_preset", night)
EAL.save_loaded_asset(da)
log("DA_MissionPhase1: clean gate on ReturnToBhai, WaitForNight completes + Bhai walk/escort, next = " + DA_GANGWAR_NAME)

# ---------------------------------------------------------------- L_Basti lights
if not level_sub.load_level(MAP_PATH):
    raise RuntimeError("cannot load " + MAP_PATH)

done = {}
for a in actors_sub.get_all_level_actors():
    kind = None
    if isinstance(a, unreal.DirectionalLight):
        kind = "DirectionalLight"
    elif isinstance(a, unreal.SkyLight):
        kind = "SkyLight"
    elif isinstance(a, unreal.ExponentialHeightFog):
        kind = "ExponentialHeightFog"
    if kind is None:
        continue
    tags = list(a.tags)
    if kind in done:
        # Only the first of each kind is driven; a second one keeps its look (and loses a stale tag).
        if unreal.Name(SKY_TAG) in tags:
            tags.remove(unreal.Name(SKY_TAG))
            a.set_editor_property("tags", tags)
        log("extra " + kind + " left alone: " + a.get_actor_label())
        continue
    done[kind] = a.get_actor_label()
    if unreal.Name(SKY_TAG) not in tags:
        tags.append(unreal.Name(SKY_TAG))
        a.set_editor_property("tags", tags)
    if kind in ("DirectionalLight", "SkyLight"):
        a.get_editor_property("light_component").set_mobility(unreal.ComponentMobility.MOVABLE)
log("tagged " + SKY_TAG + ": " + str(done))
if "DirectionalLight" not in done:
    log("WARNING: no DirectionalLight in " + MAP_PATH + " - the night look will only change the sky light")

level_sub.save_current_level()
log("done")
