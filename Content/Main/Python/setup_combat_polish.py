"""
Combat polish assets. Run AFTER the C++ build (editor closed, or the editor's Python console). Re-runnable.

  /Game/Main/Data/DA_Headgear     headgear list (Helmet, Cap = the two the old code had, with the offsets that were
                                  on BP_HVPlayer). Add more rows in the asset - no code needed. Assigned to
                                  BP_HVPlayer.HeadgearSet. Never overwritten once it exists.
  BP_Bhai / BP_Shopkeeper         DisplayName (shown over the enemy health bar)
Camera shakes need no assets: DA_Melee_* default to the code-made Light / Medium / Heavy shakes.
"""
import unreal

BE = unreal.BlueprintEditTools
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

PLAYER_BP = "/Game/Main/Blueprint/Character/Player/BP_HVPlayer"
NPC_DIR = "/Game/Main/Blueprint/Character/NPC/"
DA_PKG = "/Game/Main/Data/DA_Headgear"


def log(text):
    for line in str(text).splitlines():
        if line.strip():
            unreal.log("HVPOLISH " + line)
            print("HVPOLISH " + line)


def obj(pkg):
    return "{}.{}".format(pkg, pkg.split("/")[-1])


def item(item_id, name, mesh, loc, scale):
    entry = unreal.HVHeadgearItem()
    entry.set_editor_property("id", item_id)
    entry.set_editor_property("display_name", name)
    entry.set_editor_property("mesh", unreal.load_asset(mesh))
    entry.set_editor_property("offset", unreal.Transform(location=loc, rotation=[0.0, 0.0, 0.0], scale=scale))
    return entry


if not EAL.does_asset_exist(DA_PKG):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.HVHeadgearSet)
    da = TOOLS.create_asset("DA_Headgear", "/Game/Main/Data", unreal.HVHeadgearSet, factory)
    sphere = "/Engine/BasicShapes/Sphere"
    # Values copied from BP_HVPlayer before the old Helmet/Cap properties were removed.
    da.set_editor_property("items", [
        item("Helmet", "Helmet", sphere, [12.0, 2.0, 0.0], [0.27, 0.27, 0.25]),
        item("Cap", "Cap", sphere, [17.0, 2.0, 0.0], [0.1, 1.0, 1.0]),
    ])
    EAL.save_loaded_asset(da)
    log("created " + DA_PKG)
else:
    log(DA_PKG + " exists; keeping it")

log(BE.set_class_default(obj(PLAYER_BP), "HeadgearSet", obj(DA_PKG)))
log(BE.compile_and_save(obj(PLAYER_BP)))

for name, display in (("BP_Bhai", "Bhai"), ("BP_Shopkeeper", "Gupta")):
    bp = obj(NPC_DIR + name)
    log(BE.set_class_default(bp, "DisplayName", 'INVTEXT("{}")'.format(display)))
    log(BE.compile_and_save(bp))
log("done")
