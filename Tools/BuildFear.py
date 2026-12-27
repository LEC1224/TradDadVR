"""Rebuild the translucent peripheral mask with the Unreal Python commandlet."""

import unreal as ue

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
edit = ue.MaterialEditingLibrary
folder = "/Game/Materials"
path = folder + "/M_Fear"
material = (assets.load_asset(path) if assets.does_asset_exist(path)
            else ue.AssetToolsHelpers.get_asset_tools().create_asset(
                "M_Fear", folder, ue.Material, ue.MaterialFactoryNew()))
material.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("two_sided", True)
material.set_editor_property("disable_depth_test", True)
material.set_editor_property("use_translucency_vertex_fog", False)


def node(kind, x, y, **fields):
    # The pawn roots these expressions during commandlet startup.
    cls = getattr(ue, "MaterialExpression" + kind)
    expr = next((e for e in ue.ObjectIterator(cls) if e.get_outer() == material
                 and e.get_editor_property("material_expression_editor_x") == x
                 and e.get_editor_property("material_expression_editor_y") == y), None)
    if not expr:
        expr = edit.create_material_expression(material, cls, x, y)
    for key, value in fields.items():
        expr.set_editor_property(key, value)
    return expr


# A mobile forward pass has no HDR vignette. Compute the angle from each
# eye's own ray to the head-facing plane, independent of stereo UV layout.
sources = {
    "Ray": node("CameraVectorWS", -800, -240),
    "Facing": node("PixelNormalWS", -800, -80),
    "Fear": node("ScalarParameter", -800, 80, parameter_name="Fear", default_value=0.),
    "Panic": node("ScalarParameter", -800, 240, parameter_name="Panic", default_value=0.),
    "SummitFade": node("ScalarParameter", -800, 400, parameter_name="SummitFade", default_value=0.),
}
inputs = []
for pin in sources:
    entry = ue.CustomInput()
    entry.set_editor_property("input_name", ue.Name(pin))
    inputs.append(entry)
mask = node("Custom", -440, -140, inputs=inputs, description="Peripheral vision",
            output_type=ue.CustomMaterialOutputType.CMOT_FLOAT1, code="""
float offAxis = 1.0 - saturate(abs(dot(Ray, Facing)));
// At full panic, focus narrows to a clear central 10 degrees with
// a smooth falloff to black at 32 degrees. Never move the camera.
float inner = lerp(lerp(0.18, 0.045, Fear), 0.015, Panic);
float outer = lerp(0.38, 0.152, Panic);
float rim = smoothstep(inner, outer, offAxis);
// Full black must also cover the normally clear centre of both eyes.
return lerp(lerp(0.94, 1.0, Panic) * Fear * rim, 1.0, SummitFade);
""")
for pin, source in sources.items():
    assert edit.connect_material_expressions(source, "", mask, pin)
assert edit.connect_material_property(mask, "", ue.MaterialProperty.MP_OPACITY)
assert edit.connect_material_property(node("Constant", -230, -330, r=0.), "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
assert assets.save_loaded_asset(material, False)
ue.log("Saved peripheral vision material")
