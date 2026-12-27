"""Cookable vertex-colour overlay for the brush in front of menu panels."""
import unreal as ue

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
edit = ue.MaterialEditingLibrary
folder = "/Game/Materials"
path = folder + "/M_MenuBrush"
mat = (assets.load_asset(path) if assets.does_asset_exist(path)
       else ue.AssetToolsHelpers.get_asset_tools().create_asset(
            "M_MenuBrush", folder, ue.Material, ue.MaterialFactoryNew()))
mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("disable_depth_test", True)
edit.delete_all_material_expressions(mat)

# Match the pause panel's depth behaviour so a nearby rock face cannot
# hide the handle or the bristles. A fixed key light picks out the ferrules.
light = edit.create_material_expression(mat, ue.MaterialExpressionCustom, -400, 0)
sources = [("Paint", ue.MaterialExpressionVertexColor),
           ("N", ue.MaterialExpressionPixelNormalWS),
           ("V", ue.MaterialExpressionCameraVectorWS)]
pins = []
for name, _ in sources:
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", ue.Name(name))
    pins.append(pin)
light.set_editor_property("inputs", pins)
light.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
light.set_editor_property("code", """
float3 L = normalize(V + float3(-0.2,0.3,1.25));
float diffuse = 0.44 + 0.65 * saturate(dot(N,L));
return Paint.rgb * diffuse + 0.10 * pow(saturate(dot(N,normalize(L+V))),20.0);
""")
for i, (name, cls) in enumerate(sources):
    src = edit.create_material_expression(mat, cls, -760, i*130)
    assert edit.connect_material_expressions(src, "", light, name)
assert edit.connect_material_property(light, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
solid = edit.create_material_expression(mat, ue.MaterialExpressionConstant, -400, 180)
solid.set_editor_property("r", 1.0)
assert edit.connect_material_property(solid, "", ue.MaterialProperty.MP_OPACITY)
assert assets.save_loaded_asset(mat, False)
