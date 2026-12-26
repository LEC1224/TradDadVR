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
if (Zones.y > 0.) {
    // The sea mesh carries exposure to open water in UV1.y. Break up
    // the sheltered shallows with the same wind field as the swells.
    float2 drift = float2(MapUV.x+.22*MapUV.y, MapUV.y-.12*MapUV.x);
    float swell = Texture2DSample(Fields,FieldsSampler,drift*float2(.73,2.4)).a;
    float ripple = Texture2DSample(Fields,FieldsSampler,drift*float2(5.1,26.4)).a;
    float breeze = smoothstep(.26,.75,swell+.28*(tile.a-.5));
    float shallow = 1.-smoothstep(.19,.85, Zones.y+.32*(tile.a-.5));
    float3 sea = lerp(float3(.025,.079,.13),float3(.076,.199,.208),shallow);
    // View-dependent light on the wave crests. Broad filtered highlights
    // keep the distant inlet readable without a reflection pass.
    float grazing = 1.-smoothstep(.025,.38,Eye.z);
    float sunward = smoothstep(.74,.999,dot(Eye.xy,float2(.632,.775)));
    float crest = smoothstep(.52,.79,ripple+.075*breeze);
    sea *= .68 + .46*breeze + .44*(ripple-.5);
    sea += float3(.096,.14,.196) * grazing * (.32+.81*breeze);
    sea += float3(.92,.9,.82) * (.105 + .57*sunward) * crest;
    return sea;
}
return lerp(Soil.rgb,tile.rgb,Zones.x);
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
inputs = list(land.get_editor_property("inputs"))
if not any(str(pin.get_editor_property("input_name")) == "Eye" for pin in inputs):
    inputs.append(configure(ue.CustomInput(), input_name="Eye"))
    configure(land, inputs=inputs)
    assert edit.connect_material_expressions(node("CameraVectorWS", -870, 1730), "", land, "Eye")
configure(land, code=LAND)
assert assets.save_loaded_asset(material, False)
ue.log("Valley material saved")
