"""
Melee hit window setup (Docs/Combat/Handover_HitReact.md): the lathi cop's attacks sweep the held lathi
(TraceSource = HeldWeapon). Player and Gupta keep the default AutoLimb (fastest-forward hand / foot), so they need
nothing. Re-runnable: it only sets the cop's TraceSource.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

COP = "/Game/Main/Blueprint/Data/Gameplay/Mission/DA_Melee_Cop"


def main():
    asset = unreal.load_asset(COP)
    if not asset:
        raise RuntimeError("cannot load " + COP)
    attacks = asset.get_editor_property("attacks")
    for atk in attacks:
        atk.set_editor_property("trace_source", unreal.HVMeleeTraceSource.HELD_WEAPON)
    asset.set_editor_property("attacks", attacks)
    unreal.EditorAssetLibrary.save_loaded_asset(asset)
    print("HVTRACE DA_Melee_Cop: {} attacks -> HeldWeapon".format(len(attacks)))


main()
