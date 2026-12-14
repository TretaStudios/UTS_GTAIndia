"""
Cover step 1 (Docs/Combat/Plan_Cover.md): creates /Game/Main/Data/DA_CoverTuning (UHVCoverTuning, C++ defaults)
and assigns it to BP_HVGameMode -> Cover Tuning.

Safety: an existing DA_CoverTuning is kept as it is. The game mode slot is only filled when EMPTY.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
FOLDER = "/Game/Main/Data"
NAME = "DA_CoverTuning"
GAMEMODE_PKG = "/Game/Main/Blueprint/Data/Gamemode/BP_HVGameMode"
GAMEMODE = GAMEMODE_PKG + ".BP_HVGameMode"


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVCOVER " + line)
            print("HVCOVER " + line)


def main():
    pkg = FOLDER + "/" + NAME
    if EAL.does_asset_exist(pkg):
        log(pkg + " already exists - kept")
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVCoverTuning)
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.HVCoverTuning, factory)
        if not asset:
            log("ERROR: could not create " + pkg)
            return
        EAL.save_loaded_asset(asset)
        log("created " + pkg)

    bp = unreal.load_asset(GAMEMODE_PKG)
    if not bp:
        log("ERROR: cannot load " + GAMEMODE_PKG)
        return
    cdo = unreal.get_default_object(bp.generated_class())
    current = cdo.get_editor_property("cover_tuning")
    if current:
        log("BP_HVGameMode.CoverTuning already set to " + current.get_name() + " - kept")
        return
    log(BE.set_class_default(GAMEMODE, "CoverTuning", pkg + "." + NAME))
    log(BE.compile_and_save(GAMEMODE))


main()
