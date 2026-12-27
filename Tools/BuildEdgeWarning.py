"""Run with the Unreal Python commandlet after building the scenery materials."""
from pathlib import Path
import runpy
import unreal as ue

assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
folder = "/Game/Materials"
prop = ue.MaterialProperty

# Viewed down the drop, depth d becomes (1 + k) * d - k * ledge_depth.
# This gives the perspective of a forward dolly and compensating zoom out,
# with the ledge fixed. Ease into the displacement below the nearest holds.
wall = runpy.run_path(str(Path(__file__).with_name("WallMaterials.py")))
DOLLY = wall["DOLLY"]


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def node(kind, x, y, **fields):
    cls = getattr(ue, "MaterialExpression" + kind)
    return configure(edit.create_material_expression(material, cls, x, y), **fields)


def connect(source, target, pin="", output=""):
    assert edit.connect_material_expressions(source, output, target, pin)


if assets.does_asset_exist(folder + "/MPC_Ledge"):
    collection = assets.load_asset(folder + "/MPC_Ledge")
else:
    collection = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        "MPC_Ledge", folder, ue.MaterialParameterCollection, ue.MaterialParameterCollectionFactoryNew())
    configure(collection, scalar_parameters=[
        configure(ue.CollectionScalarParameter(), parameter_name=name) for name in ("EdgeWarning", "LedgeHeight")])
    assert assets.save_loaded_asset(collection, False)

# The mat, hardware and rope are separate primitives. Apply the same
# world-space deformation to each vertex, including long rope segments
# spanning the drop. Keep the hardware's flash and gear colours intact.
# The printed route guide is a Slate widget over the physical cover.
# Preserve Slate's texture and tint inputs, and give the page the same
# vertex offset as the metal rest. Only the crag uses this material.
book = "M_TopoPrint"
if not assets.does_asset_exist(folder + "/" + book):
    assert assets.duplicate_asset("/Engine/EngineMaterials/Widget3DPassThrough", folder + "/" + book)

gear = ("M_Camper", "M_Protection", "M_Rope", "M_Belay", book)
scenery = ("M_Granite", "M_Stone", "M_Foliage", "M_Daylight")
targets = gear if "-GearOnly" in ue.SystemLibrary.get_command_line() else scenery + gear
if "-BookOnly" in ue.SystemLibrary.get_command_line():
    targets = (book,)
for name in targets:
    material = assets.load_asset(folder + "/" + name)
    if name == book:
        # Also used by the rounded prompt above the book and the close button.
        configure(material, blend_mode=ue.BlendMode.BLEND_MASKED, two_sided=False)
    strength = next((e for e in ue.ObjectIterator(ue.MaterialExpressionCollectionParameter)
                     if e.get_outer() == material and str(e.get_editor_property("parameter_name")) == "EdgeWarning"), None)
    if not strength:
        strength = node("CollectionParameter", -850, -720, collection=collection, parameter_name="EdgeWarning")
    for i, channel in enumerate(() if name in gear else (prop.MP_BASE_COLOR, prop.MP_EMISSIVE_COLOR)):
        source = edit.get_material_property_input_node(material, channel)
        if not source or isinstance(source, ue.MaterialExpressionDesaturation):
            continue
        output = edit.get_material_property_input_node_output_name(material, channel)
        fade = node("Desaturation", -240, -650 + i * 190)
        connect(source, fade, output=output)
        connect(strength, fade, "Fraction")
        assert edit.connect_material_property(fade, "", channel)
    if name != "M_Daylight":
        offset = edit.get_material_property_input_node(material, prop.MP_WORLD_POSITION_OFFSET)
        if not offset:
            height = node("CollectionParameter", -850, 810, collection=collection, parameter_name="LedgeHeight")
            position = node("WorldPosition", -850, 620)
            sources = {"Position": position, "LedgeHeight": height, "Strength": strength}
            inputs = [configure(ue.CustomInput(), input_name=key) for key in sources]
            offset = node("Custom", -390, 650, description="Ledge perspective", inputs=inputs,
                          output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=DOLLY)
            for pin, source in sources.items():
                connect(source, offset, pin)
            assert edit.connect_material_property(offset, "", prop.MP_WORLD_POSITION_OFFSET)
        else:
            assert offset.get_editor_property("description") == "Ledge perspective"
            configure(offset, code=DOLLY)
        if name == "M_Granite":
            wall["connect_hold_detail"](material)
        # Sample world-aligned grains at their original coordinates as the valley recedes.
        for expr in ue.ObjectIterator(ue.MaterialExpressionWorldPosition):
            if expr.get_outer() == material:
                configure(expr, world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    assert assets.save_loaded_asset(material, False)
    ue.log("Saved ledge warning on " + name)
