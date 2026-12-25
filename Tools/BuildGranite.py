"""Run with the Unreal Python commandlet after BakeGranite.py.

The packed texture and material are checked in. This script recreates them
without replacing the grit shared by the hands, terrain and sky.
"""
from pathlib import Path
import unreal as ue

FOLDER = "/Game/Materials"
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
EDIT = ue.MaterialEditingLibrary
ASSETS = ue.EditorAssetLibrary
PROP = ue.MaterialProperty


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def node(kind, x, y, **fields):
    cls = getattr(ue, "MaterialExpression" + kind)
    return configure(EDIT.create_material_expression(material, cls, x, y), **fields)


def connect(source, target, pin=""):
    assert EDIT.connect_material_expressions(source, "", target, pin)


def shader(label, code, sources, result, x, y):
    inputs = [configure(ue.CustomInput(), input_name=key) for key in sources]
    expr = node("Custom", x, y, description=label, inputs=inputs, code=code, output_type=result)
    for pin, source in sources.items():
        connect(source, expr, pin)
    return expr


# Scale is physical so one grain stays the same size across flakes, returns
# and the rock inside the slot. GB slopes are already signed in texture space.
RELIEF = """
float3 n = normalize(Surface);
// Give the actual chisel faces some weight at sharp turns. The smoothed
// vertex normal still carries the light across broad areas of granite.
float3 facet = cross(ddx(Place),ddy(Place));
facet *= rsqrt(max(dot(facet,facet),1e-14));
facet *= sign(dot(facet,n));
n = normalize(lerp(n,facet,.32));
float3 w = n*n; w *= w;
w /= max(w.x + w.y + w.z, .0001);
float3 p = Place / 65.;
float3 a = Texture2DSample(Rock,RockSampler,p.yz).rgb;
float3 b = Texture2DSample(Rock,RockSampler,p.xz).rgb;
float3 c = Texture2DSample(Rock,RockSampler,p.xy).rgb;
float3 delta = w.x * float3(0,a.gb-.5) + w.y * float3(b.g-.5,0,b.b-.5) + w.z * float3(c.gb-.5,0);
// A second, much coarser fracture field catches light around chips
// that are too small for the hand-contact mesh. Keep its three planes
// in the same world frame as the mineral relief.
float3 f = Place / 384. + float3(.28,.65,.14);
float3 u = Texture2DSample(Rock,RockSampler,f.yz).rgb;
float3 v = Texture2DSample(Rock,RockSampler,f.xz).rgb;
float3 t = Texture2DSample(Rock,RockSampler,f.xy).rgb;
float3 flakes = w.x * float3(0,u.gb-.5) + w.y * float3(v.g-.5,0,v.b-.5) + w.z * float3(t.gb-.5,0);
float mineral = dot(w,float3(a.r,b.r,c.r)) + .29 * (dot(w,float3(u.r,v.r,t.r)) - .5);
return float4(normalize(n + 1.45*delta + 1.85*flakes),mineral);
"""

COLOR = """
float2 q = Place.yz;
float cloud = Texture2DSample(Rock,RockSampler,(q + Place.x * float2(.13,.25))/482.).a;
float veins = Texture2DSample(Rock,RockSampler,(q + Place.x * float2(-.34,.08))/137.).a;
float speck = Texture2DSample(Rock,RockSampler,(q + Place.x * float2(.36,-.37))/32.).a;
float streak = Texture2DSample(Rock,RockSampler,(q * float2(1,.24) + float2(cloud*7.,Place.x*.6))/211.).a;
float mottling = .65*(cloud-.5) + .46*(veins-.5) + .41*(speck-.5);
float3 feldspar = float3(1.02,.985,.92);
float3 quartz = float3(.82,.99,1.08);
float3 tint = lerp(feldspar,quartz,smoothstep(.32,.68,cloud+.21*(speck-.5)));
float patina = 1. - .31*smoothstep(.57,.84,streak+.17*(speck-.5));
float fracture = abs(veins + .21 * (speck-.5) + .12 * (cloud-.5) - .37);
float split = 1. - smoothstep(.003,.024,fracture);
float3 base = Color.rgb * tint * (1. + mottling) * patina * (1. - .32 * split);
float3 stone = lerp(base, dot(base,float3(.3,.55,.15)).xxx, .42*smoothstep(.6,.81,Crystal));
return stone * clamp(1. + 1.82*(Crystal-.5), .09, 1.81);
"""

source = Path(__file__).resolve().parents[1] / "Saved" / "T_Granite.tga"
task = configure(ue.AssetImportTask(), filename=str(source), destination_path=FOLDER,
                 automated=True, replace_existing=True, save=False)
TOOLS.import_asset_tasks([task])
texture = ASSETS.load_asset(FOLDER + "/T_Granite")
configure(texture, srgb=False, compression_settings=ue.TextureCompressionSettings.TC_MASKS)
assert ASSETS.save_loaded_asset(texture, False)

if ASSETS.does_asset_exist(FOLDER + "/M_Granite"):
    material = ASSETS.load_asset(FOLDER + "/M_Granite")
    shaders = {"Crystal relief": RELIEF, "Feldspar and quartz": COLOR}
    for expr in ue.ObjectIterator(ue.MaterialExpressionCustom):
        if expr.get_outer() == material:
            label = expr.get_editor_property("description")
            if label in shaders:
                configure(expr, code=shaders[label])
else:
    material = TOOLS.create_asset("M_Granite", FOLDER, ue.Material, ue.MaterialFactoryNew())
    configure(material, tangent_space_normal=False)
    normal = node("VertexInterpolator", -1160, 360)
    connect(node("VertexNormalWS", -1380, 360), normal, "VS")
    sampler = node("TextureObject", -1260, -180, texture=texture,
                   sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
    position = node("WorldPosition", -1260, 160)
    relief = shader("Crystal relief", RELIEF, {"Rock": sampler, "Place": position, "Surface": normal},
                    ue.CustomMaterialOutputType.CMOT_FLOAT4, -880, 290)
    xyz = node("ComponentMask", -340, 430, r=True, g=True, b=True, a=False)
    connect(relief, xyz)
    red = node("ComponentMask", -650, 200, r=False, g=False, b=False, a=True)
    connect(relief, red)
    color = shader("Feldspar and quartz", COLOR,
                   {"Rock": sampler, "Place": position, "Color": node("VertexColor", -780, -140), "Crystal": red},
                   ue.CustomMaterialOutputType.CMOT_FLOAT3, -420, -140)
    for output, target in [(color, PROP.MP_BASE_COLOR), (xyz, PROP.MP_NORMAL),
                           (node("Constant", -230, 120, r=.81), PROP.MP_ROUGHNESS),
                           (node("Constant", -230, 250, r=.24), PROP.MP_SPECULAR)]:
        assert EDIT.connect_material_property(output, "", target)
assert ASSETS.save_loaded_asset(material, False)
ue.log("Granite material and packed crystal field saved")
