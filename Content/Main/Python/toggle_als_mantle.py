"""
Adds (default) or removes (--remove) ALS's MantleComponent on BP_HVPlayer.

Mantle = vault/climb onto ledges ~0.5-2 m high (ALS 1 m and 2 m mantles). Triggered by Jump near a ledge
(keyboard Space, touch JUMP button) or automatically while falling with movement input.
Cost: only works while in the air with stick input, or once per Jump press; ~1.3 MB of animations. Fine on 4 GB.

Editor open:   Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/toggle_als_mantle.py"
               (add  --remove  to take it off). Close the BP_HVPlayer tab first if it is open.
Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file> [--remove]" -unattended -nosplash -nullrhi
Optional first arg --bp <object path> targets another Blueprint (used for testing on a scratch copy).
"""
import sys

import unreal

BP = "/Game/Main/Blueprint/Character/Player/BP_HVPlayer.BP_HVPlayer"
MANTLE_CLASS = "/ALSV4_CPP/AdvancedLocomotionV4/Blueprints/Components/MantleComponent.MantleComponent_C"
NAME = "MantleComponent"
BE = unreal.BlueprintEditTools


def report(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVMANTLE " + line)
            print("HVMANTLE " + line)


args = sys.argv[1:]
if "--bp" in args:
    BP = args[args.index("--bp") + 1]

if "--remove" in args:
    report(BE.remove_component(BP, NAME))
else:
    report(BE.add_component(BP, MANTLE_CLASS, NAME))
report(BE.compile_and_save(BP))
