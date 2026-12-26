"""Run in the Unreal Python commandlet after BakeForestFloor.py.

Keep the terrain's existing vertex tint, field map, water and ledge effect.
Only replace the soil layer below them.
"""
from pathlib import Path
import unreal as ue


folder = "/Game/Materials"
assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def inputs(expr):
    return edit.get_inputs_for_material_expression(material, expr)


# This ground is a height field, so floor detail only needs two horizontal
# projections. Blend a rotated tile in patches and rotate its slopes back.
# The large-scale variation is visible from the summit after the grit mips out.
FLOOR = """
// UV1.y identifies the water plane and farm meshes. Neither needs
// soil normals, and the field map completely replaces soil in its core.
if (Zones.y != 0. || Zones.x >= 1.) {
    Cover = float3(1.,1.,1.);
    return float4(Surface,1.);
}
float2 p = Place.xy / 190.;
float2 q = float2(.8*p.x + .6*p.y, .8*p.y - .6*p.x);
float4 first = Texture2DSample(Rock,RockSampler,p);
float4 other = Texture2DSample(Rock,RockSampler,q*1.29+.347);
float patch = Texture2DSample(Rock,RockSampler,(Place.xy+Place.z*float2(.37,.73))*.00053).a;
float ridge = Texture2DSample(Rock,RockSampler,(Place.xy-Place.z*float2(.71,.47))*.000106).a;
float blend = smoothstep(.41,.54,patch);
float2 slope = other.gb - .5;
float2 normal = lerp(first.gb-.5, float2(.8*slope.x-.6*slope.y, .6*slope.x+.8*slope.y), blend);
float2 dirt = lerp(first.ra,other.ra,blend);
float close = 1. - smoothstep(980.,3100.,length(Place.xy));
float litter = smoothstep(.56,.82,dirt.y);
float grit = 1. - smoothstep(.17,.43,dirt.y);
float3 tint = 1. + litter*float3(.65,.12,-.57) + grit*float3(-.06,.02,.16);
float value = clamp(1. + 2.12*(dirt.x-.485) + .82*(patch-.48),.17,1.96);
float hill = clamp(.81 + 1.38*(patch-.48) + 1.04*(ridge-.48),.28,1.48);
Cover = lerp(hill.xxx,tint*value,close);
return float4(normalize(Surface + float3(normal,0.)*(1.12*close)),1.);
"""

source = Path(__file__).resolve().parents[1] / "Saved" / "T_ForestFloor.tga"
task = configure(ue.AssetImportTask(), filename=str(source), destination_path=folder,
                 automated=True, replace_existing=True, save=False)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = assets.load_asset(folder + "/T_ForestFloor")
configure(texture, srgb=False, compression_settings=ue.TextureCompressionSettings.TC_MASKS)
assert assets.save_loaded_asset(texture, False)

material = assets.load_asset(folder + "/M_Stone")
nodes = {n.get_editor_property("description"): n for n in ue.ObjectIterator(ue.MaterialExpressionCustom)
         if n.get_outer() == material}
layer = nodes.get("Forest floor") or nodes["Triplanar stone grain and relief"]
sampler, = (s for s in inputs(layer) if isinstance(s, ue.MaterialExpressionTextureObject))
configure(sampler, texture=texture)
cover = configure(ue.CustomOutput(), output_name="Cover", output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
pins = list(layer.get_editor_property("inputs"))
if not any(str(pin.get_editor_property("input_name")) == "Zones" for pin in pins):
    zones, = (s for s in inputs(nodes["Valley and sea"]) if isinstance(s, ue.MaterialExpressionTextureCoordinate)
              and s.get_editor_property("coordinate_index") == 1)
    pins.append(configure(ue.CustomInput(), input_name="Zones"))
    configure(layer, inputs=pins)
    assert edit.connect_material_expressions(zones, "", layer, "Zones")
configure(layer, description="Forest floor", code=FLOOR, additional_outputs=[cover])
tint, = (s for s in inputs(nodes["Valley and sea"]) if isinstance(s, ue.MaterialExpressionMultiply))
assert edit.connect_material_expressions(layer, "Cover", tint, "B")
assert assets.save_loaded_asset(material, False)
ue.log("Saved forest floor")
