"""Build the small linear skin, chalk and knit masks in the Unreal Python commandlet."""
from pathlib import Path
import math
import random
import struct
import unreal as ue


assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
folder = "/Game/Materials"


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def tile():
    # One 18 cm tile in the hand's relaxed pose. Keep every octave
    # periodic so the pattern follows the knuckles across the UV seam.
    rng = random.Random(563)
    buf = bytearray()
    for y in range(256):
        v = math.tau*(y+.5)/256
        for x in range(256):
            u = math.tau*(x+.5)/256
            pore = rng.uniform(-1, 1)
            crease = math.cos(53*u + 12*v + 5*math.sin(5*v + 3*u))
            fine = math.sin(35*v - 26*u + 2*math.cos(5*u))
            skin = 129 + 19*pore + 12*fine - 29*(.5+.5*crease)**5
            chalk = 130 + 35*math.cos(9*u - 5*v + fine) + 32*math.sin(6*u + 12*v) + 47*pore
            rib = math.cos(38*u + .63*math.cos(54*v))
            knit = 120 + 46*rib + 21*math.cos(54*v) + 28*math.sin(19*u+27*v) + 18*pore
            buf.extend(max(0, min(255, round(k))) for k in (chalk, knit, skin))
    return buf


src = Path(__file__).resolve().parents[1] / "Saved" / "T_HandDetail.tga"
src.write_bytes(struct.pack("<2xB9xHHBB", 2, 256, 256, 24, 32) + tile())
task = configure(ue.AssetImportTask(), filename=str(src), destination_path=folder,
                 automated=True, replace_existing=True, save=False)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = assets.load_asset(folder + "/T_HandDetail")
configure(texture, srgb=False, compression_settings=ue.TextureCompressionSettings.TC_MASKS)
assert assets.save_loaded_asset(texture, False)

material = assets.load_asset(folder + "/M_Hands")
base = edit.get_material_property_input_node(material, ue.MaterialProperty.MP_BASE_COLOR)
assert base.get_editor_property("description") == "Skin, chalk and fabric"
grain, = (s for s in edit.get_inputs_for_material_expression(material, base)
          if isinstance(s, ue.MaterialExpressionTextureObject))
configure(grain, texture=texture)
configure(base, code="""
float3 grain = Texture2DSample(Grain,GrainSampler,UV).rgb;
float fabric = 1.-smoothstep(.085,.20,Tint.r);
float chalk = smoothstep(.19,.62,Tint.b);
float skin = 1. + .54*(grain.r-.49) + (.12+.66*chalk)*(grain.b-.5);
return Tint.rgb * lerp(skin, 1.+.87*(grain.g-.47), fabric);
""")

# Small diffuse bounce keeps unlit finger pads and the five woven grip
# marks legible inside the camper. Reuse the same filtered colour sample.
fill = edit.get_material_property_input_node(material, ue.MaterialProperty.MP_EMISSIVE_COLOR)
if not fill:
    fill = edit.create_material_expression(material, ue.MaterialExpressionMultiply, -185, 140)
    assert edit.connect_material_expressions(base, "", fill, "A")
    assert edit.connect_material_property(fill, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
assert isinstance(fill, ue.MaterialExpressionMultiply)
configure(fill, const_b=.095)
assert assets.save_loaded_asset(material, False)
ue.log("Saved hand material")
