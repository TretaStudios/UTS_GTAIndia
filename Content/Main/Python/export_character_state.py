"""
Character hierarchy refactor (Docs/Architecture/CharacterHierarchy.md): dump CDO + placed-instance values of the
character Blueprints to JSON so they can be diffed after the migration.

  Before the refactor build:  python export_character_state.py            -> Saved/PreHierarchySnapshot/state.json
  After migration (verify):   --out Saved/PreHierarchySnapshot/state_after.json  then migrate script diffs them.

Headless (editor closed):
UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import json
import os
import sys

import unreal

PROJECT = unreal.Paths.project_dir()
SNAP = os.path.join(PROJECT, "Saved", "PreHierarchySnapshot")
OUT = os.path.join(SNAP, "state.json")
if os.environ.get("HV_SNAPSHOT_OUT"):  # headless -script can't take arguments: set this env var instead
    OUT = os.environ["HV_SNAPSHOT_OUT"]

NPC_DIR = "/Game/Main/Blueprint/Character/NPC/"
BPS = {
    "BP_HVPlayer": "/Game/Main/Blueprint/Character/Player/BP_HVPlayer",
    "BP_NPC": NPC_DIR + "BP_NPC",
    "BP_NPC_Action": NPC_DIR + "BP_NPC_Action",
    "BP_NPC_Action_Police": NPC_DIR + "BP_NPC_Action_Police",
    "BP_NPC_Civ": NPC_DIR + "BP_NPC_Civ",
    "BP_NPC_Gang": NPC_DIR + "BP_NPC_Gang",
    "BP_Bhai": NPC_DIR + "BP_Bhai",
    "BP_Shopkeeper": NPC_DIR + "BP_Shopkeeper",
}
MAPS = ["/Game/Main/Maps/L_Lane", "/Game/Main/Maps/PlayArea"]

# Properties to read, by (python snake_case) name. Missing ones are skipped (they may not exist on that class).
ACTOR_PROPS = [
    "team", "team_color", "combat_style", "display_name", "step_dialogue_rows", "idle_row", "prompt_text",
    "dialogue_table_override", "b_face_player_on_interact", "marker_target_id", "appearance", "shirt_colors",
    "shirt_material_slots", "shirt_color_parameter", "head_attach_bone", "headgear_set", "face_cover_mesh",
    "start_money", "crime_flag_duration", "b_apply_team_color", "b_apply_mobile_optimizations", "b_cast_shadow",
    "b_throttle_by_distance", "surrender_row", "paid_idle_row", "surrender_health_fraction", "attack_interval",
    "attack_range", "turn_speed", "b_return_home_after_paying", "home_tolerance", "return_timeout",
]
COMPONENTS = {
    "health_component": ["max_health", "team", "b_regenerates", "regen_delay", "regen_rate", "regen_step", "b_allow_friendly_fire"],
    "combat_component": ["melee_data", "b_debug_draw", "b_enable_hit_stop"],
    "interaction_component": ["radius", "scan_interval", "min_facing_dot"],
    "inventory_component": ["weapon_data", "b_auto_equip_on_pickup"],
    "marker_point": ["target_id", "relative_location"],
    "dialogue_component": ["step_dialogue_rows", "idle_row", "prompt_text", "dialogue_table_override", "b_face_player_on_interact"],
}


def val(v):
    try:
        return str(v)
    except Exception as exc:  # noqa
        return "<unprintable {}>".format(exc)


def dump_obj(obj):
    data = {}
    for name in ACTOR_PROPS:
        try:
            data[name] = val(obj.get_editor_property(name))
        except Exception:
            pass
    for comp_name, props in COMPONENTS.items():
        comp = None
        try:
            comp = obj.get_editor_property(comp_name)
        except Exception:
            pass
        if comp is None and isinstance(obj, unreal.Actor):
            # Blueprint-added (SCS) components are not properties of the CDO: find them on the actor by class.
            cls_name = {"dialogue_component": "HVDialogueComponent", "marker_point": "HVMarkerPointComponent"}.get(comp_name)
            if cls_name and hasattr(unreal, cls_name):
                found = obj.get_components_by_class(getattr(unreal, cls_name))
                comp = found[0] if found else None
        if comp is None:
            continue
        sub = {}
        for p in props:
            try:
                sub[p] = val(comp.get_editor_property(p))
            except Exception:
                pass
        data["[" + comp_name + "]"] = sub
    return data


state = {"blueprints": {}, "instances": {}}
for name, pkg in BPS.items():
    cls = unreal.load_object(None, "{0}.{1}_C".format(pkg, pkg.split("/")[-1]))
    if cls is None:
        state["blueprints"][name] = "MISSING"
        continue
    cdo = unreal.get_default_object(cls)
    state["blueprints"][name] = dump_obj(cdo)
    state["blueprints"][name]["__parent"] = val(cls.get_super_class() if hasattr(cls, "get_super_class") else "?")

level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# Blueprint-added components only exist on spawned actors: spawn a throw-away one per mission BP (never saved).
if unreal.EditorAssetLibrary.does_asset_exist(MAPS[0]):
    level_sub.load_level(MAPS[0])
    for name in ("BP_Bhai", "BP_Shopkeeper"):
        pkg = BPS[name]
        cls = unreal.load_object(None, "{0}.{1}_C".format(pkg, pkg.split("/")[-1]))
        temp = actors_sub.spawn_actor_from_class(cls, unreal.Vector(0, 0, 5000))
        if temp:
            for key, value in dump_obj(temp).items():
                if key.startswith("["):
                    state["blueprints"][name][key] = value
            actors_sub.destroy_actor(temp)

for map_path in MAPS:
    if not unreal.EditorAssetLibrary.does_asset_exist(map_path):
        continue
    level_sub.load_level(map_path)
    for actor in actors_sub.get_all_level_actors():
        cname = actor.get_class().get_name()
        if cname in ("BP_Bhai_C", "BP_Shopkeeper_C", "BP_HVPlayer_C") or "BP_NPC" in cname:
            state["instances"]["{}:{}".format(map_path.split("/")[-1], actor.get_actor_label())] = dict(
                dump_obj(actor), __class=cname, __location=val(actor.get_actor_location()), __rotation=val(actor.get_actor_rotation()))

os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, "w") as handle:
    json.dump(state, handle, indent=2, sort_keys=True)
unreal.log("HVSNAPSHOT wrote " + OUT)
print("HVSNAPSHOT wrote " + OUT)
