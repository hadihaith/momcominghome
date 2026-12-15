"""Synthesizes and imports the baby crying, Mom "ew!" cough and footstep sounds.

Every sound here is generated procedurally from first principles (oscillators, noise and resonant
filters) by this script. No third-party recordings are used, so the output is original work owned
by the project and safe for commercial release on Steam. See Content/House/Audio/AUDIO_LICENSES.md.

Run headless from the project root:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_comedy_audio.py

Or run with --wav-only outside Unreal to just write the WAV files for listening.
"""

import math
import random
import struct
import sys
import wave
from pathlib import Path

SAMPLE_RATE = 44100
ROOT = "/Game/House/Audio"
SFX_CLASS = "/Game/House/Audio/Mix/SCL_HouseSFX"


# ---------------------------------------------------------------------------
# DSP helpers
# ---------------------------------------------------------------------------

class Resonator:
    """Two-pole band-pass resonator with a time-varying centre frequency (formant filter)."""

    def __init__(self, bandwidth):
        self.bandwidth = bandwidth
        self.y1 = 0.0
        self.y2 = 0.0

    def process(self, x, frequency):
        r = math.exp(-math.pi * self.bandwidth / SAMPLE_RATE)
        a1 = 2 * r * math.cos(2 * math.pi * frequency / SAMPLE_RATE)
        a2 = -r * r
        y = (1 - r) * x + a1 * self.y1 + a2 * self.y2
        self.y2 = self.y1
        self.y1 = y
        return y


class OnePole:
    def __init__(self, cutoff):
        self.state = 0.0
        self.set_cutoff(cutoff)

    def set_cutoff(self, cutoff):
        self.alpha = 1 - math.exp(-2 * math.pi * cutoff / SAMPLE_RATE)

    def process(self, x):
        self.state += (x - self.state) * self.alpha
        return self.state


def lerp(a, b, t):
    return a + (b - a) * t


def smoothstep(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def finish(samples, peak=0.86, fade_in=0.006, fade_out=0.04):
    """Removes DC, normalizes and adds short fades so nothing clicks."""
    if not samples:
        return samples
    mean = sum(samples) / len(samples)
    out = []
    hp_prev_x = 0.0
    hp_prev_y = 0.0
    for x in samples:
        x -= mean
        # Gentle 30 Hz high-pass to remove rumble that small speakers cannot play.
        y = 0.9957 * (hp_prev_y + x - hp_prev_x)
        hp_prev_x = x
        hp_prev_y = y
        out.append(y)
    loudest = max(abs(v) for v in out) or 1.0
    gain = peak / loudest
    count = len(out)
    fade_in_n = max(1, int(fade_in * SAMPLE_RATE))
    fade_out_n = max(1, int(fade_out * SAMPLE_RATE))
    for i in range(count):
        envelope = min(1.0, i / fade_in_n, (count - 1 - i) / fade_out_n)
        out[i] *= gain * max(0.0, envelope)
    return out


def write_wav(path, samples):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as sound:
        sound.setnchannels(1)
        sound.setsampwidth(2)
        sound.setframerate(SAMPLE_RATE)
        sound.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, v)) * 32000)) for v in samples))


# ---------------------------------------------------------------------------
# Baby crying: glottal pulse train through child vowel formants
# ---------------------------------------------------------------------------

def glottal(phase):
    """Rosenberg-style glottal pulse: smooth opening, sharp closure, rich in harmonics."""
    open_q = 0.6
    if phase < open_q * 0.66:
        t = phase / (open_q * 0.66)
        return 0.5 * (1 - math.cos(math.pi * t))
    if phase < open_q:
        t = (phase - open_q * 0.66) / (open_q * 0.34)
        return math.cos(0.5 * math.pi * t)
    return 0.0


def cry_syllable(rng, duration, f0_start, f0_peak, f0_end, breath, rasp):
    """One 'waaah': the 'w' glides formants from rounded to open, pitch rises then falls."""
    count = int(duration * SAMPLE_RATE)
    f1 = Resonator(160)
    f2 = Resonator(220)
    f3 = Resonator(380)
    air = OnePole(5200)
    phase = 0.0
    vibrato_phase = rng.random() * 6.28
    vibrato_rate = rng.uniform(5.5, 7.5)
    out = []
    for i in range(count):
        t = i / count
        if t < 0.3:
            f0 = lerp(f0_start, f0_peak, smoothstep(t / 0.3))
        else:
            f0 = lerp(f0_peak, f0_end, smoothstep((t - 0.3) / 0.7))
        vibrato_phase += 2 * math.pi * vibrato_rate / SAMPLE_RATE
        jitter = 1 + rng.uniform(-0.012, 0.012) * rasp
        f0 *= (1 + 0.025 * math.sin(vibrato_phase)) * jitter
        phase = (phase + f0 / SAMPLE_RATE) % 1.0
        source = glottal(phase) - 0.33
        noise = air.process(rng.uniform(-1, 1))
        source += noise * breath + rasp * 0.4 * noise * glottal(phase)

        w = smoothstep(t / 0.14)  # 'w' -> 'a'
        tail = smoothstep((t - 0.75) / 0.25)  # 'a' -> 'h' as it trails off
        v1 = lerp(lerp(420, 1150, w), 900, tail)
        v2 = lerp(lerp(900, 1750, w), 1500, tail)
        v3 = lerp(3100, 3600, w)
        y = f1.process(source, v1) * 1.0 + f2.process(source, v2) * 0.75 + f3.process(source, v3) * 0.32

        attack = smoothstep(t / 0.06)
        release = 1 - smoothstep((t - 0.82) / 0.18)
        out.append(y * attack * release * (0.85 + 0.15 * math.sin(vibrato_phase * 0.5)))
    return out


