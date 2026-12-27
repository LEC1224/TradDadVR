"""Import the atlas produced by Test-Climbing.ps1 -Filter TradDadVR.Art.Catalog."""
from pathlib import Path
import unreal as ue

src = Path(__file__).resolve().parents[1] / 'Saved' / 'T_GearCatalog.png'
task = ue.AssetImportTask()
task.filename = str(src)
task.destination_path = '/Game/Materials'
task.automated = True
task.replace_existing = True
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
assert task.imported_object_paths
tex = ue.EditorAssetLibrary.load_asset('/Game/Materials/T_GearCatalog')
tex.set_editor_property('srgb', True)
tex.set_editor_property('never_stream', True)
tex.set_editor_property('lod_group', ue.TextureGroup.TEXTUREGROUP_UI)
tex.set_editor_property('mip_gen_settings', ue.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
assert ue.EditorAssetLibrary.save_loaded_asset(tex, False)
