"""Run via the Unreal Python commandlet after BakeValley.py.

Keep the existing ledge perspective and desaturation on the terrain.
"""
from pathlib import Path
import unreal as ue

folder = "/Game/Materials/"
assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def node(kind, x, y, **fields):
    cls = getattr(ue, "MaterialExpression" + kind)
    return configure(edit.create_material_expression(material, cls, x, y), **fields)


def custom(label):
    return next((e for e in ue.ObjectIterator(ue.MaterialExpressionCustom)
                 if e.get_outer() == material and e.get_editor_property("description") == label), None)


# Use the alpha channel for two bands of wind-driven ripples.
LAND = """
float4 tile = Texture2DSample(Fields,FieldsSampler,MapUV);
float3 ground = lerp(Soil.rgb, tile.rgb, Zones.x);
if (Zones.y > .001) {
    float swell = Texture2DSample(Fields,FieldsSampler,MapUV*float2(.48,2.1)).a;
    float ripple = Texture2DSample(Fields,FieldsSampler,MapUV*float2(4.1,36.4)).a;
    float breeze = smoothstep(.3,.7,swell);
    float3 sea = lerp(float3(.024,.068,.106),float3(.068,.135,.18),breeze);
    sea *= .79 + .38 * tile.a + .5 * (ripple-.5);
    sea += float3(.19,.21,.23) * smoothstep(.71,.95,ripple+.07*breeze);
    ground = lerp(ground,sea,Zones.y);
}
return ground;
"""

source = Path(__file__).resolve().parents[1] / "Saved" / "T_Valley.tga"
task = configure(ue.AssetImportTask(), filename=str(source), destination_path=folder.rstrip("/"),
                 automated=True, replace_existing=True, save=False)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = assets.load_asset(folder + "T_Valley")
configure(texture, srgb=True, never_stream=True)
assert assets.save_loaded_asset(texture, False)
material = assets.load_asset(folder + "M_Stone")
label = "Valley and sea"
land = custom(label)
if not land:
    fade = edit.get_material_property_input_node(material, ue.MaterialProperty.MP_BASE_COLOR)
    assert isinstance(fade, ue.MaterialExpressionDesaturation)
    sources = edit.get_inputs_for_material_expression(material, fade)
    ue.log("Base sources " + str(sources))
    soil = next(s for s in sources if not isinstance(s, ue.MaterialExpressionCollectionParameter))
    pins = {"Soil": soil, "MapUV": node("TextureCoordinate", -860, 1170),
            "Zones": node("TextureCoordinate", -860, 1320, coordinate_index=1),
            "Fields": node("TextureObject", -890, 1490, texture=texture)}
    land = node("Custom", -480, 1280, description=label, code=LAND,
                inputs=[configure(ue.CustomInput(), input_name=p) for p in pins],
                output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
    for pin, src in pins.items():
        assert edit.connect_material_expressions(src, "", land, pin)
    assert edit.connect_material_expressions(land, "", fade, "")
configure(land, code=LAND)
assert assets.save_loaded_asset(material, False)
ue.log("Valley material saved")
