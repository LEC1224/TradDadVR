"""Shared wiring for the three granite material builders."""
import unreal as ue


def connect_rock_mask(material):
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
