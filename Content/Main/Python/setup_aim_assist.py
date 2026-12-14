"""
M3 extra: aim assist. Run AFTER the C++ build. Safe to re-run (an existing DA_AimAssist keeps your values).

Does:
  1. /Game/Main/Data/Weapons/DA_AimAssist   UHVAimAssistTuning (C++ defaults: 15 deg snap, 0.5 friction, 2 deg/s magnet)
  2. BP_HVPlayer -> AimAssist component: Tuning = DA_AimAssist

Results: <Project>/Saved/AimAssistSetup.txt
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   close BP_HVPlayer's tab, then Output Log > Python:  py "<this file>"
"""
import os

import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

DA_DIR = "/Game/Main/Data/Weapons"
DA_PATH = DA_DIR + "/DA_AimAssist"
BP_PLAYER = "/Game/Main/Blueprint/Character/Player/BP_HVPlayer"

RESULT = os.path.join(unreal.Paths.project_saved_dir(), "AimAssistSetup.txt")
LINES = []


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVAIM " + line)
            print("HVAIM " + line)
            LINES.append(line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


try:
    if EAL.does_asset_exist(DA_PATH):
        log("DA_AimAssist exists; keeping your values")
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVAimAssistTuning)
        da = TOOLS.create_asset("DA_AimAssist", DA_DIR, unreal.HVAimAssistTuning, factory)
        EAL.save_loaded_asset(da)
        log("created " + DA_PATH)
    log(BE.set_component_default(obj(BP_PLAYER), "AimAssist", "Tuning", obj(DA_PATH)))
    log(BE.compile_and_save(obj(BP_PLAYER)))
    log("done")
except Exception as exc:  # noqa: BLE001
    log("FAILED: {}".format(exc))
    raise
finally:
    with open(RESULT, "w") as handle:
        handle.write("\n".join(LINES))
