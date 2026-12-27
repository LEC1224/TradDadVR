"""Run with the Unreal Python commandlet after BakeGranite.py.

The packed texture and material are checked in. This script recreates them
without replacing textures used by the rest of the scenery.
"""
from pathlib import Path
import runpy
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
// Anchor projection weights to the interpolated mesh normal. Screen
// derivatives of the facet can still affect lighting, but must never
// select which set of world-space grains is visible.
float3 w = n*n; w *= w;
w /= max(w.x + w.y + w.z, .0001);
// Give the chisel faces weight at sharp turns. The smoothed vertex
// normal still carries the light across broad areas of granite.
float3 facet = cross(ddx(Place),ddy(Place));
facet *= rsqrt(max(dot(facet,facet),1e-14));
facet *= sign(dot(facet,n));
n = normalize(lerp(n,facet,.29));
float3 p = Place / 65.;
float4 a = Texture2DSample(Rock,RockSampler,p.yz);
float4 b = Texture2DSample(Rock,RockSampler,p.xz);
float4 c = Texture2DSample(Rock,RockSampler,p.xy);
float3 delta = w.x * float3(0,a.gb-.5) + w.y * float3(b.g-.5,0,b.b-.5) + w.z * float3(c.gb-.5,0);
// The second scale is deliberately oblique. One broad chip field
// crosses both faces of the crack without a second triplanar pass.
float3 along = float3(.63,.78,0);
float3 up = float3(.31,-.25,.92);
float2 uv = float2(dot(Place,along),dot(Place,up))/262.;
float4 chip = Texture2DSample(Rock,RockSampler,uv);
float3 flakes = along*(chip.g-.5) + up*(chip.b-.5);
float2 grain = a.ra*w.x + b.ra*w.y + c.ra*w.z;
float mineral = grain.x + dot(float3(grain.y,chip.r,chip.a)-.5,float3(.15,.26,.23));
return float4(normalize(n + (1.49+.21*(1.-RouteMask))*delta + (1.51+.65*(1.-RouteMask))*flakes),mineral);
"""

COLOR = """
// Inclined pale veins cut across broad patches of warm feldspar.
// Use the irregular mineral boundary to break up the lichen margins.
float2 q = Place.yz + Crag * float2(263.,172.);
float4 patch = Texture2DSample(Rock,RockSampler,(q + Place.x*float2(.47,.35))/559.);
float4 vein = Texture2DSample(Rock,RockSampler,(q - Place.x*float2(.55,.18))/149.);
float warm = smoothstep(.27,.75,patch.a+.24*(vein.a-.5));
float3 feldspar = float3(1.10,.965,.85);
float3 quartz = float3(.79,.965,1.08);
float3 tint = lerp(quartz,feldspar,warm);
float stripe = abs(vein.a + .18*patch.a + .09*vein.r - .48);
float seam = 1.-smoothstep(.006,.036,stripe);
float mottling = .66*(patch.a-.5) + .47*(vein.a-.5) + .28*(patch.r-.5);
float3 base = Color.rgb * tint * (1. + mottling);
float silica = .56*smoothstep(.57,.84,Crystal) + .36*seam;
float3 stone = lerp(base,dot(base,float3(.33,.54,.13)).xxx*1.14,silica);
float moss = smoothstep(.789,.88,vein.a + .51*(patch.a-.5) + .21*(Crystal-.5));
stone *= lerp(1., float3(.69,.85,.58),moss);
float boundary = patch.a-.46+.22*(vein.a-.5);
float width = max(.012, fwidth(boundary));
float lip = 1.-smoothstep(.0,width+.021,abs(boundary));
float cut = lip * lerp(-.28,.25,smoothstep(-width,width,boundary));
stone *= 1. + (1.-RouteMask) * (.31*mottling + .39*(Crystal-.5) + cut*smoothstep(.35,.68,vein.a));
// Subtract the coarse height first, then its small remainder. Adding
// the two half-precision inputs before subtracting would lose the detail.
float3 l = Place - LeftPalm.xyz;
float3 r = Place - RightPalm.xyz;
l.z -= LeftPalm.w;
r.z -= RightPalm.w;
// Enabled palms carry at least 1 in alpha. Zero disables contact.
float contact = saturate(max(saturate(LeftPalm.w) - dot(l,l)/225., saturate(RightPalm.w) - dot(r,r)/225.));
stone *= 1. - .62 * contact * contact;
return stone * clamp(1. + 1.73*(Crystal-.5) + .18*seam, .096, 1.78);
"""

if "-KeepGraniteTexture" in ue.SystemLibrary.get_command_line():
    texture = ASSETS.load_asset(FOLDER + "/T_Granite")
    assert texture
else:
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
                if label == "Feldspar and quartz":
                    color = expr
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

# The dry cliff gets its relief from the two scales of packed slopes.
# Skip the broad specular lobe, especially at grazing angles up the wall.
# A half-precision world position at Raven's rim is quantized to 1 cm.
# That collapses adjacent samples into the same texel and makes the mip
# and facet derivatives jump with tiny changes of head pose.
configure(material, fully_rough=True, float_precision_mode=ue.MaterialFloatPrecisionMode.MFPM_FULL)

# Scalar slot 0 is shared by the rock and its neighbouring outcrops.
# A phase shift makes each crag distinct without material permutations.
pins = list(color.get_editor_property("inputs"))
if not any(str(pin.get_editor_property("input_name")) == "Crag" for pin in pins):
    pins.append(configure(ue.CustomInput(), input_name="Crag"))
    configure(color, inputs=pins)
    phase = node("ScalarParameter", -805, -355, parameter_name="WeatheringPhase",
                 use_custom_primitive_data=True, primitive_data_index=0)
    connect(phase, color, "Crag")
# Reuse the game's world-space collection, including its existing
# warning parameters. Avoid extra draws or per-hand shadow maps.
collection = ASSETS.load_asset(FOLDER + "/MPC_Ledge")
params = list(collection.get_editor_property("vector_parameters"))
initial = len(params)
names = ("LeftPalm", "RightPalm")
for name in names:
    if not any(str(v.get_editor_property("parameter_name")) == name for v in params):
        params.append(configure(ue.CollectionVectorParameter(), parameter_name=name,
                                default_value=ue.LinearColor(0, 0, 0, 0)))
if len(params) != initial:
    configure(collection, vector_parameters=params)
    assert ASSETS.save_loaded_asset(collection, False)
pins = list(color.get_editor_property("inputs"))
if not any(str(pin.get_editor_property("input_name")) == names[0] for pin in pins):
    pins.extend(configure(ue.CustomInput(), input_name=key) for key in names)
    configure(color, inputs=pins)
    for i, name in enumerate(names):
        palm = node("CollectionParameter", -805, -490 - 130*i, collection=collection, parameter_name=name)
        connect(palm, color, name)
runpy.run_path(str(Path(__file__).with_name("WallMaterials.py")))["connect_rock_mask"](material)
assert ASSETS.save_loaded_asset(material, False)
ue.log("Granite material and packed crystal field saved")
