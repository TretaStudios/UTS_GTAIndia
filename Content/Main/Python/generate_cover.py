"""
Runs "Generate Cover" on every HV Cover Volume in the level that is open in the editor (same as the Details button).
Use it when the button doesn't show, or to re-bake all volumes at once. Add "clear" to only remove generated points.

Editor open:  python Plugins/BlueprintTools/Scripts/ue_remote.py run Content/Main/Python/generate_cover.py
Output Log > Python:  py "D:/Naresh/UnrealProject/GTAIndia/Content/Main/Python/generate_cover.py"
Then save the level (Ctrl+S) to keep the points.
"""
import sys
import unreal

CLEAR_ONLY = "clear" in [a.lower() for a in sys.argv[1:]]


def main():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    volumes = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.HVCoverVolume)
    if not volumes:
        print("HVCOVERGEN no HV Cover Volume in " + world.get_name())
        return
    for vol in volumes:
        if CLEAR_ONLY:
            vol.clear_generated()
        else:
            vol.generate_cover()
        print("HVCOVERGEN {}: {}".format(vol.get_actor_label(), vol.get_editor_property("last_result")))


main()