def gasp(rng, duration):
    """Short shuddering inhale between sobs."""
    count = int(duration * SAMPLE_RATE)
    body = Resonator(900)
    out = []
    for i in range(count):
        t = i / count
        shudder = 0.6 + 0.4 * math.sin(2 * math.pi * 22 * t * duration)
        envelope = math.sin(math.pi * t) ** 1.5
        out.append(body.process(rng.uniform(-1, 1), lerp(1800, 2600, t)) * envelope * shudder * 0.55)
    return out


def silence(duration):
    return [0.0] * int(duration * SAMPLE_RATE)


def make_cry_wail(rng):
    return (cry_syllable(rng, 1.25, 430, 560, 380, 0.10, 0.5) + gasp(rng, 0.28) +
            cry_syllable(rng, 1.05, 460, 590, 400, 0.12, 0.7) + silence(0.05))


def make_cry_sob(rng):
    parts = []
    for index in range(3):
        parts += cry_syllable(rng, rng.uniform(0.34, 0.45), 470, 540 + index * 15, 430, 0.16, 0.6)
        parts += silence(rng.uniform(0.05, 0.09))
    parts += gasp(rng, 0.24)
    parts += cry_syllable(rng, 1.2, 450, 610, 360, 0.12, 0.9)
    return parts + silence(0.05)


def make_cry_hiccup(rng):
    parts = cry_syllable(rng, 0.95, 410, 520, 430, 0.10, 0.4)
    for _ in range(2):
        parts += silence(0.04)
        parts += cry_syllable(rng, 0.12, 620, 680, 600, 0.06, 0.2)
    parts += gasp(rng, 0.22)
    parts += cry_syllable(rng, 1.15, 440, 575, 370, 0.14, 0.8)
    return parts + silence(0.05)


# ---------------------------------------------------------------------------
# Footsteps: an impact exciting surface resonances, plus Mom's slipper slap
# ---------------------------------------------------------------------------

def decay_noise(rng, duration, decay, cutoff_low=0.0, cutoff_high=20000.0):
    """White noise with an exponential decay, band-limited by two one-pole filters."""
    count = int(duration * SAMPLE_RATE)
    low = OnePole(cutoff_high)
    rumble = OnePole(max(cutoff_low, 1.0))
    out = []
    for i in range(count):
        x = low.process(rng.uniform(-1, 1))
        if cutoff_low > 0:
            x -= rumble.process(x)
        out.append(x * math.exp(-i / (decay * SAMPLE_RATE)))
    return out


def resonate(signal, modes):
    """Sums band-pass resonators (frequency, bandwidth, gain) driven by the same excitation."""
    banks = [(Resonator(bandwidth), frequency, gain) for frequency, bandwidth, gain in modes]
    return [sum(bank.process(x, frequency) * gain for bank, frequency, gain in banks) for x in signal]


def mix(*layers):
    length = max(len(layer) for layer, _, _ in layers)
    out = [0.0] * length
    for layer, gain, offset in layers:
        start = int(offset * SAMPLE_RATE)
        for i, value in enumerate(layer):
            if start + i < length:
                out[start + i] += value * gain
            else:
                out.append(value * gain)
    return out


def creak(rng, duration, frequency):
    """Stick-slip friction: a jittery pulse train through a narrow board resonance."""
    count = int(duration * SAMPLE_RATE)
    board = Resonator(60)
    phase = 0.0
    out = []
    for i in range(count):
        t = i / count
        rate = frequency * (0.8 + 0.4 * t) * (1 + rng.uniform(-0.25, 0.25))
        phase += rate / SAMPLE_RATE
        pulse = 1.0 if phase >= 1.0 else 0.0
        if phase >= 1.0:
            phase -= 1.0
        out.append(board.process(pulse, frequency * 3.1) * math.sin(math.pi * t))
    return out


