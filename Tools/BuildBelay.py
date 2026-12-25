"""Rebuild the station material with Unreal Python, -NullRHI and -NoShaderCompile."""

import unreal as ue

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
edit = ue.MaterialEditingLibrary
path = "/Game/Materials/M_Belay"
# Keep the draw, sling, and locker on the same mobile shader as rack gear.
# Only this copy for fixed hardware needs the grit texture.
material = (assets.load_asset(path) if assets.does_asset_exist(path)
            else assets.duplicate_asset("/Game/Materials/M_Protection", path))


def node(kind, x, y, **fields):
    cls = getattr(ue, "MaterialExpression" + kind)
    existing = next((e for e in ue.ObjectIterator(cls) if e.get_outer() == material
                     and e.get_editor_property("material_expression_editor_x") == x
                     and e.get_editor_property("material_expression_editor_y") == y), None)
    expr = existing or edit.create_material_expression(material, cls, x, y)
    for key, value in fields.items():
        expr.set_editor_property(key, value)
    return expr


inputs = []
for name in ("Tint", "UV", "Grain"):
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", ue.Name(name))
    inputs.append(pin)

wear = node("Custom", -510, -400, description="Weathered bolt hangers", inputs=inputs,
            output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code="""
// Hangers have local coordinates. Other parts of the station have zero UVs.
float2 cm = (frac(UV) - float2(.75, .5)) * 16.;
float3 grain = Texture2DSample(Grain, GrainSampler, UV * 1.41).rgb;
float fine = Texture2DSample(Grain, GrainSampler, UV * 3.73).r;
float washer = 1. - smoothstep(.08, .55, abs(length(cm) - 1.45));
float lower = smoothstep(2.6, 3.65, -cm.y);
float grit = .65 * grain.r + .35 * fine;
float rust = 1. - smoothstep(.23, .3, grit - .07 * washer - .038 * lower);
float patina = clamp(.39 + 1.45 * (grit - .49) + .36 * (grain.g - .5), .21, .63);
float3 steel = Tint.rgb * patina * (1. - .32 * washer);
float3 oxide = lerp(float3(.063,.022,.009), float3(.27,.096,.031), fine);
return lerp(Tint.rgb, lerp(steel, oxide, rust), step(.01, UV.x));
""")
grit = node("TextureObject", -890, -770, texture=assets.load_asset("/Game/Materials/T_Grit"),
            sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
assert edit.connect_material_expressions(grit, "", wear, "Grain")
assert edit.connect_material_expressions(node("TextureCoordinate", -850, -510), "", wear, "UV")
assert edit.connect_material_expressions(node("VertexColor", -780, -330), "", wear, "Tint")
assert edit.connect_material_expressions(wear, "", node("Multiply", -210, -330), "A")
assert edit.connect_material_expressions(wear, "", node("Custom", -550, 510), "Tint")
assert assets.save_loaded_asset(material, False)
ue.log("Saved belay material")
