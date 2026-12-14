"""
Sets which weapons show the white aim dot (DA_Weapon_* -> Crosshair Type). Re-runnable.
Player guns = Dot. NPC copies (Cop / Gang) = None (they never reach the player HUD).
When the dot shows (always / only aiming) is a PLAYER setting: UHVPlayerSettings::AimDotMode, not here.

Editor open:  python Plugins/BlueprintTools/Scripts/ue_remote.py run Content/Main/Python/set_aim_dot.py
Headless:     UnrealEditor-Cmd.exe GTAIndia.uproject -run=pythonscript -script=<this file> -unattended -nosplash -nullrhi
"""
import unreal

DA = "/Game/Main/Blueprint/Data/DataAssets/Weapons/"
CT = unreal.HVCrosshairType
SETTINGS = {
    DA + "DA_Weapon_Pistol": CT.DOT,
    DA + "DA_Weapon_Rifle": CT.DOT,
    DA + "DA_Weapon_Pistol_Cop": CT.NONE,
    DA + "DA_Weapon_Pistol_Gang": CT.NONE,
}


def main():
    for path, value in SETTINGS.items():
        da = unreal.load_asset(path)
        if not da:
            print("HVAIMDOT missing: {}".format(path))
            continue
        da.set_editor_property("crosshair_type", value)
        unreal.EditorAssetLibrary.save_loaded_asset(da, False)
        print("HVAIMDOT {} -> {}".format(path, value))


main()
