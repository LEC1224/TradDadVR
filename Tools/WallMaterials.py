"""Shared wiring for the three granite material builders."""
import unreal as ue


# Ease the view down the drop while keeping the ledge fixed.
LEDGE = """
float drop = max(0., LedgeHeight - Position.z);
float k = 0.16 * Strength * smoothstep(25., 160., drop);
"""
DOLLY = LEDGE + "return float3(0., 0., -k * drop);"

# Hold detail and the existing ledge effect share the vertex offset.
# The primary view keeps one shape for both eyes during stereo rendering.
HOLD_DETAIL = """
float3 inset = float3(ChipXY,ChipZ.x);
float3 delta = Position + inset - DFHackToFloat(PrimaryView.WorldCameraOrigin);
float fade = smoothstep(98.,172.,length(delta)) * ChipZ.y;
return inset * fade + float3(0.,0.,-k * drop);
"""


def connect_hold_detail(material):
    edit = ue.MaterialEditingLibrary
    offset = edit.get_material_property_input_node(material, ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    if not offset:  # A fresh granite graph gets its ledge effect in BuildEdgeWarning.
        return
    assert offset.get_editor_property("description") == "Ledge perspective"
    pins = list(offset.get_editor_property("inputs"))
    if not any(str(pin.get_editor_property("input_name")) == "ChipXY" for pin in pins):
        names = ("ChipXY", "ChipZ")
        for name in names:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        offset.set_editor_property("inputs", pins)
        for i, name in enumerate(names):
            uv = edit.create_material_expression(material, ue.MaterialExpressionTextureCoordinate, -850, 1000 + 150*i)
            uv.set_editor_property("coordinate_index", i)
            assert edit.connect_material_expressions(uv, "", offset, name)
    offset.set_editor_property("code", LEDGE + HOLD_DETAIL)


def connect_rock_mask(material):
    connect_hold_detail(material)
    vertex = next(n for n in ue.ObjectIterator(ue.MaterialExpressionVertexColor) if n.get_outer() == material)
    shaders = {n.get_editor_property("description"): n for n in ue.ObjectIterator(ue.MaterialExpressionCustom)
               if n.get_outer() == material}
    for label in ("Crystal relief", "Feldspar and quartz"):
        expr = shaders[label]
        pins = list(expr.get_editor_property("inputs"))
        if not any(str(p.get_editor_property("input_name")) == "RouteMask" for p in pins):
            mask = ue.CustomInput()
            mask.set_editor_property("input_name", "RouteMask")
            expr.set_editor_property("inputs", pins + [mask])
        assert ue.MaterialEditingLibrary.connect_material_expressions(vertex, "A", expr, "RouteMask")
