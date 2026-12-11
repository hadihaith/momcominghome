"""Link compatible Fab animation skeletons to SK_Mannequin and generate looped Home Screen theme."""

from pathlib import Path
import math
import random
import struct
import wave

import unreal as ue


BASE_SKELETON_PATH = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
FAB_SKELETON_PATHS = [
    "/Game/DeadBodies_Poses_nikoff/Demo/Mannequins/Meshes/SK_Mannequin",
    "/Game/FreeAnimationLibrary/Demo/Characters/Mannequins/Meshes/SK_Mannequin",
    "/Game/FreeAnimationsPack/Demo/Characters/Mannequins/Meshes/SK_Mannequin",
    "/Game/FreeSampleAnimationSet/Demo/Mannequins/Meshes/SK_Mannequin",
]


def link_compatible_skeletons():
    assets = ue.EditorAssetLibrary
    base_skel = assets.load_asset(BASE_SKELETON_PATH)
    if not base_skel:
        raise RuntimeError(f"Could not load base skeleton {BASE_SKELETON_PATH}")

    added = 0
    for path in FAB_SKELETON_PATHS:
        other = assets.load_asset(path)
        if not other:
            ue.log_warning(f"Fab skeleton not found, skipping: {path}")
            continue
        base_skel.add_compatible_skeleton(other)
        added += 1

    if not assets.save_loaded_asset(base_skel, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {BASE_SKELETON_PATH}")

    compat = base_skel.get_editor_property("compatible_skeletons")
    ue.log(f"MomsComingHome: linked {added} Fab skeletons (compatible_skeletons={len(compat)})")


def midi_to_hz(note):
    return 440.0 * (2.0 ** ((note - 69) / 12.0))


def build_home_theme_wav(out_path: Path):
    sample_rate = 44100
    bpm = 150.0
    beat_sec = 60.0 / bpm          # 0.4s per beat
    num_bars = 8
    beats_per_bar = 4
    total_beats = num_bars * beats_per_bar  # 32 beats
    duration = total_beats * beat_sec       # 12.8s exact
    num_samples = int(round(duration * sample_rate))  # 564,480 samples

    # Walking sneaky minor pizzicato bass (1 note per beat, 32 beats)
    # C3=48, D3=50, Eb3=51, F3=53, G3=55, Ab3=56, B2=47, G2=43
    bar_a = [48, 55, 51, 55]   # C3  G3  Eb3 G3
    bar_b = [48, 56, 55, 53]   # C3  Ab3 G3  F3
    bar_c = [51, 55, 50, 47]   # Eb3 G3  D3  B2
    bar_d = [48, 50, 51, 43]   # C3  D3  Eb3 G2
    bass_notes = bar_a + bar_b + bar_a + bar_c + bar_a + bar_b + bar_c + bar_d

    # Bouncy staccato marimba/xylophone counter-melody (eighth-note grid: 64 steps, None = rest)
    # C5=72, D5=74, Eb5=75, F5=77, G5=79, Ab5=80, B4=71
    melody_pattern = [
        72, None, 75, None, 79, None, None, 75,
        80, None, 79, None, 75, 74, 72, None,
        75, None, 79, None, 80, None, 79, None,
        77, 75, 74, None, 71, None, None, None,
        72, None, 75, 77, 79, None, 75, None,
        80, None, 82, None, 79, None, None, None,
        77, None, 75, 74, 72, None, 75, None,
        74, None, 71, None, 72, None, None, None,
    ]

    samples = [0.0] * num_samples
    rng = random.Random(42)

    # Render plucked pizzicato bass notes
    for beat_idx, midi in enumerate(bass_notes):
        start_t = beat_idx * beat_sec
        freq = midi_to_hz(midi)
        note_len = 0.34
        start_i = int(start_t * sample_rate)
        n_count = int(note_len * sample_rate)
        for j in range(n_count):
            t = j / sample_rate
            attack = min(1.0, t / 0.008)
            env = attack * math.exp(-t * 9.5)
            # Warm woody pizzicato (fundamental + soft octave + subtle 3rd)
            val = (
                0.72 * math.sin(2.0 * math.pi * freq * t)
                + 0.22 * math.sin(2.0 * math.pi * freq * 2.0 * t)
                + 0.06 * math.sin(2.0 * math.pi * freq * 3.0 * t)
            )
            idx = (start_i + j) % num_samples
            samples[idx] += 0.42 * env * val

    # Render bouncy marimba/xylophone staccato melody
    eighth_sec = beat_sec * 0.5
    for step_idx, midi in enumerate(melody_pattern):
        if midi is None:
            continue
        start_t = step_idx * eighth_sec
        freq = midi_to_hz(midi)
        note_len = 0.22
        start_i = int(start_t * sample_rate)
        n_count = int(note_len * sample_rate)
        for j in range(n_count):
            t = j / sample_rate
            attack = min(1.0, t / 0.004)
            env = attack * math.exp(-t * 16.0)
            val = (
                0.78 * math.sin(2.0 * math.pi * freq * t)
                + 0.17 * math.sin(2.0 * math.pi * freq * 2.0 * t)
                + 0.05 * math.sin(2.0 * math.pi * freq * 4.0 * t)
            )
            idx = (start_i + j) % num_samples
            samples[idx] += 0.28 * env * val

    # Soft off-beat shaker ticks for comedic tip-toe rhythm
    for step_idx in range(len(melody_pattern)):
        if step_idx % 2 == 1:
            start_t = step_idx * eighth_sec
            start_i = int(start_t * sample_rate)
            n_count = int(0.045 * sample_rate)
            prev_noise = 0.0
            for j in range(n_count):
                t = j / sample_rate
                env = min(1.0, t / 0.002) * math.exp(-t * 65.0)
                raw = rng.uniform(-1.0, 1.0)
                high = raw - prev_noise * 0.65
                prev_noise = raw
                idx = (start_i + j) % num_samples
                samples[idx] += 0.055 * env * high

    # Normalize safely to ~0.55 peak and apply tiny 4ms edge cross-fade for click-free looping
    peak = max(abs(s) for s in samples) or 1.0
    gain = 0.55 / peak
    fade_samples = int(0.004 * sample_rate)
    for k in range(fade_samples):
        w = k / fade_samples
        samples[k] *= w
        samples[num_samples - 1 - k] *= w

    pcm = bytearray()
    for s in samples:
        clamped = max(-1.0, min(1.0, s * gain))
        pcm.extend(struct.pack("<h", int(clamped * 32767.0)))

    out_path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(out_path), "wb") as wav_file:
        wav_file.setnchannels(1)
        wav_file.setsampwidth(2)
        wav_file.setframerate(sample_rate)
        wav_file.writeframes(pcm)


def create_home_theme():
    assets = ue.EditorAssetLibrary
    tools = ue.AssetToolsHelpers.get_asset_tools()
    scratch = Path(ue.Paths.project_saved_dir()).resolve() / "HouseGenerator"
    wav_path = scratch / "S_HomeTheme.wav"
    build_home_theme_wav(wav_path)

    task = ue.AssetImportTask()
    task.filename = str(wav_path)
    task.destination_path = "/Game/House/Audio"
    task.destination_name = "S_HomeTheme"
    task.replace_existing = True
    task.automated = True
    task.save = True
    tools.import_asset_tasks([task])

    asset_path = "/Game/House/Audio/S_HomeTheme"
    sound = assets.load_asset(asset_path)
    if not sound:
        raise RuntimeError(f"Could not load imported {asset_path}")

    sound.set_editor_property("looping", True)
    if not assets.save_loaded_asset(sound, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset_path}")

    ue.log(
        f"MomsComingHome: S_HomeTheme ready (looping={sound.get_editor_property('looping')}, "
        f"duration={sound.get_editor_property('duration'):.2f}s)"
    )


def main():
    link_compatible_skeletons()
    create_home_theme()
    ue.log("MomsComingHome: link_fab_assets complete")


if __name__ == "__main__":
    main()
