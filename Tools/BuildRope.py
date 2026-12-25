"""Recreate the checked-in climbing rope assets with the Unreal Python commandlet."""

import math
from pathlib import Path
import struct
import unreal as ue


def braid(u, v):
    # Two families of 16 carriers, each going over two, then under two.
    # Integer turns close both seams. Bake the shadows, twist and individual
    # yarns here so the mobile shader only has to filter a single colour map.
    a, b = 16 * u + 24 * v, 16 * u - 24 * v
    i, j = math.floor(a), math.floor(b)
    over = (i + j) % 4 < 2
    lane, cross = (a, b) if over else (b, a)
    carrier = math.floor(lane)
    x = lane - carrier
    y = (cross + carrier) % 2 * .5
    crown = math.sin(math.pi * x)
    arch = math.sin(math.pi * y)
    light = (.64 + .36 * crown ** .5) * (.66 + .34 * arch ** .55)
    light += .07 * math.sin(math.tau * x) * arch
    light += .054 * math.cos(math.tau * (4 * lane + .5 * cross))
    light += .023 * math.cos(math.tau * (7 * lane + 1.25 * cross))
    if over and carrier % 8 == 0:
        dye = (30, 42, 59)
    elif over and carrier % 8 == 1:
        dye = (255, 227, 155)
    elif not over and carrier % 8 == 4:
        dye = (142, 41, 22)
    else:
        dye = (255, 137, 38) if over else (255, 99, 22)
    return bytes(max(0, min(255, round(channel * light + 8 * arch * crown))) for channel in reversed(dye))


folder = "/Game/Materials"
source = Path(__file__).resolve().parents[1] / "Saved" / "T_RopeSheath.tga"
width, height = 256, 512
with source.open("wb") as file:
    file.write(struct.pack("<BBB9xHHBB", 0, 0, 2, width, height, 24, 32))
    for row in range(height):
        for col in range(width):
            file.write(braid((col + .5) / width, (row + .5) / height))


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


tools = ue.AssetToolsHelpers.get_asset_tools()
assets = ue.EditorAssetLibrary
task = configure(ue.AssetImportTask(), filename=str(source), destination_path=folder,
                 automated=True, replace_existing=True, save=False)
tools.import_asset_tasks([task])
texture = assets.load_asset(folder + "/T_RopeSheath")
configure(texture, srgb=True, never_stream=True)
assert assets.save_loaded_asset(texture, False)

edit = ue.MaterialEditingLibrary
if assets.does_asset_exist(folder + "/M_Rope"):
    material = assets.load_asset(folder + "/M_Rope")
else:
    material = tools.create_asset("M_Rope", folder, ue.Material, ue.MaterialFactoryNew())


def node(kind, x, y, **fields):
    cls = getattr(ue, "MaterialExpression" + kind)
    existing = next((e for e in ue.ObjectIterator(cls) if e.get_outer() == material
                     and e.get_editor_property("material_expression_editor_x") == x
                     and e.get_editor_property("material_expression_editor_y") == y), None)
    return configure(existing or edit.create_material_expression(material, cls, x, y), **fields)


# A little fill keeps the weave legible against a dark crack in mobile LDR.
p = ue.MaterialProperty
sheath = node("TextureSample", -720, -150, texture=texture)
tint = node("Multiply", -440, -150)
assert edit.connect_material_expressions(sheath, "RGB", tint, "A")
assert edit.connect_material_expressions(node("VertexColor", -720, 140), "", tint, "B")
fill = node("Multiply", -200, 200, const_b=.15)
assert edit.connect_material_expressions(tint, "", fill, "A")
for expr, output in [(tint, p.MP_BASE_COLOR), (fill, p.MP_EMISSIVE_COLOR),
                     (node("Constant", -200, -60, r=.78), p.MP_ROUGHNESS),
                     (node("Constant", -200, 60, r=.26), p.MP_SPECULAR)]:
    assert edit.connect_material_property(expr, "", output)
assert assets.save_loaded_asset(material, False)
ue.log("Saved woven rope material and sheath")
