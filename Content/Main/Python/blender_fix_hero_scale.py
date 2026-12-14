"""
Blender (headless) fix for the Mixamo/RPM hero: export an FBX whose bones all have scale 1 in UE.

Why: the UnityMigrator import gave SK_Test scale 100 on every bone -> IK in the ALS->Mixamo retarget explodes.
Source is the ORIGINAL Unity FBX (clean, meters, Armature scale 1); it is only read.

Run:
  "C:/Program Files/Blender Foundation/Blender 4.5/blender.exe" --background --factory-startup \
      --python Content/Main/Python/blender_fix_hero_scale.py -- <src.fbx> <out.fbx>
Steps (same as the manual Handover steps): unit scale 0.01 cm, scale x100, apply all transforms, rename armature to
"Armature" (UE drops it), export FBX Units Scale, no leaf bones, no animation.
"""
import sys
import bpy

src, out = sys.argv[sys.argv.index("--") + 1:][:2]
bpy.ops.wm.read_factory_settings(use_empty=True)
us = bpy.context.scene.unit_settings
us.system = 'METRIC'
us.scale_length = 0.01
us.length_unit = 'CENTIMETERS'

bpy.ops.import_scene.fbx(filepath=src, automatic_bone_orientation=False, ignore_leaf_bones=True)
arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
arm.name = "Armature"
meshes = [o for o in bpy.data.objects if o.type == 'MESH']

# meters -> centimeters: scale the root by 100, then bake into bones + vertices
bpy.ops.object.select_all(action='DESELECT')
for o in [arm] + meshes:
    o.select_set(True)
bpy.context.view_layer.objects.active = arm
# With scene unit 0.01 the FBX importer already turns meters into cm (it puts x100 on the armature object):
# just bake that object scale into bones + vertices. Guard: character must end up ~150-250 cm tall.
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
if not (150.0 < arm.dimensions.z < 250.0):
    raise RuntimeError("unexpected height after apply: %.2f" % arm.dimensions.z)

print("FIX armature scale", tuple(arm.scale), "dims", tuple(round(v, 2) for v in arm.dimensions))
for n in ["Hips", "RightArm", "RightHand"]:
    b = arm.data.bones.get(n)
    print("FIX", n, "head", tuple(round(v, 2) for v in b.head_local), "len", round(b.length, 2))
for m in meshes:
    print("FIX mesh", m.name, "scale", tuple(m.scale), "dims", tuple(round(v, 2) for v in m.dimensions))

bpy.ops.export_scene.fbx(
    filepath=out, use_selection=True, object_types={'ARMATURE', 'MESH'},
    global_scale=1.0, apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', use_space_transform=True,
    bake_space_transform=False, axis_forward='-Z', axis_up='Y',
    primary_bone_axis='Y', secondary_bone_axis='X', use_armature_deform_only=False, add_leaf_bones=False,
    bake_anim=False, mesh_smooth_type='FACE', use_mesh_modifiers=True)
print("FIX exported", out)
