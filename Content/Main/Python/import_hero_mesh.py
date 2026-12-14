"""
Imports the Blender-fixed hero FBX (unit bone scale) as /Game/Main/Characters/Hero/SK_Hero, reuses the
_UMCharTest MI_Wolf3D_* materials by slot name, and checks the RightHand ref-pose scale is 1.

Run in the open editor (ue_remote.py run ...). Arg 1 = FBX path (default D:/Naresh/Assets/HeroFix/SK_Hero.fbx).
"""
import sys
import unreal

FBX = sys.argv[1] if len(sys.argv) > 1 else "D:/Naresh/Assets/HeroFix/SK_Hero.fbx"
DEST = "/Game/Main/Characters/Hero"
MAT_DIR = "/Game/Marketplace/_UMCharTest/Materials/"

ui = unreal.FbxImportUI()
ui.import_mesh = True
ui.import_as_skeletal = True
ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
ui.import_animations = False
ui.import_materials = False
ui.import_textures = False
ui.create_physics_asset = True
ui.skeletal_mesh_import_data.convert_scene = True
ui.skeletal_mesh_import_data.force_front_x_axis = False

task = unreal.AssetImportTask()
task.filename = FBX
task.destination_path = DEST
task.destination_name = "SK_Hero"
task.automated = True
task.replace_existing = True
task.save = True
task.options = ui
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
print("@@ imported", list(task.imported_object_paths))

sk = unreal.load_asset(DEST + "/SK_Hero")
mats = sk.get_editor_property("materials")
for m in mats:
    slot = str(m.material_slot_name)
    mi = unreal.load_asset(MAT_DIR + "MI_" + slot) if unreal.EditorAssetLibrary.does_asset_exist(MAT_DIR + "MI_" + slot) else None
    if mi:
        m.material_interface = mi
    print("@@ slot", slot, "->", mi.get_name() if mi else "(none)")
sk.set_editor_property("materials", mats)
unreal.EditorAssetLibrary.save_loaded_asset(sk)

# verify unit bone scale + facing via a throwaway IK rig controller on a transient rig
rig = unreal.new_object(unreal.IKRigDefinition)
c = unreal.IKRigController.get_controller(rig)
c.set_skeletal_mesh(sk)
for b in ["Hips", "RightHand", "LeftToeBase", "Head"]:
    t = c.get_ref_pose_transform_of_bone(b)
    print("@@", b, "scale (%.3f %.3f %.3f)" % (t.scale3d.x, t.scale3d.y, t.scale3d.z),
          "pos (%.1f %.1f %.1f)" % (t.translation.x, t.translation.y, t.translation.z))
print("@@ skeleton", sk.skeleton.get_path_name(), "bounds", sk.get_bounds().box_extent)
