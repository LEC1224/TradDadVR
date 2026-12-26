"""Rebuild climb controls and gear materials with Unreal Python and -AllowCommandletRendering."""

import unreal as ue

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()


def asset(folder, name, cls, factory):
    if assets.does_asset_exist(f"{folder}/{name}"):
        return assets.load_asset(f"{folder}/{name}")
    return tools.create_asset(name, folder, cls, factory())


def save(obj):
    assert assets.save_loaded_asset(obj, False), obj.get_path_name()


# OpenXR combines bindings before injecting an action. Split the trigger
# from the grip here, then combine the two only for an empty hand in C++.
context = assets.load_asset("/Game/Input/IMC_Climb")
profiles = ("ValveIndex", "OculusTouch", "Vive", "MixedReality")
for hand in ("Left", "Right"):
    trigger = asset("/Game/Input", f"IA_{hand}Trigger", ue.InputAction, ue.InputAction_Factory)
    trigger.set_editor_property("value_type", ue.InputActionValueType.AXIS1D)
    trigger.set_editor_property("action_description", f"{hand} index trigger")
    save(trigger)
    size = asset("/Game/Input", f"IA_{hand}GearSize", ue.InputAction, ue.InputAction_Factory)
    size.set_editor_property("value_type", ue.InputActionValueType.AXIS1D)
    size.set_editor_property("action_description", f"Change size in {hand.lower()} hand")
    save(size)
    grab = assets.load_asset(f"/Game/Input/IA_{hand}Grab")
    for profile in profiles:
        key = ue.Key()
        key.set_editor_property("key_name", ue.Name(f"{profile}_{hand}_Trigger_Axis"))
        assert ue.InputLibrary.key_is_valid(key)
        context.unmap_key(grab, key)
        context.unmap_key(trigger, key)
        context.map_key(trigger, key)
        stick = "Trackpad" if profile == "Vive" else "Thumbstick"
        axis = ue.Key()
        axis.set_editor_property("key_name", ue.Name(f"{profile}_{hand}_{stick}_X"))
        assert ue.InputLibrary.key_is_valid(axis)
        context.unmap_key(size, axis)
        context.map_key(size, axis)

# X already drives the size picker on each hand. Read those same axes for
# strafe and turn when empty, leaving the right Y axis to menu navigation.
forward = asset("/Game/Input", "IA_WalkForward", ue.InputAction, ue.InputAction_Factory)
forward.set_editor_property("value_type", ue.InputActionValueType.AXIS1D)
forward.set_editor_property("action_description", "Walk forward or backward")
save(forward)
for profile in profiles:
    stick = "Trackpad" if profile == "Vive" else "Thumbstick"
    axis = ue.Key()
    axis.set_editor_property("key_name", ue.Name(f"{profile}_Left_{stick}_Y"))
    assert ue.InputLibrary.key_is_valid(axis)
    context.unmap_key(forward, axis)
    context.map_key(forward, axis)
mappings = context.get_editor_property("default_key_mappings").get_editor_property("mappings")
assert len(mappings) == 28
save(context)

# Shade anodised hardware from vertex colour. Fade the lit base while the
# emissive flash is active to keep yellow and white distinct on mobile LDR.
material = asset("/Game/Materials", "M_Protection", ue.Material, ue.MaterialFactoryNew)
edit = ue.MaterialEditingLibrary


def node(kind, x, y, **fields):
    cls = getattr(ue, "MaterialExpression" + kind)
    # The pawn loads this material at startup, so its expressions are
    # rooted during a commandlet. Reuse the nodes on subsequent runs.
    obj = next((e for e in ue.ObjectIterator(cls) if e.get_outer() == material
                and e.get_editor_property("material_expression_editor_x") == x
                and e.get_editor_property("material_expression_editor_y") == y), None)
    if not obj:
        obj = edit.create_material_expression(material, cls, x, y)
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def connect(source, target, pin, output=""):
    assert edit.connect_material_expressions(source, output, target, pin)


