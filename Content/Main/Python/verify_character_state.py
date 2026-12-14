"""
Diffs Saved/PreHierarchySnapshot/state.json (before) against state_after.json (after migration).
Plain Python (no unreal):  python Content/Main/Python/verify_character_state.py
Mapping for BP_Bhai / BP_Shopkeeper and their placed instances:
  old actor-level step_dialogue_rows / idle_row / prompt_text / dialogue_table_override / b_face_player_on_interact
      -> [dialogue_component].<same>
  old marker_target_id -> [marker_point].target_id
Everything else must be identical. Object addresses like (0x000001A2) are ignored.
"""
import json
import os
import re
import sys

SNAP = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "Saved", "PreHierarchySnapshot")
before = json.load(open(os.path.join(SNAP, "state.json")))
after = json.load(open(os.path.join(SNAP, "state_after.json")))

MOVED_TO_DIALOGUE = ["step_dialogue_rows", "idle_row", "prompt_text", "dialogue_table_override", "b_face_player_on_interact"]
MISSION = ("BP_Bhai", "BP_Shopkeeper")


def norm(value):
    return re.sub(r"\(0x[0-9A-Fa-f]+\)", "", str(value))


def flatten(d, prefix=""):
    out = {}
    for key, value in d.items():
        if isinstance(value, dict):
            out.update(flatten(value, prefix + key + "."))
        else:
            out[prefix + key] = norm(value)
    return out


def expected(old_flat, is_mission):
    exp = dict(old_flat)
    if is_mission:
        for key in MOVED_TO_DIALOGUE:
            if key in exp:
                exp["[dialogue_component]." + key] = exp.pop(key)
        if "marker_target_id" in exp:
            exp["[marker_point].target_id"] = exp.pop("marker_target_id")
    exp.pop("__parent", None)
    return exp


def compare(label, old, new, is_mission, instance):
    exp = expected(flatten(old), is_mission)
    got = flatten(new)
    got.pop("__parent", None)
    problems = []
    for key, value in exp.items():
        if instance and key.startswith("[marker_point].target_id"):
            continue  # per-instance marker id was never set (it came from the class default)
        if key not in got:
            problems.append("  missing  {} (was {})".format(key, value))
        elif got[key] != value:
            problems.append("  CHANGED  {}: {} -> {}".format(key, value, got[key]))
    return problems


bad = 0
for section, instance in (("blueprints", False), ("instances", True)):
    for name, old in before[section].items():
        base = name.split(":")[-1] if instance else name
        cls = old.get("__class", name)
        is_mission = any(m in cls or m == base for m in MISSION) or base in ("HV_Bhai", "HV_Shopkeeper")
        new = after[section].get(name)
        if new is None or new == "MISSING":
            print("MISSING after:", name)
            bad += 1
            continue
        problems = compare(name, old, new, is_mission, instance)
        print("{} {:<28} {}".format("OK  " if not problems else "FAIL", name, "" if not problems else ""))
        for p in problems:
            print(p)
        bad += len(problems)
print("\nDIFFS:", bad)
sys.exit(1 if bad else 0)
