"""Bake M_Haller from the M_Hallinden graph using the Unreal Python commandlet."""

from pathlib import Path
import runpy
import unreal as ue


RELIEF = """
// Use the exposed plane at a fracture. The smooth normal spans both
// banks of a corner and would round the edge across an entire slab.
float3 n = normalize(Surface);
float3 plane = cross(ddx(Place),ddy(Place));
float len2 = dot(plane,plane);
plane *= sign(dot(plane,n)) * rsqrt(max(len2,1.e-14));
float dist = length((Eye-Place)*.001);
float fade = 1.-smoothstep(.75,3.8,dist);
float crease = 1.-smoothstep(.76,.994,dot(plane,n));
n = normalize(lerp(n,plane,.24+.63*crease));
// A distant wall has tall rows of narrow teeth on the sides of each
// buttress. Retain the vertical arrises, reducing the contribution of
// the little upward facets when the whole wall fits in the view.
n.z *= 1.-.56*smoothstep(1.7,6.,dist)*(1.-smoothstep(.48,.86,abs(n.z)));
n = normalize(n);
[branch] if (dist > 3.8) return float4(n,.5);

// Anchor grains to all three planes, including the steep returns.
// The fine normal is projected into the plane before perturbing it.
float3 w = Surface*Surface;
w *= w;
w /= max(dot(w,float3(1.,1.,1.)),.0001);
float3 p = Place / 58.;
float4 a = Texture2DSample(Rock,RockSampler,p.yz);
float4 b = Texture2DSample(Rock,RockSampler,p.xz);
float4 c = Texture2DSample(Rock,RockSampler,p.xy);
float3 g = w.x*float3(0.,a.gb-.5)+w.y*float3(b.g-.5,0.,b.b-.5)+w.z*float3(c.gb-.5,0.);
float2 crystal = w.x*a.ra+w.y*b.ra+w.z*c.ra;
g -= dot(n,g)*n;
return float4(normalize(n+1.42*fade*g),.5+fade*(crystal.x-.5+.18*(crystal.y-.5)));
"""

COLOR = """
// Broad pink feldspar, pale quartz and charcoal inclusions. No ridge
// stripes or narrow projected marks across the slot at grazing angles.
float3 w = Surface*Surface;
w /= max(dot(w,float3(1.,1.,1.)),.0001);
float3 p = Place/439.;
p.z += .19*p.y-.28*p.x;
float2 a = Texture2DSample(Rock,RockSampler,p.yz).ra;
float2 b = Texture2DSample(Rock,RockSampler,p.xz).ra;
float2 c = Texture2DSample(Rock,RockSampler,p.xy).ra;
float2 field = w.x*a+w.y*b+w.z*c-.5;
// Dark runoff and intermittent manganese stains use the weathering
// channel in world space. Keep the two strikes independent of the
// tessellation and break up the contact between wet and dry stone.
float along = Place.y-.38*Place.x+.094*Place.z;
float2 sheet = float2(along,Place.z-.3*Place.x)/float2(653.,3820.);
float2 cut = float2(Place.y+.46*Place.x-.27*Place.z,Place.z+.42*Place.y)/float2(282.,1463.);
float2 dark = Texture2DSample(Rock,RockSampler,sheet).ra-.5;
float2 light = Texture2DSample(Rock,RockSampler,cut).ra-.5;
float patch = dark.y+.39*light.y+.23*field.y+.1*dark.x;
float rain = smoothstep(.032,.31,patch);
float band = light.y+.24*light.x+.17*field.y-.051;
float width = max(.008,fwidth(band));
float contactEdge = 1.-smoothstep(0.,.022+width,abs(band));
float quartz = smoothstep(.60,.82,Crystal+.11*field.y);
float mica = 1.-smoothstep(.15,.31,Crystal);
float3 tint = lerp(float3(.865,.925,1.02),float3(1.11,1.,.945),smoothstep(-.25,.25,field.y));
float3 stone = Color.rgb*tint*(1.+.33*field.x+.38*field.y);
stone *= lerp(float3(1.06,1.04,1.02),float3(.37,.45,.58),rain);
stone *= 1.+.42*light.y+.19*light.x-.37*contactEdge*smoothstep(-.16,.19,patch);
stone *= clamp(1.+1.47*(Crystal-.5),.18,1.7)*(1.-.6*mica);
stone += quartz*float3(.125,.127,.12);
float3 l = Place - LeftPalm.xyz;
float3 r = Place - RightPalm.xyz;
l.z -= LeftPalm.w;
r.z -= RightPalm.w;
float contact = saturate(max(saturate(LeftPalm.w)-dot(l,l)/225., saturate(RightPalm.w)-dot(r,r)/225.));
return saturate(stone*(1.-.62*contact*contact));
"""

assets = ue.EditorAssetLibrary
target = "/Game/Materials/M_Haller"
material = (assets.load_asset(target) if assets.does_asset_exist(target)
            else assets.duplicate_asset("/Game/Materials/M_Hallinden", target))
assert material, "Run BuildHallinden.py first"
shaders = {node.get_editor_property("description"): node
           for node in ue.ObjectIterator(ue.MaterialExpressionCustom) if node.get_outer() == material}
for label, code in (("Crystal relief", RELIEF), ("Feldspar and quartz", COLOR)):
    shader = shaders[label]
    pins = {str(pin.get_editor_property("input_name")) for pin in shader.get_editor_property("inputs")}
    assert {"Place", "Rock"} <= pins
    if "Surface" not in pins:
        normal = next(n for n in ue.ObjectIterator(ue.MaterialExpressionVertexInterpolator)
                      if n.get_outer() == material)
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", "Surface")
        shader.set_editor_property("inputs", list(shader.get_editor_property("inputs")) + [pin])
        assert ue.MaterialEditingLibrary.connect_material_expressions(normal, "", shader, "Surface")
    shader.set_editor_property("code", code)
runpy.run_path(str(Path(__file__).with_name("WallMaterials.py")))["connect_rock_mask"](material)
assert assets.save_loaded_asset(material, False)
ue.log("Haller granite saved")
