"""
Melee combat assets. Run AFTER the C++ build (editor closed, or the editor's Python console). Re-runnable.

Creates (kept if they exist; the attack lists are re-applied only when the asset is new):
  /Game/Main/Data/DA_Melee_Player   combo = AM_Attack_01 -> 02 -> 03   (AM_Attack_04 = charged, unused for now)
  /Game/Main/Data/DA_Melee_Gupta    his attacks = AM_Attack_01, 02, weaker and slower
Then assigns them to the CombatComponent of BP_HVPlayer and BP_Shopkeeper.

The montages have no anim notifies, so HitTime / ChainOpenTime are guesses in SECONDS: tune them in the data
assets while watching the punch (DA_Melee_Player > Attacks).
"""
import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

DATA_DIR = "/Game/Main/Data"
MONTAGE_DIR = "/Game/Main/Anims/Montage/Player/Armed/Punch/"
PLAYER_BP = "/Game/Main/Blueprint/Character/Player/BP_HVPlayer"
SHOP_BP = "/Game/Main/Blueprint/Character/NPC/BP_Shopkeeper"


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVCOMBAT " + line)
            print("HVCOMBAT " + line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def attack(montage, damage, hit, chain, rate=1.0, knock=250.0):
    a = unreal.HVMeleeAttack()
    a.set_editor_property("montage", unreal.load_asset(MONTAGE_DIR + montage))
    a.set_editor_property("play_rate", rate)
    a.set_editor_property("damage", damage)
    a.set_editor_property("hit_time", hit)
    a.set_editor_property("chain_open_time", chain)
    a.set_editor_property("knockback_impulse", knock)
    return a


def make(name, attacks, **props):
    path = DATA_DIR + "/" + name
    if EAL.does_asset_exist(path):
        da = unreal.load_asset(path)
        if len(da.get_editor_property("attacks")) > 0:
            log(name + " exists; keeping your tuning")
            return da
        log(name + " exists but is empty; filling it")
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HVMeleeDataAsset)
        da = TOOLS.create_asset(name, DATA_DIR, unreal.HVMeleeDataAsset, factory)
    da.set_editor_property("attacks", attacks)
    for key, value in props.items():
        da.set_editor_property(key, value)
    EAL.save_loaded_asset(da)
    log("created " + path)
    return da


make("DA_Melee_Player",
     [attack("AM_Attack_01", 15.0, 0.30, 0.42),
      attack("AM_Attack_02", 15.0, 0.30, 0.42),
      attack("AM_Attack_03", 20.0, 0.50, 1.50, knock=400.0)],
     stagger_time=0.25, combo_reset_time=0.6, buffer_time=0.3)

make("DA_Melee_Gupta",
     [attack("AM_Attack_01", 5.0, 0.35, 0.6, rate=0.9, knock=150.0),
      attack("AM_Attack_02", 5.0, 0.35, 0.6, rate=0.9, knock=150.0)],
     stagger_time=0.35, combo_reset_time=2.0, hit_stop_time=0.0, lock_movement_while_attacking=False)

for bp, da in ((PLAYER_BP, "DA_Melee_Player"), (SHOP_BP, "DA_Melee_Gupta")):
    log(BE.set_component_default(obj(bp), "CombatComponent", "MeleeData", obj(DATA_DIR + "/" + da)))
    log(BE.compile_and_save(obj(bp)))
log("done")
