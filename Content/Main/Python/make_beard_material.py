"""
Mobile beard material (2026-12-08). Builds /Game/Main/Materials/Character/M_HV_Beard from the Pirate hair textures
(Marketplace assets are only read, never changed) and assigns it to /Game/Main/Mesh/Character/Beard/SM_Beard.

vs M_Pirate_Hair_1: Default Lit + Fully Rough (darkens at night like the face; no specular cost) instead of Unlit
emissive; plain alpha-test opacity mask instead of the DitherTemporalAA function (grainy on mobile: no TAA); 2 texture
samplers instead of 3. Masked + two-sided kept (hair cards). Re-runnable: rebuilds the material graph.
Run in the open editor:  py "<Project>/Content/Main/Python/make_beard_material.py"
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
ALBEDO = "/Game/Marketplace/Character/Pirate/Textures/Pirate_Hair/T_Pirate_Hair_Albedo_01"
ALPHA = "/Game/Marketplace/Character/Pirate/Textures/Pirate_Hair/T_Pirate_Hair_Alpha"
MAT = "/Game/Main/Materials/Character/M_HV_Beard"
MESH = "/Game/Main/Mesh/Character/Beard/SM_Beard"
CLIP = 0.3333  # same as the source material
LIT = True     # False = Unlit (cheapest, ~107 PS instr on PC stats, but stays bright at night). True = ~272 PS instr.

if EAL.does_asset_exist(MAT):
    m = unreal.load_asset(MAT)
    MEL.delete_all_material_expressions(m)
else:
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_HV_Beard", "/Game/Main/Materials/Character",
                                                               unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT if LIT else unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("two_sided", True)
m.set_editor_property("fully_rough", True)
m.set_editor_property("opacity_mask_clip_value", CLIP)
m.set_editor_property("used_with_skeletal_mesh", True)

albedo = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSample, -400, 0)
albedo.set_editor_property("texture", unreal.load_asset(ALBEDO))
alpha = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSample, -400, 300)
alpha.set_editor_property("texture", unreal.load_asset(ALPHA))
MEL.connect_material_property(albedo, "RGB", unreal.MaterialProperty.MP_BASE_COLOR if LIT else unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.connect_material_property(alpha, "R", unreal.MaterialProperty.MP_OPACITY_MASK)

MEL.recompile_material(m)
EAL.save_loaded_asset(m)

mesh = unreal.load_asset(MESH)
slots = mesh.get_editor_property("static_materials")
for i in range(len(slots)):
    mesh.set_material(i, m)
EAL.save_loaded_asset(mesh)

s = MEL.get_statistics(m)
print("BEARD M_HV_Beard: vs={} ps={} samplers={} ; SM_Beard slots set={}".format(
    s.num_vertex_shader_instructions, s.num_pixel_shader_instructions, s.num_samplers, len(slots)))