def slipper_slap(rng, heavy):
    """A soft sole flapping against a heel: two bright, very short slaps."""
    first = resonate(decay_noise(rng, 0.05, 0.007 if heavy else 0.005, 600, 7000), [(1600, 900, 1.0), (3100, 1400, 0.6)])
    second = resonate(decay_noise(rng, 0.04, 0.005, 900, 8000), [(2100, 1200, 1.0)])
    return mix((first, 1.0, 0.0), (second, 0.45, rng.uniform(0.045, 0.07)))


def step(rng, surface, heavy):
    scale = 0.82 if heavy else 1.12
    length = 0.32 if heavy else 0.2
    if surface == "Wood":
        hit = decay_noise(rng, length, 0.03 if heavy else 0.018, 40, 5000)
        body = resonate(hit, [(190 * scale, 40, 1.4), (540 * scale, 90, 0.9), (1250 * scale, 220, 0.4)])
        layers = [(body, 1.0, 0.0), (decay_noise(rng, 0.02, 0.003, 1500, 9000), 0.35, 0.0)]
        if heavy and rng.random() < 0.6:
            layers.append((creak(rng, rng.uniform(0.12, 0.2), rng.uniform(95, 140)), 0.25, 0.05))
    elif surface == "Carpet":
        hit = decay_noise(rng, length, 0.045 if heavy else 0.03, 30, 420 if heavy else 520)
        body = resonate(hit, [(95 * scale, 70, 1.6), (210 * scale, 120, 0.6)])
        scuff = decay_noise(rng, 0.09, 0.03, 1200, 3800)
        layers = [(body, 1.0, 0.0), (scuff, 0.08, 0.015)]
    elif surface == "Tile":
        hit = decay_noise(rng, length * 0.8, 0.012 if heavy else 0.008, 400, 12000)
        body = resonate(hit, [(2350 * scale, 160, 0.7), (4100 * scale, 260, 0.45), (650 * scale, 120, 0.35)])
        layers = [(body, 1.0, 0.0), (decay_noise(rng, 0.012, 0.0015, 3000, 14000), 0.5, 0.0)]
    else:  # Stairs: a hollow box under the tread.
        hit = decay_noise(rng, length * 1.4, 0.05 if heavy else 0.035, 30, 2600)
        body = resonate(hit, [(118 * scale, 22, 2.2), (240 * scale, 45, 1.0), (760 * scale, 140, 0.35)])
        layers = [(body, 1.0, 0.0), (decay_noise(rng, 0.02, 0.003, 1200, 7000), 0.3, 0.0)]
    if heavy:
        layers.append((slipper_slap(rng, True), 0.18 if surface == "Carpet" else 0.42, 0.0))
    return mix(*layers) + silence(0.03)


def step_maker(surface, heavy):
    return lambda rng: step(rng, surface, heavy)


# ---------------------------------------------------------------------------
# Mom: cough plus a disgusted "ewww"
# ---------------------------------------------------------------------------

def cough(rng, duration=0.22, pitch=1.0):
    count = int(duration * SAMPLE_RATE)
    tract = Resonator(500)
    tract2 = Resonator(900)
    phase = 0.0
    out = []
    for i in range(count):
        t = i / count
        noise = rng.uniform(-1, 1)
        phase = (phase + 150 * pitch / SAMPLE_RATE) % 1.0
        voiced = (glottal(phase) - 0.33) * 0.5 * (1 - t)
        source = noise * 0.9 + voiced
        y = tract.process(source, 650 * pitch) * 1.2 + tract2.process(source, 1500 * pitch) * 0.8
        envelope = smoothstep(t / 0.04) * math.exp(-t * 6)
        out.append(y * envelope)
    return out


def vowel(rng, duration, f0_start, f0_end, formants_start, formants_end, breath=0.08):
    count = int(duration * SAMPLE_RATE)
    filters = [Resonator(90), Resonator(130), Resonator(220)]
    gains = [1.0, 0.6, 0.25]
    air = OnePole(4000)
    phase = 0.0
    out = []
    for i in range(count):
        t = i / count
        glide = smoothstep(t / 0.85)
        f0 = lerp(f0_start, f0_end, t) * (1 + rng.uniform(-0.01, 0.01))
        phase = (phase + f0 / SAMPLE_RATE) % 1.0
        source = glottal(phase) - 0.33 + air.process(rng.uniform(-1, 1)) * breath
        y = 0.0
        for filt, gain, start, end in zip(filters, gains, formants_start, formants_end):
            y += filt.process(source, lerp(start, end, glide)) * gain
        envelope = smoothstep(t / 0.08) * (1 - smoothstep((t - 0.7) / 0.3))
        out.append(y * envelope)
    return out


