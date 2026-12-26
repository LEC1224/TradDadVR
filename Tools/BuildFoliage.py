"""Build the masked leaf material using the Unreal Python commandlet."""
from pathlib import Path
import unreal as ue

folder = "/Game/Materials"
assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
prop = ue.MaterialProperty


def configure(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def node(kind, x, y, **fields):
    cls = getattr(ue, "MaterialExpression" + kind)
    return configure(edit.create_material_expression(material, cls, x, y), **fields)


def multiply(a, b, x, y):
    result = node("Multiply", x, y)
    assert edit.connect_material_expressions(a, "", result, "A")
    assert edit.connect_material_expressions(b, "", result, "B")
    return result


source = Path(__file__).resolve().parents[1] / "Saved" / "T_Boughs.tga"
task = configure(ue.AssetImportTask(), filename=str(source), destination_path=folder,
                 automated=True, replace_existing=True, save=False)
tools.import_asset_tasks([task])
texture = assets.load_asset(folder + "/T_Boughs")
configure(texture, srgb=False, compression_settings=ue.TextureCompressionSettings.TC_MASKS)
assert assets.save_loaded_asset(texture, False)
# Existing materials reference this texture directly. Reimport the atlas
# without tearing down the graph loaded by the crag's class defaults.
if not assets.does_asset_exist(folder + "/M_Foliage"):
    material = tools.create_asset("M_Foliage", folder, ue.Material, ue.MaterialFactoryNew())
    configure(material, blend_mode=ue.BlendMode.BLEND_MASKED, two_sided=True, opacity_mask_clip_value=.34)
    leaves = node("TextureSample", -920, -170, texture=texture, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
    shade = multiply(leaves, node("VertexColor", -930, -420), -610, -180)
    base = multiply(shade, node("Constant", -600, -290, r=1.94), -340, -240)
    # A little transmitted light keeps the underside of fine leaves legible.
    fill = multiply(shade, node("Constant", -570, 0, r=.39), -305, -30)
    for output, pin, target in [(base, "", prop.MP_BASE_COLOR), (leaves, "A", prop.MP_OPACITY_MASK),
                                (fill, "", prop.MP_EMISSIVE_COLOR),
                                (node("Constant", -260, 100, r=.85), "", prop.MP_ROUGHNESS),
                                (node("Constant", -260, 180, r=.16), "", prop.MP_SPECULAR)]:
        assert edit.connect_material_property(output, pin, target)
else:
    material = assets.load_asset(folder + "/M_Foliage")
# Broad specular highlights reveal entire cards at grazing angles.
configure(material, fully_rough=True)
assert assets.save_loaded_asset(material, False)
ue.log("Foliage atlas and material saved")
