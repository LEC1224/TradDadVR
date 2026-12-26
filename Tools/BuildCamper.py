"""Rebuild the van's packed surface tile and material with the Unreal Python commandlet."""
from pathlib import Path
import math
import struct
import random
import unreal as ue

tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
folder = "/Game/Materials"


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def tile():
    # Three seamless, mip-filtered finishes. Long cut cedar with a few
    # knots, a flecked plain weave, and split cane over a dark backing.
    rand = random.Random(217)
    knots = [(.24, .12, .13), (.76, .64, .18), (.32, .94, .08), (.6, .35, .065)]
    buf = bytearray()
    for y in range(512):
        v = (y + .5) / 512
        for x in range(512):
            u = (x + .5) / 512
            a, b = 2*math.pi*u, 2*math.pi*v
            wave = 1.4*math.sin(2*a + 3*b) + .38*math.sin(5*a - 6*b) + 2.4*math.sin(a + b)
            heart = 0
            for kx, ky, width in knots:
                dx = ((u-kx+.5) % 1-.5) / width
                dy = ((v-ky+.5) % 1-.5) * 2.1 / width
                rr = dx*dx + dy*dy
                wave -= 15*dy*math.exp(-2.2*rr)
                heart += math.exp(-28*rr)
            growth = b*28 + wave + 1.7*math.sin(8*b+wave*.3)
            grain = 145 + 16*math.cos(6*b+.7*wave) - 62*(.5+.5*math.sin(growth))**6
            grain += 9*math.sin(growth*3 + math.sin(5*a)) + rand.uniform(-13, 13) - 116*heart
            warp = math.sin(a*48)
            weft = math.cos(b*48)
            linen = 131 + 19*warp + 20*weft + 27*warp*weft + rand.uniform(-34, 34)
            linen += 7*math.cos(7*a-4*b) + 6*math.cos(5*b)
            i, j = u*16, v*10
            h = i % 1 - .5
            w = j % 1 - .5
            if (int(i)+int(j)) % 2:
                h, w = w, h
            reed = 175-275*h*h+15*w if abs(h)<.36 else 114-175*w*w if abs(w)<.36 else 22
            buf.extend(max(0, min(255, round(k))) for k in (reed, linen, grain))
    return buf


src = Path(__file__).resolve().parents[1] / "Saved" / "T_Camper.tga"
src.write_bytes(struct.pack("<BBB9xHHBB", 0, 0, 2, 512, 512, 24, 32) + tile())
task = configure(ue.AssetImportTask(), filename=str(src), destination_path=folder,
                 automated=True, replace_existing=True, save=False)
tools.import_asset_tasks([task])
tex = assets.load_asset(folder + "/T_Camper")
configure(tex, srgb=False, compression_settings=ue.TextureCompressionSettings.TC_MASKS)
assert assets.save_loaded_asset(tex, False)
path = folder + "/M_Camper"
mat = (assets.load_asset(path) if assets.does_asset_exist(path) else
       tools.create_asset("M_Camper", folder, ue.Material, ue.MaterialFactoryNew()))
edit.delete_all_material_expressions(mat)


def node(kind, x, y, **fields):
    obj = edit.create_material_expression(mat, getattr(ue, "MaterialExpression" + kind), x, y)
    return configure(obj, **fields)


def wire(a, b, pin, out=""):
    assert edit.connect_material_expressions(a, out, b, pin)


def shader(label, x, y, code, **inputs):
    pins = [configure(ue.CustomInput(), input_name=name) for name in inputs]
    expr = node("Custom", x, y, description=label, inputs=pins, code=code,
                output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
    for pin, arg in inputs.items():
        wire(arg[0], expr, pin, arg[1]) if isinstance(arg, tuple) else wire(arg, expr, pin)
    return expr


# UVs follow the long axis of the joinery. The material tag is constant
# across each triangle. All furnishings share one sampler and one draw.
color = node("VertexColor", -1220, -160)
finish = node("TextureSample", -1220, -520, texture=tex, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
flash = node("VectorParameter", -760, 550, parameter_name="Flash", default_value=ue.LinearColor(0, 0, 0, 0))
base = shader("Cedar, canvas and cane", -830, -280, """
float3 pattern = float3(step(.935,Kind), step(.835,Kind)-step(.935,Kind), step(.735,Kind)-step(.835,Kind));
float m = dot(Grain.rgb - .5, pattern * float3(.94,.74,1.56));
return max(0., Tint.rgb * (1. + m * float3(.85,1.,1.15)));
""", Grain=finish, Kind=(color, "A"), Tint=color)
light = shader("Warm bounce and brushed hardware", -390, 240, """
float3 r = reflect(-V,N);
float rim = 1. - saturate(dot(V,N));
float metal = Kind * (1.-step(.7,Kind));
float spec = .30 * smoothstep(.62,.94, r.z) + .27*rim*rim + .36*smoothstep(.88,.995, dot(r,float3(-.6,.48,.64)));
return Albedo * float3(.29,.245,.21) + metal*spec + Glow;
""", Albedo=base, V=node("CameraVectorWS",-830,230), N=node("PixelNormalWS",-830,380),
               Kind=(color,"A"), Glow=flash)
lit = node("Multiply", -320, -410, const_b=.65)
wire(base, lit, "A")
for expr, output in [(lit, "BASE_COLOR"), (light, "EMISSIVE_COLOR"),
                     (node("Constant",-230,-220,r=.84),"ROUGHNESS"),
                     (node("Constant",-230,-100,r=.18),"SPECULAR")]:
    assert edit.connect_material_property(expr, "", getattr(ue.MaterialProperty, "MP_" + output))
assert assets.save_loaded_asset(mat, False)
ue.log("Saved camper finishes")
