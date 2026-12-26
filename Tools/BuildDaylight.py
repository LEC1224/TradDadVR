"""Run in the Unreal Python commandlet after BakeDaylight.py."""
from pathlib import Path
import unreal as ue


folder = "/Game/Materials"
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


source = Path(__file__).resolve().parents[1] / "Saved" / "T_Daylight.tga"
task = configure(ue.AssetImportTask(), filename=str(source), destination_path=folder,
                 automated=True, replace_existing=True, save=False)
tools.import_asset_tasks([task])
texture = assets.load_asset(folder + "/T_Daylight")
configure(texture, srgb=False, compression_settings=ue.TextureCompressionSettings.TC_MASKS,
          address_x=ue.TextureAddress.TA_CLAMP, address_y=ue.TextureAddress.TA_CLAMP)
assert assets.save_loaded_asset(texture, False)

material = assets.load_asset(folder + "/M_Daylight")
# Use the view direction, independent of the eye position on the dome.
# Keep the tiny disc analytic so compression can't turn it into a square.
code = """
float3 d = -normalize(Eye);
float2 uv = .5 + d.xy * (.48 * rsqrt(1. + saturate(d.z)));
float4 cloud = Texture2DSample(Mist, MistSampler, uv);
float e = saturate(d.z);
float haze = 1. / (1. + e*(5.2 + e*22.));
float3 blue = lerp(float3(.021,.148,.46), float3(.56,.805,1.),haze);
float3 offset = d - normalize(float3(-.53, -.65, .75));
float angle2 = dot(offset, offset);
float disc = 1. - smoothstep(.000015, .000082, angle2);
float3 sun = float3(1.,.89,.71) * (3.*disc + 1.1/(1.+1680.*angle2) + .34/(1.+18.*angle2));
return (blue + sun)*cloud.a + cloud.rgb*1.45;
"""
# The game mode holds the material while the commandlet runs. Update
# its existing nodes in place so their connections remain valid.
sky, = (n for n in ue.ObjectIterator(ue.MaterialExpressionCustom) if n.get_outer() == material)
sampler, = (n for n in ue.ObjectIterator(ue.MaterialExpressionTextureObject) if n.get_outer() == material)
configure(sampler, texture=texture, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
configure(sky, description="Daylight over the valley", code=code)
assert assets.save_loaded_asset(material, False)
ue.log("Saved daylight dome")
