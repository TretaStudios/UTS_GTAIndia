"""
Haptics (Docs/Plan_Improvements_2026-12-03.md, group c; handover Docs/Player/Handover_Haptics.md).

Creates in /Game/Main/Data/Haptics:
  FFE_Fire      0.08 s short punch (gun shot)
  FFE_MeleeHit  0.15 s (player gets punched)
  FFE_Death     1.2 s smooth ramp-down (player dies)
  DA_Haptics    UHVHapticsData pointing at the three FFEs (C++ defaults for Scale / MinInterval)
and sets BP_HVPlayerController -> Hafta|Haptics -> Haptics Data = DA_Haptics.

Safety: existing FFE / DA assets are KEPT as they are (your curve edits survive a re-run). Pass --force-curves
to rewrite the three FFE curves to the defaults below. The controller slot is only filled when EMPTY.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
Editor open:   close the BP_HVPlayerController tab, then Output Log > Python:  py "<this file>"
"""
import sys
import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
FOLDER = "/Game/Main/Data/Haptics"
DA_NAME = "DA_Haptics"
CONTROLLER_PKG = "/Game/Main/Blueprint/Data/PlayerController/BP_HVPlayerController"
CONTROLLER = CONTROLLER_PKG + ".BP_HVPlayerController"
FORCE_CURVES = "--force-curves" in " ".join(sys.argv)

# name -> (keys as (seconds, strength 0..1), smooth curve?, DA_Haptics property)
EFFECTS = {
    "FFE_Fire": ([(0.0, 0.9), (0.04, 0.7), (0.08, 0.0)], False, "fire"),
    "FFE_MeleeHit": ([(0.0, 1.0), (0.06, 0.85), (0.15, 0.0)], False, "melee_hit_taken"),
    "FFE_Death": ([(0.0, 1.0), (0.2, 0.9), (0.6, 0.45), (1.2, 0.0)], True, "death"),
}


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVHAPTICS " + line)
            print("HVHAPTICS " + line)


def make_effect(name, keys, smooth):
    pkg = FOLDER + "/" + name
    if EAL.does_asset_exist(pkg):
        effect = unreal.load_asset(pkg)
        if not FORCE_CURVES:
            log(pkg + " already exists - kept")
            return effect
    else:
        effect = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.ForceFeedbackEffect, unreal.ForceFeedbackEffectFactory())
        if not effect:
            log("ERROR: could not create " + pkg)
            return None
    unreal.HVHapticsComponent.set_effect_curve(effect, [unreal.Vector2D(t, v) for t, v in keys], smooth)
    EAL.save_loaded_asset(effect, False)
    log("wrote curve {} ({} keys, {:.2f} s)".format(pkg, len(keys), keys[-1][0]))
    return effect


def main():
    effects = {}
    for name, (keys, smooth, prop) in EFFECTS.items():
        effects[prop] = make_effect(name, keys, smooth)

    da_pkg = FOLDER + "/" + DA_NAME
    if EAL.does_asset_exist(da_pkg):
        da = unreal.load_asset(da_pkg)
        log(da_pkg + " already exists - only empty effect slots are filled")
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVHapticsData)
        da = unreal.AssetToolsHelpers.get_asset_tools().create_asset(DA_NAME, FOLDER, unreal.HVHapticsData, factory)
        if not da:
            log("ERROR: could not create " + da_pkg)
            return
        log("created " + da_pkg)
    for prop, effect in effects.items():
        if not effect:
            continue
        entry = da.get_editor_property(prop)
        if entry.get_editor_property("effect"):
            continue
        entry.set_editor_property("effect", effect)
        da.set_editor_property(prop, entry)  # structs come back as copies: write it back
        log("DA_Haptics.{} = {}".format(prop, effect.get_name()))
    EAL.save_loaded_asset(da, False)

    bp = unreal.load_asset(CONTROLLER_PKG)
    if not bp:
        log("ERROR: cannot load " + CONTROLLER_PKG)
        return
    cdo = unreal.get_default_object(bp.generated_class())
    current = cdo.get_editor_property("haptics_data")
    if current:
        log("BP_HVPlayerController.HapticsData already set to " + current.get_name() + " - kept")
        return
    log(BE.set_class_default(CONTROLLER, "HapticsData", da_pkg + "." + DA_NAME))
    log(BE.compile_and_save(CONTROLLER))
    cdo = unreal.get_default_object(unreal.load_asset(CONTROLLER_PKG).generated_class())
    log("check BP_HVPlayerController.HapticsData = {}".format(cdo.get_editor_property("haptics_data")))


main()
