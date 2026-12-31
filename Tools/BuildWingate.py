"""Bake M_Wingate with the Unreal Python commandlet after BuildElCap.py.

Retain the shared desaturation, projected palms, WPO, rock mask and full
precision. Only the two world-space stone expressions differ. Reusing the
mask texture avoids another always-resident texture on standalone VR.
"""
from pathlib import Path
import runpy
import unreal as ue


RELIEF = """
float3 n = normalize(Surface);
float3 facet = cross(ddx(Place),ddy(Place));
facet *= sign(dot(facet,n)) * rsqrt(max(dot(facet,facet),1.e-14));
float range = length((Eye-Place)*.001);
n = normalize(lerp(n,facet,.43*(1.-smoothstep(.72,3.8,range))));
[branch] if (range > 2.8) return float4(n,.5);

// Reuse the tile's signed slope channels on a 16 cm tile. This gives
// sub-millimetre grains without the large population of granite crystals.
float3 w = Surface*Surface;
w *= w;
w /= max(dot(w,float3(1.,1.,1.)),.0001);
float3 p = Place / 16.;
float4 a = Texture2DSample(Rock,RockSampler,p.yz);
float4 b = Texture2DSample(Rock,RockSampler,p.xz);
float4 c = Texture2DSample(Rock,RockSampler,p.xy);
float3 grit = w.x*float3(0.,a.gb-.5) + w.y*float3(b.g-.5,0.,b.b-.5) + w.z*float3(c.gb-.5,0.);
float sand = dot(w,float3(a.r,b.r,c.r));
float fade = 1.-smoothstep(.16,2.8,range);
return float4(normalize(n + grit*(.98-.15*RouteMask)*fade),lerp(.5,sand,fade));
"""

COLOR = """
float range = length((Eye-Place)*.001);
// Keep the brick-red mesas and the pale wash legible across the canyon.
[branch] if (range > 8.2) return saturate(.91*Color.rgb);
float2 wall = Place.yz + Place.x*float2(.47,.32);
float stratum = Texture2DSample(Rock,RockSampler,wall/float2(1030.,637.)).a-.5;
// Fine bedding intersects the long varnish runs. Warp the strike with
// a broad dune field so individual laminae split and fade across panels.
float2 strike = float2(wall.x, Place.z + Place.x*.063 + .119*Place.y + 9.*stratum);
float band = Texture2DSample(Rock,RockSampler,strike/float2(347.,24.)).a-.5;
float finer = Texture2DSample(Rock,RockSampler,(strike+float2(43.,stratum))/float2(131.,6.8)).a-.5;
float streak = Texture2DSample(Rock,RockSampler,(wall+float2(8.*stratum,0.))/float2(95.,965.)).a-.5;
float oxide = smoothstep(-.19,.25,band + .31*stratum);
float3 tint = lerp(float3(.972,.898,.878),float3(1.04,1.083,1.08),oxide);
float varnish = smoothstep(.08,.51,streak - .49*stratum + .076*band);
float grain = .53*(Crystal-.5) + .21*finer + .16*band;
float3 shade = tint*(1.+grain+.23*stratum) * (1.-.24*varnish);
float3 stone = Color.rgb * lerp(.91*shade,float3(.91,.91,.91),smoothstep(2.2,8.2,range));
[branch] if (range < .525) {
    // The local crags store height in cm at the start of an 8 cm bin.
    float3 l = Place - LeftPalm.xyz;
    float3 r = Place - RightPalm.xyz;
    l.z -= LeftPalm.w;
    r.z -= RightPalm.w;
    float contact = saturate(max(saturate(LeftPalm.w)-dot(l,l)/225.,saturate(RightPalm.w)-dot(r,r)/225.));
    stone *= 1.-.62*contact*contact;
}
return saturate(stone);
"""

assets = ue.EditorAssetLibrary
target = "/Game/Materials/M_Wingate"
material = (assets.load_asset(target) if assets.does_asset_exist(target)
            else assets.duplicate_asset("/Game/Materials/M_ElCap", target))
assert material, "Build M_ElCap before baking M_Wingate"
shaders = {node.get_editor_property("description"): node
           for node in ue.ObjectIterator(ue.MaterialExpressionCustom) if node.get_outer() == material}
for label, code in (("Crystal relief", RELIEF), ("Feldspar and quartz", COLOR)):
    shader = shaders[label]
    pins = {str(pin.get_editor_property("input_name")) for pin in shader.get_editor_property("inputs")}
    required = {"Place", "Rock", "Eye"}
    required.update({"Surface"} if label == "Crystal relief" else {"LeftPalm", "RightPalm", "Color", "Crystal"})
    assert required <= pins, f"Missing M_ElCap inputs on {label}: {required - pins}"
    shader.set_editor_property("code", code)
runpy.run_path(str(Path(__file__).with_name("WallMaterials.py")))["connect_rock_mask"](material)
assert assets.save_loaded_asset(material, False)
ue.log("Indian Creek Wingate sandstone saved with projected hands and ledge effects")
