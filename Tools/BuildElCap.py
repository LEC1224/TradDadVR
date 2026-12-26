"""Rebuild M_ElCap with the Unreal Python commandlet after BuildEdgeWarning.py.

The shared T_Granite contains the crystal and weathering masks. Retain the
original world position, ledge perspective, desaturation and lighting graph.
"""
from pathlib import Path
import runpy
import unreal as ue


RELIEF = """
// Coordinates in cm. Retain some flat facets at corners and the lip of
// the roof without hardening every triangle on the big granite planes.
float3 n = normalize(Surface);
float3 face = cross(ddx(Place), ddy(Place));
face *= sign(dot(face,n)) * rsqrt(max(dot(face,face),1.e-14));
float range = length(Eye - Place);
float remote = smoothstep(4100.,35300.,range);
n = normalize(lerp(n,face,lerp(.41,.085,remote)));
// At valley distance individual crack lips are below a pixel. Integrate
// their light into the broad south-facing prow instead of sparkling.
float prow = remote * (1.-smoothstep(600.,2700.,abs(Place.x)))
           * (1.-smoothstep(2360.,5300.,abs(Place.y))) * (1.-smoothstep(89750.,90100.,Place.z));
n = normalize(lerp(n,float3(-1.,0.,0.), .92*prow));
// The last grain mip averages to a flat surface. Skip the six fine
// texture reads once both the relief and the close colour have faded.
[branch] if (range > 7100.) return float4(n,.5);
float3 w = n*n;
w *= w;
w /= dot(w,float3(1.,1.,1.));

// Each 71 cm tile holds 193 fine grains across and scattered tabular
// crystals about a centimetre long. Project on all three axes so that
// the grain carries into the crack, the underside of a flake and its lip.
float3 p = Place / 71.;
float4 a = Texture2DSample(Rock,RockSampler,p.yz);
float4 b = Texture2DSample(Rock,RockSampler,p.xz);
float4 c = Texture2DSample(Rock,RockSampler,p.xy);
float3 fine = w.x*float3(0.,a.gb-.5) + w.y*float3(b.g-.5,0.,b.b-.5) + w.z*float3(c.gb-.5,0.);

// A second, offset population adds broken feldspar and centimetre-scale
// mica clusters. Reuse the two alpha masks for uneven mineral density.
float3 q = Place / 263. + float3(.17,.89,.41);
float4 u = Texture2DSample(Rock,RockSampler,q.yz);
float4 v = Texture2DSample(Rock,RockSampler,q.xz);
float4 t = Texture2DSample(Rock,RockSampler,q.xy);
float3 chip = w.x*float3(0.,u.gb-.5) + w.y*float3(v.g-.5,0.,v.b-.5) + w.z*float3(t.gb-.5,0.);
float3 density = float3(a.a,b.a,c.a) + float3(u.a,v.a,t.a) - 1.;
float mineral = dot(w,float3(a.r,b.r,c.r) + .43*(float3(u.r,v.r,t.r)-.5) + .18*density);
return float4(normalize(n + (1.-smoothstep(3100.,6500.,range)) * ((1.22+.25*(1.-RouteMask))*fine + (.87+.78*(1.-RouteMask))*chip)),mineral);
"""

