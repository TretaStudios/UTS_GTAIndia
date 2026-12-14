"""
Cover v2 step A (Docs/Combat/Plan_Cover_v2.md): sets the bullet tracer on the gun data assets.
Only fills an EMPTY Tracer Cascade, so your own choice is kept when you re-run it.
The tracer assets are only referenced from Content/Marketplace (never edited).

Editor open:  python Plugins/BlueprintTools/Scripts/ue_remote.py run Content/Main/Python/setup_tracers.py
Headless:     UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script=<this file> -unattended -nosplash -nullrhi
"""
import unreal

FX = "/Game/Marketplace/Guns/MilitaryWeapDark/FX/"
DA = "/Game/Main/Blueprint/Data/DataAssets/Weapons/"
TRACERS = {
    DA + "DA_Weapon_Pistol": FX + "P_Pistol_Tracer_01",
    DA + "DA_Weapon_Pistol_Cop": FX + "P_Pistol_Tracer_01",
    DA + "DA_Weapon_Rifle": FX + "P_AssaultRifle_Tracer_01",
}


def main():
    for da_path, fx_path in TRACERS.items():
        da = unreal.load_asset(da_path)
        fx = unreal.load_asset(fx_path)
        if not da or not fx:
            print("HVTRACER missing: {} or {}".format(da_path, fx_path))
            continue
        if da.get_editor_property("tracer_cascade"):
            print("HVTRACER {} already has a tracer, kept".format(da_path))
            continue
        da.set_editor_property("tracer_cascade", fx)
        unreal.EditorAssetLibrary.save_loaded_asset(da, False)
        print("HVTRACER {} -> {}".format(da_path, fx_path))


main()
