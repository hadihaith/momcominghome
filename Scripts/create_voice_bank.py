"""Builds the sound class and the bank of default lines behind UHouseVoiceComponent.

    /Game/House/Audio/Mix/SCL_HouseVoices                  Options -> Sound -> Character voices
    /Game/House/Imported/Audio/Voices/DA_HouseVoices       which sounds each event uses, how loud, how far and how urgent

Run headless from the project root, after create_comedy_audio.py:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_voice_bank.py
"""

import unreal as ue

MIX = "/Game/House/Audio/Mix"
VOICES = "/Game/House/Imported/Audio/Voices"
AUDIO = "/Game/House/Audio"
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()

EVENT, PRIORITY = ue.HouseVoiceEvent, ue.HouseVoicePriority

# event: (sounds, priority, volume, inner radius, falloff, cooldown)
LINES = {
    "MOM_ARRIVES": ([f"{VOICES}/S_Voice_MomArrives_{n}" for n in (1, 2)], "HIGH", 1.1, 1800, 9000, 5.0),
    "MOM_CATCH_KID": ([f"{VOICES}/S_Voice_MomCatch_{n}" for n in (1, 2, 3)], "HIGH", 1.0, 450, 3000, 1.0),
    "MOM_SLIPPER_BONK": ([f"{VOICES}/S_Voice_MomBonk_{n}" for n in (1, 2, 3)], "MEDIUM", 0.95, 450, 3000, 0.8),
    "MOM_LEGO_STEP": ([f"{AUDIO}/Mischief/S_MomOww_{n}" for n in ("Long", "Triple", "Yelp")], "HIGH", 1.0, 700, 5000, 0.0),
    "MOM_STINK": ([f"{AUDIO}/Mom/S_MomEw_{n}" for n in ("Cough", "Ugh")], "MEDIUM", 1.0, 300, 2000, 0.0),
    "MOM_MUTTER": ([f"{AUDIO}/Mischief/S_MomMutter_{n}" for n in (1, 2, 3)], "LOW", 0.9, 350, 2000, 2.0),
    "KID_PICKED_UP": ([f"{VOICES}/S_Voice_KidPickedUp_{n}" for n in (1, 2, 3)], "HIGH", 1.0, 380, 2800, 0.5),
    "KID_CRY": ([f"{AUDIO}/Crying/S_BabyCry_{n}" for n in ("Wail", "Sob", "Hiccup")], "HIGH", 0.95, 380, 2800, 0.0),
    "KID_FART": ([f"{AUDIO}/Farts/S_Fart_Real_{n}" for n in ("Thunder", "Rumble", "Pop", "Toot", "Squeak", "Classic")], "HIGH", 1.2, 320, 2200, 0.0),
    "KID_JAILBREAK": ([f"{VOICES}/S_Voice_KidJailbreak_{n}" for n in (1, 2, 3)], "HIGH", 1.0, 400, 3200, 1.0),
    "KID_BONKED": ([f"{VOICES}/S_Voice_KidBonked_{n}" for n in (1, 2, 3)], "MEDIUM", 0.9, 350, 2400, 0.8),
}
PRESSED = {"KID_CRY", "KID_FART"}
# The synthesized voices are far denser than a levelled recording. This brings both to about the same loudness.
TRIM = {"MOM_ARRIVES": 0.38, "MOM_CATCH_KID": 0.36, "MOM_SLIPPER_BONK": 0.36, "MOM_LEGO_STEP": 0.6, "MOM_STINK": 0.65, "MOM_MUTTER": 0.42,
        "KID_PICKED_UP": 0.33, "KID_JAILBREAK": 0.4, "KID_BONKED": 0.33}


def ensure(name, folder, asset_class, factory):
    path = f"{folder}/{name}"
    asset = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, folder, asset_class, factory)
    if not asset:
        raise RuntimeError(f"Could not create {path}")
    return asset


def need(path):
    asset = assets.load_asset(path)
    if not asset:
        raise RuntimeError(f"Missing {path}")
    return asset


voices = ensure("SCL_HouseVoices", MIX, ue.SoundClass, ue.SoundClassFactory())
assets.save_loaded_asset(voices, only_if_is_dirty=False)

factory = ue.DataAssetFactory()
factory.set_editor_property("data_asset_class", ue.HouseVoiceBank)
bank = ensure("DA_HouseVoices", VOICES, ue.HouseVoiceBank, factory)
lines = []
for event, (sounds, priority, volume, inner, falloff, cooldown) in LINES.items():
    line = ue.HouseVoiceLine()
    line.set_editor_property("event", getattr(EVENT, event))
    line.set_editor_property("priority", getattr(PRIORITY, priority))
    line.set_editor_property("player_pressed", event in PRESSED)
    line.set_editor_property("sounds", [need(path) for path in sounds])
    line.set_editor_property("volume", volume)
    line.set_editor_property("default_trim", TRIM.get(event, 1.0))
    line.set_editor_property("inner_radius", inner)
    line.set_editor_property("falloff", falloff)
    line.set_editor_property("cooldown", cooldown)
    lines.append(line)
bank.set_editor_property("lines", lines)
assets.save_loaded_asset(bank, only_if_is_dirty=False)
ue.log_warning(f"Voice bank: {len(lines)} events, {sum(len(v[0]) for v in LINES.values())} sounds")
