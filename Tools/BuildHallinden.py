"""Rebuild M_Hallinden using the Unreal Python commandlet after BuildEdgeWarning.py.

Keep the shared T_Granite, world-space palm marks and ledge effects.
The broad western slabs need quieter mineral colours than the forest crags.
"""
from pathlib import Path
import runpy
import unreal as ue


RELIEF = """
float3 n = normalize(Surface);
float3 facet = cross(ddx(Place),ddy(Place));
facet *= sign(dot(facet,n)) * rsqrt(max(dot(facet,facet),1.e-14));
// Measure in units of ten metres before squaring for mobile.
float range = length((Eye-Place)*.001);
float remote = smoothstep(1.7,5.1,range);
n = normalize(lerp(n,facet,.35*(1.-remote)));
// Blend sub-pixel ridges on the climbing face into the aspect of the
// large sheet. Keep the cap and the underside of the roof distinct.
float sheet = (1.-smoothstep(870.,1910.,abs(Place.y)))
            * (1.-smoothstep(195.,680.,abs(Place.x)))
            * (1.-smoothstep(.64,.97,abs(n.z))) * saturate(.71-n.x);
n = normalize(lerp(n,float3(-1.,0.,0.), .52*remote*sheet));
[branch] if (range > 5.1) return float4(n,.5);

// Two scales of crystals at the hands. Project the larger flakes
// obliquely to keep their edges continuous where the face turns.
// The facet and distance blends above affect lighting only. Keep the
// three projections tied to the rock, including at the edge of a hold.
float3 w = Surface*Surface; w *= w;
w /= max(dot(w,float3(1.,1.,1.)), .0001);
float3 p = Place / 65.;
float4 a = Texture2DSample(Rock,RockSampler,p.yz);
float4 b = Texture2DSample(Rock,RockSampler,p.xz);
float4 c = Texture2DSample(Rock,RockSampler,p.xy);
float3 fine = w.x * float3(0,a.gb-.5) + w.y * float3(b.g-.5,0,b.b-.5) + w.z * float3(c.gb-.5,0);
float3 along = float3(.63,.78,0);
float3 up = float3(.31,-.25,.92);
float2 uv = float2(dot(Place,along),dot(Place,up))/262.;
float4 chip = Texture2DSample(Rock,RockSampler,uv);
float3 flakes = along*(chip.g-.5) + up*(chip.b-.5);
float2 grain = a.ra*w.x + b.ra*w.y + c.ra*w.z;
float mineral = grain.x + dot(float3(grain.y,chip.r,chip.a)-.5,float3(.15,.26,.23));
float panel = 1.-RouteMask;
float3 relief = (1.37+.24*panel)*fine + (1.08+.91*panel)*flakes;
return float4(normalize(n + (1.-remote)*relief), lerp(mineral,.5,remote));
"""

COLOR = """
// Broad pink and silver patches follow the dip of the sheets. Narrow
// wet streaks cut almost vertically across them beneath the crest.
float2 layer = float2(Place.y-.34*Place.x, Place.z+.206*Place.y+.41*Place.x);
float4 sheet = Texture2DSample(Rock,RockSampler,layer/float2(2390.,1250.));
float bed = sheet.a-.5;
float2 rain = float2(Place.y+.23*Place.x+64.*bed, Place.z+.047*Place.y);
float4 run = Texture2DSample(Rock,RockSampler,rain/float2(307.,2750.));
float wet = smoothstep(.16,.42,run.a-.5+.22*bed-.17*(Crystal-.5));
float silica = smoothstep(.61,.86,Crystal);
float mica = 1.-smoothstep(.16,.32,Crystal);
float3 tint = lerp(float3(.94,.99,1.04),float3(1.095,.985,.94),smoothstep(-.24,.26,bed));
float3 stone = Color.rgb * lerp(tint,float3(1.05,1.07,1.085),silica);
stone *= (1. + .43*bed + .21*(run.r-.5)) * (1. - .32*wet);
stone *= clamp(1. + 1.53*(Crystal-.5) + .21*silica, .12, 1.85) * (1.-.56*mica);
// Fine fractures follow the mineral boundaries, tapering out
// where one bed ends. Filter the narrow lip at grazing angles.
float fault = bed + .21*(run.a-.5) - .064;
float feather = max(.012, fwidth(fault));
float edge = 1.-smoothstep(.0,feather+.023,abs(fault));
float joint = smoothstep(-.17,.23,run.a-.5-.17*bed);
float scar = .41*bed + .22*(sheet.r-.5) + .21*(run.r-.5);
scar += joint * edge * lerp(-.36,.29,smoothstep(-feather,feather,fault));
stone *= 1. + (1.-RouteMask) * (scar + .49*(Crystal-.5));
// The small crags store centimetres in the first three components
// and the remaining vertical distance in alpha (zero when hidden).
float3 l = Place - LeftPalm.xyz;
float3 r = Place - RightPalm.xyz;
l.z -= LeftPalm.w;
r.z -= RightPalm.w;
float contact = saturate(max(saturate(LeftPalm.w) - dot(l,l)/225., saturate(RightPalm.w) - dot(r,r)/225.));
return saturate(stone * (1. - .62*contact*contact));
"""

assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
target = "/Game/Materials/M_Hallinden"
if assets.does_asset_exist(target):
    material = assets.load_asset(target)
else:
    material = assets.duplicate_asset("/Game/Materials/M_Granite", target)
assert material, "Could not load or duplicate the granite material"

offset = edit.get_material_property_input_node(material, ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
assert offset and offset.get_editor_property("description") == "Ledge perspective"
shaders = {node.get_editor_property("description"): node
           for node in ue.ObjectIterator(ue.MaterialExpressionCustom) if node.get_outer() == material}
eye = next((e for e in ue.ObjectIterator(ue.MaterialExpressionCameraPositionWS)
            if e.get_outer() == material), None)
if not eye:
    eye = edit.create_material_expression(material, ue.MaterialExpressionCameraPositionWS, -1260, 40)
relief = shaders["Crystal relief"]
pins = list(relief.get_editor_property("inputs"))
if not any(str(pin.get_editor_property("input_name")) == "Eye" for pin in pins):
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", "Eye")
    relief.set_editor_property("inputs", pins + [pin])
assert edit.connect_material_expressions(eye, "", relief, "Eye")
relief.set_editor_property("code", RELIEF)
shaders["Feldspar and quartz"].set_editor_property("code", COLOR)
runpy.run_path(str(Path(__file__).with_name("WallMaterials.py")))["connect_rock_mask"](material)
assert assets.save_loaded_asset(material, False)
ue.log("Lindhallen granite saved with ledge effects")