def make_mom_ew(rng):
    parts = cough(rng, 0.2) + silence(0.06) + cough(rng, 0.17, 1.1) + silence(0.08)
    # "Ewww": /i/ gliding to /u/, with a falling, disgusted pitch.
    parts += vowel(rng, 0.62, 260, 185, (330, 2300, 2900), (330, 850, 2400))
    return parts + silence(0.05)


def make_mom_ugh(rng):
    parts = vowel(rng, 0.38, 210, 160, (700, 1250, 2600), (650, 1100, 2500), breath=0.2)
    parts += silence(0.05) + cough(rng, 0.2, 0.95) + silence(0.05) + cough(rng, 0.16, 1.05) + silence(0.04)
    parts += vowel(rng, 0.5, 280, 200, (320, 2350, 3000), (340, 820, 2350))
    return parts + silence(0.05)


# Each cue: (folder, cue name, [(wave name, maker, seed)], pitch min, pitch max, volume min, volume max, falloff).
# Footstep cues leave attenuation to the game code (falloff 0), which adds occlusion through walls and floors.
CUES = [
    ("Crying", "SC_BabyCry", [
        ("S_BabyCry_Wail", make_cry_wail, 11),
        ("S_BabyCry_Sob", make_cry_sob, 12),
        ("S_BabyCry_Hiccup", make_cry_hiccup, 13),
    ], 0.92, 1.08, 0.9, 1.0, 2800.0),
    ("Mom", "SC_MomEw", [
        ("S_MomEw_Cough", make_mom_ew, 31),
        ("S_MomEw_Ugh", make_mom_ugh, 32),
    ], 0.96, 1.04, 0.95, 1.0, 2000.0),
]
for weight, heavy, base_seed in (("Kid", False, 100), ("Mom", True, 200)):
    for surface_index, surface in enumerate(("Wood", "Carpet", "Tile", "Stairs")):
        seed = base_seed + surface_index * 10
        waves = [(f"S_Step_{weight}_{surface}_{n + 1}", step_maker(surface, heavy), seed + n) for n in range(4)]
        CUES.append(("Footsteps", f"SC_Step_{weight}_{surface}", waves, 0.94, 1.06, 0.9, 1.0, 0.0))


def render_all(directory, only=None):
    written = []
    for folder, cue_name, entries, *settings in CUES:
        if only and folder not in only:
            continue
        paths = []
        for name, maker, seed in entries:
            path = directory / folder / f"{name}.wav"
            samples = maker(random.Random(seed))
            # Footsteps start on a sharp transient, so keep their fade-in under a millisecond.
            write_wav(path, finish(samples, fade_in=0.0006) if folder == "Footsteps" else finish(samples))
            paths.append((name, path))
            print(f"Wrote {path}")
        written.append((folder, cue_name, paths, settings))
    return written


def import_into_unreal(written):
    import unreal as ue

    assets = ue.EditorAssetLibrary
    tools = ue.AssetToolsHelpers.get_asset_tools()
    sfx_class = assets.load_asset(SFX_CLASS)
    for folder, cue_name, entries, (pitch_min, pitch_max, vol_min, vol_max, falloff) in written:
        destination = f"{ROOT}/{folder}"
        tasks = []
        for name, path in entries:
            task = ue.AssetImportTask()
            task.filename = str(path)
            task.destination_path = destination
            task.destination_name = name
            task.automated = True
            task.replace_existing = True
            task.save = True
            tasks.append(task)
        tools.import_asset_tasks(tasks)

        waves = []
        for name, _ in entries:
            wave_asset = assets.load_asset(f"{destination}/{name}")
            if not wave_asset:
                raise RuntimeError(f"Could not import {destination}/{name}")
            waves.append(wave_asset)

        cue_path = f"{destination}/{cue_name}"
        if assets.does_asset_exist(cue_path):
            assets.delete_asset(cue_path)
        cue = tools.create_asset(cue_name, destination, ue.SoundCue, ue.SoundCueFactoryNew())
        if not cue:
            raise RuntimeError(f"Could not create {cue_path}")
        if not ue.HouseEditorTools.build_random_sound_cue(cue, waves, pitch_min, pitch_max, vol_min, vol_max, falloff):
            raise RuntimeError(f"Could not build {cue_path}")
        if sfx_class:
            cue.set_editor_property("sound_class_object", sfx_class)
        assets.save_loaded_asset(cue)
        ue.log_warning(f"Built {cue_path} from {len(waves)} waves")


def main():
    only = None
    if "--only" in sys.argv:
        only = set(sys.argv[sys.argv.index("--only") + 1].split(","))
    if "--wav-only" in sys.argv:
        out = Path("Saved/HouseGenerator/ComedyAudio")
        render_all(out.resolve(), only)
        return
    import unreal as ue
    scratch = Path(ue.Paths.project_saved_dir()).resolve() / "HouseGenerator" / "ComedyAudio"
    import_into_unreal(render_all(scratch, only))


main()
