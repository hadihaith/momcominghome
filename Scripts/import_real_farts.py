"""Cuts six real fart recordings out of the Yle Arkisto field recording and imports them as the fart set.

Source (CC BY 4.0, credit required; see Content/House/Audio/AUDIO_LICENSES.md):
    "Farts // pieruja" by YleArkisto, https://freesound.org/s/425594/
    Mirror: https://commons.wikimedia.org/wiki/File:425594_ylearkisto_farts-pieruja.wav

Download the WAV once to Saved/HouseGenerator/Sources/yle_farts_pieruja.wav (it is 80 MB, so it stays out of git),
then run headless from the project root:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/import_real_farts.py

Each clip is mixed to mono, high-passed at 40 Hz, peak-normalized to -1 dBFS and given short fades. The script
replaces the old synthesized S_Fart_* waves and rebuilds SC_Fart as a random no-repeat cue with pitch variation.
"""

import math
import struct
import wave
from pathlib import Path

SOURCE = Path(__file__).resolve().parent.parent / "Saved" / "HouseGenerator" / "Sources" / "yle_farts_pieruja.wav"
OUT_DIR = Path(__file__).resolve().parent.parent / "Saved" / "HouseGenerator" / "RealFarts"
DESTINATION = "/Game/House/Audio/Farts"
SFX_CLASS = "/Game/House/Audio/Mix/SCL_HouseSFX"
OLD_SYNTH = ["S_Fart_Squeaker", "S_Fart_ClassicRip", "S_Fart_Bubbly", "S_Fart_TubaToot", "S_Fart_Flutter", "S_Fart_Sneaky"]

# (asset name, start seconds, end seconds) in the source. Picked for strong low-frequency buzz and no voices.
CLIPS = [
    ("S_Fart_Real_Thunder", 284.82, 286.22),
    ("S_Fart_Real_Rumble", 280.81, 282.32),
    ("S_Fart_Real_Pop", 211.74, 212.31),
    ("S_Fart_Real_Toot", 135.75, 136.37),
    ("S_Fart_Real_Squeak", 120.70, 121.97),
    ("S_Fart_Real_Classic", 85.16, 86.21),
]
PRE_ROLL = 0.03
TAIL = 0.15


def read_clip(source, start, end):
    with wave.open(str(source), "rb") as w:
        channels, width, rate = w.getnchannels(), w.getsampwidth(), w.getframerate()
        first = max(0, int((start - PRE_ROLL) * rate))
        w.setpos(first)
        data = w.readframes(int((end - start + PRE_ROLL + TAIL) * rate))
    frame = channels * width
    samples = []
    for offset in range(0, len(data) - frame + 1, frame):
        total = 0
        for channel in range(channels):
            raw = data[offset + channel * width:offset + (channel + 1) * width]
            total += int.from_bytes(raw, "little", signed=True) / float(1 << (8 * width - 1))
        samples.append(total / channels)
    return samples, rate


def master(samples, rate, peak=0.89, fade_in=0.004, fade_out=0.06):
    alpha = math.exp(-2 * math.pi * 40 / rate)
    out, prev_x, prev_y = [], 0.0, 0.0
    for x in samples:
        y = alpha * (prev_y + x - prev_x)
        prev_x, prev_y = x, y
        out.append(y)
    gain = peak / (max(abs(v) for v in out) or 1.0)
    count = len(out)
    fade_in_n, fade_out_n = int(fade_in * rate), int(fade_out * rate)
    return [v * gain * min(1.0, i / max(1, fade_in_n), (count - 1 - i) / max(1, fade_out_n)) for i, v in enumerate(out)]


def write(path, samples, rate):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, v)) * 32767)) for v in samples))


def render():
    if not SOURCE.exists():
        raise RuntimeError(f"Download https://freesound.org/s/425594/ (or the Commons mirror) to {SOURCE} first")
    written = []
    for name, start, end in CLIPS:
        samples, rate = read_clip(SOURCE, start, end)
        path = OUT_DIR / f"{name}.wav"
        write(path, master(samples, rate), rate)
        written.append((name, path))
    return written


def import_into_unreal(written):
    import unreal as ue

    assets = ue.EditorAssetLibrary
    tools = ue.AssetToolsHelpers.get_asset_tools()
    tasks = []
    for name, path in written:
        task = ue.AssetImportTask()
        task.filename = str(path)
        task.destination_path = DESTINATION
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    waves = [assets.load_asset(f"{DESTINATION}/{name}") for name, _ in written]
    if not all(waves):
        raise RuntimeError("A real fart clip did not import")

    cue_path = f"{DESTINATION}/SC_Fart"
    if assets.does_asset_exist(cue_path):
        assets.delete_asset(cue_path)
    cue = tools.create_asset("SC_Fart", DESTINATION, ue.SoundCue, ue.SoundCueFactoryNew())
    if not ue.HouseEditorTools.build_random_sound_cue(cue, waves, 0.93, 1.08, 0.95, 1.0, 2200.0):
        raise RuntimeError("Could not build SC_Fart")
    sfx_class = assets.load_asset(SFX_CLASS)
    if sfx_class:
        cue.set_editor_property("sound_class_object", sfx_class)
    assets.save_loaded_asset(cue)

    for old in OLD_SYNTH:
        if assets.does_asset_exist(f"{DESTINATION}/{old}"):
            assets.delete_asset(f"{DESTINATION}/{old}")
    ue.log_warning(f"Real farts: imported {len(waves)} clips and rebuilt {cue_path}")


written = render()
try:
    import unreal  # noqa: F401
    import_into_unreal(written)
except ImportError:
    for name, path in written:
        print(f"Wrote {path}")
