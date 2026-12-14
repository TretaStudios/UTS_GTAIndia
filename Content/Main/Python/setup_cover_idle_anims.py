"""
Uses the anims from /Game/Main/Anims/AnimationSequence/Player/Covered in DA_CoverTuning (user request 2026-12-01):
  High Idle            <- Cover_Idle          (standing against a wall, high cover)
  Low Idle Left        <- Cover_IdleCrouch    (crouched behind low cover, leans left; Right keeps anim_CoverDown_Idle_Right)
  Pose Yaw Offset L/R  <- 180                 (back to the wall)
  Slide Right          <- Running_Slide       (only if empty; AI picks Left or Right at random)
The shuffle (Loop) and look-around (Look) anims stay the anim_CoverDown_* ones. Old values are printed so you can
put them back in DA_CoverTuning -> Anim by hand.

Editor closed: UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

EAL = unreal.EditorAssetLibrary
DA_PATH = "/Game/Main/Data/DA_CoverTuning"
DIR = "/Game/Main/Anims/AnimationSequence/Player/Covered/"
ALS_SKELETON = "ALS_Mannequin_Skeleton"

# property, anim, overwrite an existing value?
SETS = [
    ("high_idle", "Cover_Idle", True),
    ("low_idle_left", "Cover_IdleCrouch", True),
    # Cover_IdleCrouch leans to the character's LEFT (measured), so the right side keeps its own anim:
    ("low_idle_right", "/Game/Main/Anims/AnimationSequence/Player/Cover/anim_CoverDown_Idle_Right", True),
    ("slide_right", "Running_Slide", False),
]


def log(text):
    unreal.log("HVCOVERIDLE " + str(text))
    print("HVCOVERIDLE " + str(text))


da = unreal.load_asset(DA_PATH)
if not da:
    log("ERROR: " + DA_PATH + " missing")
else:
    for prop, name, overwrite in SETS:
        anim = unreal.load_asset(name if name.startswith("/") else DIR + name)
        if not anim:
            log("missing " + DIR + name)
            continue
        skeleton = anim.get_editor_property("skeleton")
        skel_name = skeleton.get_name() if skeleton else "None"
        if skel_name != ALS_SKELETON:
            log("SKIPPED {}: skeleton is {} (needs {} - retarget it first)".format(name, skel_name, ALS_SKELETON))
            continue
        old = da.get_editor_property(prop)
        if old and not overwrite:
            log("{} already {} - kept".format(prop, old.get_name()))
            continue
        da.set_editor_property(prop, anim)
        log("{}: {} -> {} ({:.2f} s, root motion {})".format(prop, old.get_name() if old else "None", name,
                                                         anim.get_play_length(), anim.get_editor_property("enable_root_motion")))
    # Back to the wall (the anims are made that way; 2026-12-01 fix). Written explicitly so the asset shows it.
    for prop in ("pose_yaw_offset_left", "pose_yaw_offset_right"):
        if hasattr(da, "get_editor_property"):
            try:
                log("{}: {} -> 180".format(prop, da.get_editor_property(prop)))
                da.set_editor_property(prop, 180.0)
            except Exception as error:
                log("could not set {}: {}".format(prop, error))
    EAL.save_loaded_asset(da, False)
    log("saved " + DA_PATH)
