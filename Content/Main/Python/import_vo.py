"""
Voice-over import (Docs/Dialogue/Handover_VO_Pipeline.md). Re-runnable: existing sound assets are replaced in place.

  1. Imports the final takes Saved/VO_Review/Final/<Character>/*.mp3 (ElevenLabs, picked by the user) as SoundWaves
     into /Game/Main/Audio/VO/<Character>/ (asset name = DataTable row name, e.g. Bhai_02).
  2. Creates /Game/Main/Audio/SA_VO_Bark (3D falloff) and assigns it to the bark waves, so barks fade with distance.
     Dialogue lines play 2D (UHVDialogueSubsystem), so they need no attenuation.
  3. Sets each DataTable row's Voice from the "Voice" key in Content/Main/Data/*.json. Voiced rows also take the
     JSON's Line (subtitle = recorded audio); every other row and field stays as it is in the table.

Run in the open editor (Output Log > Python):  py "<Project>/Content/Main/Python/import_vo.py"
or headless with the editor closed:
  UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Change CHARACTERS below to import more voices later (folder name under Saved/VO_Review/Final).
"""
import glob
import io
import json
import os

import unreal

CHARACTERS = ["Bhai", "Gang", "Player", "Gupta", "Havaldar", "PoliceGuard", "Witness", "WitnessF"]
TABLES = [("/Game/Main/Blueprint/Data/DataTable/DT_Dialogue_Phase1", "Dialogue_Phase1.json"),
          ("/Game/Main/Data/DT_Dialogue_GangWar", "Dialogue_GangWar.json"),
          ("/Game/Main/Data/DT_Barks_Gang", "Barks_Gang.json"),
          ("/Game/Main/Data/DT_Barks_Police", "Barks_Police.json")]
# Rows played through PlayBark (3D, attached to the speaker) get SA_VO_Bark: every row in a Barks_*.json with a
# Duration > 0. Duration-0 rows there (cop questioning, bribe) run as a conversation, which plays 2D.
BARK_ROWS = set()

AUDIO_DIR = "/Game/Main/Audio"
ATTEN_PATH = AUDIO_DIR + "/SA_VO_Bark"
BARK_INNER_RADIUS = 400.0     # cm: full volume inside this
BARK_FALLOFF = 2500.0         # cm: fades to silent over this distance

EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
PROJECT = unreal.Paths.project_dir()
JSON_DIR = os.path.join(unreal.Paths.project_content_dir(), "Main", "Data")
errors = []


def log(text):
    unreal.log("HVVO " + str(text))
    print("HVVO " + str(text))


def import_character(name):
    src_dir = os.path.join(PROJECT, "Saved", "VO_Review", "Final", name)
    files = sorted(glob.glob(os.path.join(src_dir, "*.mp3")))
    if not files:
        errors.append("no mp3 files in " + src_dir)
        return []
    dest = "{}/VO/{}".format(AUDIO_DIR, name)
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", f)
        t.set_editor_property("destination_path", dest)
        t.set_editor_property("destination_name", os.path.splitext(os.path.basename(f))[0])
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", True)
        tasks.append(t)
    TOOLS.import_asset_tasks(tasks)
    paths = []
    for t in tasks:
        done = list(t.get_editor_property("imported_object_paths"))
        if not done:
            errors.append("import failed: " + t.get_editor_property("filename"))
        paths += done
    log("{}: imported {} of {} -> {}".format(name, len(paths), len(files), dest))
    return paths


def bark_attenuation():
    if EAL.does_asset_exist(ATTEN_PATH):
        return unreal.load_asset(ATTEN_PATH)
    asset = TOOLS.create_asset("SA_VO_Bark", AUDIO_DIR, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    try:
        s = asset.get_editor_property("attenuation")
        s.set_editor_property("attenuation_shape_extents", unreal.Vector(BARK_INNER_RADIUS, 0.0, 0.0))
        s.set_editor_property("falloff_distance", BARK_FALLOFF)
        asset.set_editor_property("attenuation", s)
    except Exception as exc:  # noqa - engine defaults still give a 3D falloff
        log("WARNING: attenuation values not set ({}); engine defaults used".format(exc))
    EAL.save_loaded_asset(asset)
    log("created " + ATTEN_PATH)
    return asset


def fill_table(path, json_name):
    """Merges ONLY the "Voice" links from the JSON into the table's current rows, so lines edited in the editor are
    kept. Rows missing from the table are reported, not added."""
    struct = unreal.HVDialogueLine.static_struct()
    dt = unreal.load_asset(path)
    if dt is None:
        errors.append("missing DataTable " + path)
        return
    with io.open(os.path.join(JSON_DIR, json_name), "r", encoding="utf-8-sig") as handle:
        voiced = {r["Name"]: r for r in json.load(handle) if r.get("Voice")}
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt))
    linked = 0
    for r in rows:
        src = voiced.get(r.get("Name"))
        if src:
            # Voiced rows also take the JSON's Line, so the subtitle always matches the recorded audio.
            r["Voice"] = src["Voice"]
            r["Line"] = src["Line"]
            linked += 1
    voices = voiced
    for name in set(voices) - {r.get("Name") for r in rows}:
        errors.append("{}: no row {} (Voice not linked)".format(path.split("/")[-1], name))
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json.dumps(rows, ensure_ascii=False), struct)
    if not ok:
        errors.append("DataTable refill failed: " + path)
    EAL.save_loaded_asset(dt)
    log("{}: voices linked {} ok={}".format(path.split("/")[-1], linked, ok))


def collect_bark_rows():
    for _, json_name in TABLES:
        if json_name.startswith("Barks_"):
            with io.open(os.path.join(JSON_DIR, json_name), "r", encoding="utf-8-sig") as handle:
                BARK_ROWS.update(r["Name"] for r in json.load(handle) if float(r.get("Duration") or 0) > 0)
    log("bark rows (3D): {}".format(len(BARK_ROWS)))


def verify():
    """Every row of every table must point at an existing sound."""
    for path, _ in TABLES:
        dt = unreal.load_asset(path)
        if dt is None:
            continue
        missing = []
        for r in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt)):
            v = str(r.get("Voice") or "")
            if not v or v == "None" or not EAL.does_asset_exist(v.split(".")[0]):
                missing.append(r.get("Name"))
        if missing:
            errors.append("{}: rows without a working Voice: {}".format(path.split("/")[-1], ", ".join(missing)))
        else:
            log("{}: every row voiced".format(path.split("/")[-1]))


collect_bark_rows()
atten = bark_attenuation()
for character in CHARACTERS:
    for obj_path in import_character(character):
        row = obj_path.split(".")[-1]
        if row in BARK_ROWS:
            wave = unreal.load_asset(obj_path)
            wave.set_editor_property("attenuation_settings", atten)
            EAL.save_loaded_asset(wave)
for table, json_name in TABLES:
    fill_table(table, json_name)
verify()

if errors:
    for e in errors:
        log("ERROR: " + e)
else:
    log("done, no errors")