p = ue.MaterialProperty
colour = node("VertexColor", -780, -330)
flash = node("VectorParameter", -780, 80, parameter_name="Flash",
             default_value=ue.LinearColor(0, 0, 0, 0))
inverse = node("OneMinus", -460, -130)
connect(flash, inverse, "", "A")
base = node("Multiply", -210, -330)
connect(colour, base, "A")
connect(inverse, base, "B")
assert edit.connect_material_property(base, "", p.MP_BASE_COLOR)
# The LDR headset has no reflection probe in the crack. Approximate a
# skylight on curved metal so the four plates remain readable in shadow.
normal = node("PixelNormalWS", -1100, 530)
view = node("CameraVectorWS", -1100, 750)
inputs = []
for name in ("Tint", "Metal", "N", "V"):
    pin = ue.CustomInput()
    pin.set_editor_property("input_name", ue.Name(name))
    inputs.append(pin)
sky = node("Custom", -550, 510, description="Reflected sky", inputs=inputs,
           output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code="""
float3 r = reflect(-V, N);
float up = saturate(0.5 + 0.5 * r.z);
float rim = 1.0 - saturate(dot(V, N));
float sun = smoothstep(.91, .997, dot(r, float3(-.471, -.578, .666)));
float3 fill = Tint.rgb * (0.04 + 0.08 * up + 0.06 * Metal);
// Anodized lobes reflect their dye as well as a little white light.
float3 metalTint = lerp(float3(.28,.29,.31),float3(1.,1.,1.),saturate(Tint.rgb*1.6));
float spec = .31 * sun + .15 * rim*rim*rim + .14 * smoothstep(.82,.99,up);
return fill + Metal * metalTint * spec;
""")
connect(colour, sky, "Tint")
connect(colour, sky, "Metal", "A")
connect(normal, sky, "N")
connect(view, sky, "V")
fill = node("Multiply", -160, 260)
connect(sky, fill, "A")
connect(inverse, fill, "B")
emission = node("Add", 100, 260)
connect(fill, emission, "A")
connect(flash, emission, "B")
assert edit.connect_material_property(emission, "", p.MP_EMISSIVE_COLOR)
# Vertex alpha distinguishes webbing from metal without another draw call.
roughness = node("LinearInterpolate", -210, 0, const_a=0.86, const_b=0.55)
connect(colour, roughness, "Alpha", "A")
assert edit.connect_material_property(roughness, "", p.MP_ROUGHNESS)
assert edit.connect_material_property(colour, "A", p.MP_METALLIC)
errors = edit.recompile_material(material)
assert not errors, errors
save(material)

# Neighbouring sizes use the actual hardware meshes. Vertex colours show
# the size even against dark rock. A rim keeps their silhouettes legible.
material = asset("/Game/Materials", "M_GearPreview", ue.Material, ue.MaterialFactoryNew)
material.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
colour = node("VertexColor", -780, -330)
rim = node("Fresnel", -780, 50, exponent=2.2, base_reflect_fraction=0.28)
light = node("Multiply", -490, -50, const_b=0.32)
connect(rim, light, "A")
glint = node("Add", -260, -230)
connect(colour, glint, "A")
connect(light, glint, "B")
assert edit.connect_material_property(glint, "", p.MP_EMISSIVE_COLOR)
opacity = node("ScalarParameter", -780, 300, parameter_name="Opacity", default_value=0.0)
edge = node("LinearInterpolate", -480, 170, const_a=0.47, const_b=1.0)
connect(rim, edge, "Alpha")
fade = node("Multiply", -220, 180)
connect(opacity, fade, "A")
connect(edge, fade, "B")
assert edit.connect_material_property(fade, "", p.MP_OPACITY)
errors = edit.recompile_material(material)
assert not errors, errors
save(material)
ue.log("Saved protection materials and independent hand triggers and size controls")
