"""
Adds (default) or removes (--remove) ALS's DebugComponent on BP_HVPlayer.

With it: Tab overlay menu, ALS debug HUD/traces/shapes keys (the ALS controller only adds its debug input
mapping context when the pawn has this component).
Without it: no per-frame debug cost - REMOVE it before the phone 30 fps test (plan section 5).

Editor open:   Output Log > Cmd dropdown "Python" >  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/toggle_als_debug.py"
               (add  --remove  after the path to take it off again). Close the BP_HVPlayer tab first if it is open.
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file> [--remove]" -unattended -nosplash -nullrhi
"""
import sys

import unreal

BP = "/Game/Main/Blueprint/Character/Player/BP_HVPlayer.BP_HVPlayer"
DEBUG_CLASS = "/ALSV4_CPP/AdvancedLocomotionV4/Blueprints/Components/DebugComponent.DebugComponent_C"
NAME = "DebugComponent"
BE = unreal.BlueprintEditTools


def report(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVDEBUG " + line)
            print("HVDEBUG " + line)


if "--remove" in sys.argv[1:]:
    report(BE.remove_component(BP, NAME))
else:
    report(BE.add_component(BP, DEBUG_CLASS, NAME))
report(BE.compile_and_save(BP))