COLOR = """
// The largest lobes in the weathering mask span one fifth of a tile.
// One to four metre patches shift between warm and silver granite.
// Water darkens narrow runs down these planes, broken by the crystals.
float2 sheet = Place.yz + Place.x*float2(.47,-.65);
float wash = Texture2DSample(Rock,RockSampler,sheet / float2(739.,1837.)).a - .5;
float2 run = float2(Place.y + .36*Place.x + 14.*wash, Place.z + .13*Place.y);
float stain = Texture2DSample(Rock,RockSampler,run / float2(167.,1583.)).a - .5;
float oxide = smoothstep(-.19,.25,wash - .23*stain);
float3 tint = lerp(float3(.97,1.,1.045),float3(1.075,1.,.89),oxide);
float weather = 1. + .37*wash - .29*smoothstep(.13,.41,stain - .21*(Crystal-.5));

// Bright feldspar twins and sparse nearly black biotite. Thresholds
// straddle the tails, keeping the mip-filtered average a neutral grey.
float mica = 1. - smoothstep(.16,.29,Crystal);
float quartz = smoothstep(.61,.84,Crystal);
float3 light = lerp(tint,float3(1.04,1.04,1.03),quartz);
float value = (1. + 1.23*(Crystal-.5) + .17*quartz) * (1. - .76*mica);
float3 stone = light * weather * max(.045,value);
float faultLine = wash - .08 + .19*stain;
float width = max(.012, fwidth(faultLine));
float lip = 1.-smoothstep(.0,width+.024,abs(faultLine));
float cut = lip * lerp(-.31,.27,smoothstep(-width,width,faultLine));
stone *= 1. + (1.-RouteMask) * (.36*wash + .51*(Crystal-.5) + cut * smoothstep(-.15,.22,stain));
float range = length(Eye - Place);
[branch] if (range < 525.) {
    // Match the projected palms on the smaller crags, including the
    // hands that stay fixed on a hold while the player pulls.
    // ShadePalms sends a 64 cm interval number, then a remainder.
    // Cast the index before multiplying to keep the result above 65504.
    float3 l = Place - float3(LeftPalm.xy, float(LeftPalm.z)*64.);
    float3 r = Place - float3(RightPalm.xy, float(RightPalm.z)*64.);
    l.z -= LeftPalm.w;
    r.z -= RightPalm.w;
    float contact = saturate(max(saturate(LeftPalm.w) - dot(l,l)/225., saturate(RightPalm.w) - dot(r,r)/225.));
    return saturate(Color.rgb * ((1. - .62*contact*contact)*.89*stone));
}
// Use a broad, oblique mineral layer to vary the width and spacing of
// the streaks. Keep the horizontal drift small so water still runs down
// the face, but vary its travel enough to hide repeated rows of stains.
float2 fault = float2(Place.y - .31*Place.x + .21*Place.z, Place.z + .47*Place.x - .43*Place.y);
float bed = Texture2DSample(Rock,RockSampler,fault / float2(68473.,89237.)).a - .5;
float2 cliff = float2(Place.y - .71*Place.x, Place.z + .17*Place.x + .38*Place.y);
float deposits = Texture2DSample(Rock,RockSampler,(cliff + bed*float2(4377.,10173.)) / float2(14927.,26551.)).a - .5;
// At valley scale, resolve broad mineral inclusions rather than rows
// of small drips. Fade the narrow runoff field before it becomes a grid.
float broad = smoothstep(39900.,112000.,range);
float drains = .32*bed - .18*deposits;
[branch] if (broad < 1.) {
    float2 runoff = float2(Place.x*.59 + Place.y, Place.z - .48*Place.x + .26*Place.y);
    runoff += float2(273.,1897.)*deposits + float2(983.,11351.)*bed;
    float rails = Texture2DSample(Rock,RockSampler,runoff / float2(2947.,18523.)).a - .5;
    drains = lerp(rails,drains,broad);
}
float remote = smoothstep(615.,6500.,range);
float water = smoothstep(.10,.51, .87*bed + .46*deposits + .82*drains);
float distant = .83 - water*.43 + deposits*.46 - drains*.45 - .21*bed;
float prow = smoothstep(4100.,31700.,length(Eye - Place))
           * (1.-smoothstep(520.,1950.,abs(Place.x))) * (1.-smoothstep(1950.,3700.,abs(Place.y)));
float3 rock = lerp(Color.rgb, float3(.374,.368,.349), prow*.98);
return saturate(rock * lerp(.89*stone, distant*float3(.97,.991,1.), remote));
"""

assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
prop = ue.MaterialProperty
target = "/Game/Materials/M_ElCap"
if assets.does_asset_exist(target):
    material = assets.load_asset(target)
else:
    material = assets.duplicate_asset("/Game/Materials/M_Granite", target)
assert material, "Could not load or duplicate the granite material"

fade = edit.get_material_property_input_node(material, prop.MP_BASE_COLOR)
offset = edit.get_material_property_input_node(material, prop.MP_WORLD_POSITION_OFFSET)
assert isinstance(fade, ue.MaterialExpressionDesaturation)
assert offset and offset.get_editor_property("description") == "Ledge perspective"
shaders = {node.get_editor_property("description"): node
           for node in ue.ObjectIterator(ue.MaterialExpressionCustom) if node.get_outer() == material}
eye = next((e for e in ue.ObjectIterator(ue.MaterialExpressionCameraPositionWS)
            if e.get_outer() == material), None)
if not eye:
    eye = edit.create_material_expression(material, ue.MaterialExpressionCameraPositionWS, -1260, 40)
for label in ("Crystal relief", "Feldspar and quartz"):
    shader = shaders[label]
    pins = list(shader.get_editor_property("inputs"))
    if not any(str(pin.get_editor_property("input_name")) == "Eye" for pin in pins):
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", "Eye")
        shader.set_editor_property("inputs", pins + [pin])
    assert edit.connect_material_expressions(eye, "", shader, "Eye")
shaders["Crystal relief"].set_editor_property("code", RELIEF)
color = shaders["Feldspar and quartz"]
pins = list(color.get_editor_property("inputs"))
palms = ("LeftPalm", "RightPalm")
for name in palms:
    if any(str(pin.get_editor_property("input_name")) == name for pin in pins):
        continue
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", name)
    pins.append(pin)
color.set_editor_property("inputs", pins)
for i, name in enumerate(palms):
    palm = next((p for p in ue.ObjectIterator(ue.MaterialExpressionCollectionParameter)
                 if p.get_outer() == material and str(p.get_editor_property("parameter_name")) == name), None)
    if not palm:
        palm = edit.create_material_expression(material, ue.MaterialExpressionCollectionParameter, -805, -490 - 130*i)
        palm.set_editor_property("collection", assets.load_asset("/Game/Materials/MPC_Ledge"))
        palm.set_editor_property("parameter_name", name)
    assert edit.connect_material_expressions(palm, "", color, name)
color.set_editor_property("code", COLOR)
material.set_editor_property("fully_rough", True)
# The 90,000 cm rim exceeds the finite range of mobile half floats even
# before projecting the rock in the valley. Keep this override local.
material.set_editor_property("float_precision_mode", ue.MaterialFloatPrecisionMode.MFPM_FULL)
runpy.run_path(str(Path(__file__).with_name("WallMaterials.py")))["connect_rock_mask"](material)
assert assets.save_loaded_asset(material, False)
ue.log("El Capitan granite saved with ledge effects")
