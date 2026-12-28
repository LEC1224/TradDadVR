"""Rebuild just the menu's OpenXR assets with Unreal's Python commandlet."""

import unreal


ROOT = "/Game/Input"
assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()


def load_or_create(name, cls, factory):
    path = f"{ROOT}/{name}"
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    return tools.create_asset(name, ROOT, cls, factory())


def save(obj):
    if not assets.save_loaded_asset(obj, False):
        raise RuntimeError(f"Could not save {obj.get_path_name()}")


def action(name, description, kind=unreal.InputActionValueType.BOOLEAN):
    obj = load_or_create(name, unreal.InputAction, unreal.InputAction_Factory)
    obj.set_editor_property("value_type", kind)
    obj.set_editor_property("action_description", description)
    save(obj)
    return obj


menu = action("IA_Menu", "Toggle climbing menu")
select = action("IA_Select", "Select menu item")
topo = action("IA_Topo", "Bring the crag topo to the reader")
navigate = action("IA_Navigate", "Move through menu", unreal.InputActionValueType.AXIS1D)

context = load_or_create("IMC_Menu", unreal.InputMappingContext, unreal.InputMappingContext_Factory)
context.set_editor_property("context_description", "Climbing menu")
context.unmap_all()

# OpenXR resolves keys per interaction profile. Keep the menu independent of
# the trigger and grip so it can be operated while hanging from a hold.
# FrameOpenXR mirrors the Touch actions into Valve's native profile and
# remaps Menu to the right controller. Index has no app menu button.
profiles = (
    ("ValveIndex", "Left_Thumbstick_Click", "Right_A_Click", "Right_Thumbstick_Y"),
    ("OculusTouch", "Left_Menu_Click", "Right_A_Click", "Right_Thumbstick_Y"),
    ("Vive", "Left_Menu_Click", "Right_Trackpad_Click", "Right_Trackpad_Y"),
    ("MixedReality", "Left_Menu_Click", "Right_Thumbstick_Click", "Right_Thumbstick_Y"),
)
expected = set()
for profile, *buttons in profiles:
    bindings = list(zip((menu, select, navigate), buttons))
    if profile in ("ValveIndex", "OculusTouch"):
        bindings.append((topo, "Right_B_Click"))
    for obj, button in bindings:
        name = f"{profile}_{button}"
        key = unreal.Key()
        key.set_editor_property("key_name", unreal.Name(name))
        if not unreal.InputLibrary.key_is_valid(key):
            raise RuntimeError(f"Unregistered OpenXR key {name}")
        context.map_key(obj, key)
        expected.add((obj.get_name(), name))

data = context.get_editor_property("default_key_mappings")
mappings = data.get_editor_property("mappings")
actual = {(item.get_editor_property("action").get_name(),
           str(item.get_editor_property("key").get_editor_property("key_name"))) for item in mappings}
assert actual == expected and len(mappings) == len(expected), (actual, expected)
save(context)
unreal.log(f"Saved {len(mappings)} verified OpenXR menu bindings")
