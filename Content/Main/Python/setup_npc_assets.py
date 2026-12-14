"""
Creates the optimised ALS NPC (run with the editor CLOSED after the C++ build, or from the editor Python console).

  /Game/Main/Anims/ABP_HVNPC                          copy of the trimmed ABP_HVPlayer (foot IK off) - NPC-only
                                                      trims later won't touch the player
  /Game/Main/Blueprint/Character/NPC/BP_NPC           copy of ALS_CharacterBP -> reparented to AHVNPCCharacter,
                                                      Mantle + Debug components removed, anim class = ABP_HVNPC
  BP_HVPlayerController.TestNPCClass = BP_NPC          (dev menu AI tab spawns it)

Never overwrites: existing copies are kept (delete them to regenerate). Defaults are re-applied each run.

UnrealEditor-Cmd.exe "<Project>.uproject" -run=pythonscript -script="<this file>" -unattended -nosplash -nullrhi
"""
import unreal

BE = unreal.BlueprintEditTools
AB = unreal.AnimBlueprintEditTools
EAL = unreal.EditorAssetLibrary

ALS_CHAR = "/ALSV4_CPP/AdvancedLocomotionV4/Blueprints/CharacterLogic/ALS_CharacterBP.ALS_CharacterBP"
PLAYER_ABP = "/Game/Main/Anims/ABP_HVPlayer.ABP_HVPlayer"
NPC_ABP_PKG = "/Game/Main/Anims/ABP_HVNPC"
NPC_PKG = "/Game/Main/Blueprint/Character/NPC/BP_NPC"
CONTROLLER = "/Game/Main/Blueprint/Data/PlayerController/BP_HVPlayerController.BP_HVPlayerController"


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVNPC " + line)
            print("HVNPC " + line)


def duplicate(src, dst_pkg):
    if EAL.does_asset_exist(dst_pkg):
        log(dst_pkg + " exists; keeping it")
        return False
    log(AB.duplicate_asset(src, dst_pkg))
    return True


# 1. NPC AnimBP (starts identical to the player's trimmed one; bEnableFootIK is already False on the copy source).
duplicate(PLAYER_ABP, NPC_ABP_PKG)
log(BE.set_class_default(obj(NPC_ABP_PKG), "bEnableFootIK", "False"))
log(BE.compile_and_save(obj(NPC_ABP_PKG)))

# 2. BP_NPC
created = duplicate(ALS_CHAR, NPC_PKG)
bp = obj(NPC_PKG)
log(BE.reparent_blueprint(bp, "/Script/GTAIndia.HVNPCCharacter"))
if created:
    # Mantle (ledge climbing) and Debug are player/dev features - NPCs never need them.
    log(BE.remove_component(bp, "MantleComponent"))
    log(BE.remove_component(bp, "DebugComponent"))
log(BE.set_component_default(bp, "CharacterMesh0", "AnimClass", obj(NPC_ABP_PKG) + "_C"))
# ALS_CharacterBP saves its own values for these, which override the C++ defaults - write ours into the BP.
log(BE.set_class_default(bp, "AIControllerClass", "/Script/AIModule.AIController"))   # no Behavior Tree
log(BE.set_class_default(bp, "AutoPossessAI", "PlacedInWorldOrSpawned"))            # spawned NPCs get a controller
log(BE.set_component_default(bp, "CharacterMesh0", "bEnableUpdateRateOptimizations", "True"))
log(BE.set_component_default(bp, "CharacterMesh0", "VisibilityBasedAnimTickOption", "OnlyTickMontagesWhenNotRendered"))
log(BE.set_component_default(bp, "CharacterMesh0", "bComponentUseFixedSkelBounds", "True"))
log(BE.set_component_default(bp, "CharacterMesh0", "bGenerateOverlapEvents", "False"))
log(BE.set_component_default(bp, "CollisionCylinder", "bGenerateOverlapEvents", "False"))
log(BE.compile_and_save(bp))

# 3. Dev menu AI tab spawns BP_NPC.
log(BE.set_class_default(CONTROLLER, "TestNPCClass", bp + "_C"))
log(BE.compile_and_save(CONTROLLER))
log("done")
