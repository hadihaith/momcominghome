"""Creates the Music and SFX sound classes and the volume mix that Options -> Sound drives at runtime.

    /Game/House/Audio/Mix/SCL_HouseMusic   home theme and round-end stings (the HUD also overrides their components)
    /Game/House/Audio/Mix/SCL_HouseSFX     everything else; it is the project's default sound class (DefaultEngine.ini)
    /Game/House/Audio/Mix/SMX_HouseVolumes the mix AHouseHUD pushes, with per-class volume overrides from the sliders

Run headless from the project root, before create_comedy_audio.py and import_real_farts.py:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/setup_sound_classes.py
"""

import unreal as ue

MIX = "/Game/House/Audio/Mix"
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()


def ensure(name, asset_class, factory):
    path = f"{MIX}/{name}"
    asset = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if not asset:
        asset = tools.create_asset(name, MIX, asset_class, factory)
    if not asset:
        raise RuntimeError(f"Could not create {path}")
    return asset


music = ensure("SCL_HouseMusic", ue.SoundClass, ue.SoundClassFactory())
sfx = ensure("SCL_HouseSFX", ue.SoundClass, ue.SoundClassFactory())
mix = ensure("SMX_HouseVolumes", ue.SoundMix, ue.SoundMixFactory())
for asset in (music, sfx, mix):
    assets.save_loaded_asset(asset, only_if_is_dirty=False)

theme = assets.load_asset("/Game/House/Audio/S_HomeTheme")
if theme:
    theme.set_editor_property("sound_class_object", music)
    assets.save_loaded_asset(theme, only_if_is_dirty=False)

# Report which sounds carry an explicit class; everything without one falls back to the default (SFX).
explicit = {}
for folder in ("/Game/House/Audio", "/Game/Free_Sounds_Pack/cue"):
    for path in assets.list_assets(folder, recursive=True, include_folder=False):
        asset = assets.load_asset(path)
        if isinstance(asset, ue.SoundBase):
            sound_class = asset.get_editor_property("sound_class_object")
            key = sound_class.get_path_name() if sound_class else "(default)"
            explicit[key] = explicit.get(key, 0) + 1
ue.log_warning(f"Sound classes: created {MIX}; sounds per class {explicit}")
