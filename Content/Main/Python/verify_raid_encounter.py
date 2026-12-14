"""
Read-only check of what setup_raid_encounter.py made (Docs/Mission/Handover_Phase2_Raid.md). Writes Saved/raid_verify.txt.
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import collections
import os

import unreal

out = []


def say(text):
    out.append(str(text))


EAL = unreal.EditorAssetLibrary
raid = unreal.load_asset("/Game/Main/Data/DA_RaidEncounter")
say("DA_RaidEncounter: {} | cop class {} | van '{}' / '{}' | zone text '{}'".format(
    raid is not None, raid.get_editor_property("raid_cop_class") if raid else "-",
    raid.get_editor_property("van_prompt_text") if raid else "-", raid.get_editor_property("van_blocked_text") if raid else "-",
    raid.get_editor_property("zone_cleared_text") if raid else "-"))
gm = unreal.get_default_object(unreal.load_object(None, "/Game/Main/Blueprint/Data/Gamemode/BP_HVGameMode.BP_HVGameMode_C"))
say("BP_HVGameMode.RaidEncounterTuning: {}".format(gm.get_editor_property("raid_encounter_tuning")))
m = unreal.load_asset("/Game/Main/Blueprint/Data/Gameplay/Mission/DA_Mission_GangWar")
say("DA_Mission_GangWar first={} table={} next={} endscreen={}".format(
    m.get_editor_property("first_step_id"), m.get_editor_property("dialogue_table"),
    m.get_editor_property("next_mission"), m.get_editor_property("show_end_screen_after_card")))
for s in m.get_editor_property("steps"):
    say("  step {} '{}' on={} next={} marker={} completes={}".format(
        s.get_editor_property("step_id"), s.get_editor_property("objective_text"), s.get_editor_property("complete_on_event"),
        s.get_editor_property("next_step_id"), s.get_editor_property("marker_target_id"), s.get_editor_property("completes_mission")))
say("  details {} | fail titles {} | restart '{}' | end '{}'".format(
    [str(t) for t in m.get_editor_property("passed_details")], {str(k): str(v) for k, v in dict(m.get_editor_property("fail_titles")).items()},
    m.get_editor_property("restart_from_checkpoint_text"), m.get_editor_property("end_screen_title")))
for dt in ("DT_Barks_Gang", "DT_Dialogue_GangWar"):
    t = unreal.load_asset("/Game/Main/Data/" + dt)
    say("{} rows: {}".format(dt, [str(r) for r in unreal.DataTableFunctionLibrary.get_data_table_row_names(t)]))

level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_sub.load_level("/Game/Main/Maps/L_Basti")
types = collections.Counter()
for a in actors_sub.get_all_level_actors():
    tags = [str(t) for t in a.tags]
    if "HVRaid" not in tags and "Raid.Restart" not in tags:
        continue
    extra = ""
    if isinstance(a, unreal.HVZoneTrigger):
        extra = " zone_index={}".format(a.get_editor_property("zone_index"))
    kind = next((t for t in tags if t not in ("HVRaid", "HVMarker") and ":" not in t), a.get_class().get_name())
    types[kind] += 1
    say("{} [{}] {} {}{}".format(a.get_actor_label(), a.get_class().get_name(), [t for t in tags if t != "HVRaid"],
                                 a.get_actor_location(), extra))
say("counts: " + str(dict(types)))
bhai = unreal.load_class(None, "/Game/Main/Blueprint/Character/NPC/Gang/BP_MoneyBhai.BP_MoneyBhai_C")
for a in actors_sub.get_all_level_actors():
    if a.get_class() == bhai:
        for c in a.get_components_by_class(unreal.HVDialogueComponent):
            say("placed Bhai {} rows {}".format(a.get_actor_label(), {str(k): str(v) for k, v in dict(c.get_editor_property("step_dialogue_rows")).items()}))

path = os.path.join(unreal.Paths.project_saved_dir(), "raid_verify.txt")
with open(path, "w", encoding="utf-8") as handle:
    handle.write("\n".join(out))
print("HVRAIDVERIFY wrote " + path)
