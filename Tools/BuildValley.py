"""Run via the Unreal Python commandlet after BakeValley.py.

Keep the existing ledge perspective and desaturation on both materials.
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


# Use the alpha channel for cloud density and for two bands of
# wind-driven ripples. Only the sea surface samples the second band.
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

SKY = """
float3 d = -normalize(Eye);
float e = saturate(d.z);
float2 uv = d.xy / (e+.14) * .19;
float3 blue = lerp(float3(.55,.79,1.),float3(.023,.16,.51),1.-exp(-6.9*e));
float coarse = Texture2DSample(Mist,MistSampler,uv*float2(.72,1.0)).a;
float tufts = Texture2DSample(Mist,MistSampler,uv*2.7).a;
float edge = Texture2DSample(Mist,MistSampler,uv*7.1).a;
float cloud = coarse + .31*(tufts-.5) + .11*(edge-.5);
float cover = smoothstep(.57,.696,cloud)*smoothstep(.01,.13,e);
float3 white = lerp(float3(.60,.71,.89),float3(2.,2.,1.98),saturate((tufts-.29)*2.1));
float light = saturate(dot(d,normalize(float3(-.53,-.65,.75))));
return lerp(blue,white,cover) + float3(1,.92,.79) * (.17*pow(light,14.)+2.6*pow(light,380.)+5.*smoothstep(.99991,.99997,light));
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

material = assets.load_asset(folder + "M_Daylight")
sky = custom("Bohuslan daylight") or custom("High desert daylight")
# A separately authored daylight material may already own the sky.
if sky:
    mist = next(s for s in edit.get_inputs_for_material_expression(material, sky)
                if isinstance(s, ue.MaterialExpressionTextureObject))
    configure(mist, texture=texture, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
    configure(sky, code=SKY, description="Bohuslan daylight")
    assert assets.save_loaded_asset(material, False)
ue.log("Valley materials saved")
