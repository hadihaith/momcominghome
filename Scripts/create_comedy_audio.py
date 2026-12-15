"""Synthesizes and imports the baby crying, fart and Mom "ew!" cough sounds.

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
# Farts: lip-buzz pulse trains with jitter, flutter and noise
# ---------------------------------------------------------------------------

def buzz(rng, duration, f0_curve, amp_curve, rasp=0.3, brightness=1400, flutter_rate=0.0, flutter_depth=0.0,
         wetness=0.0):
    count = int(duration * SAMPLE_RATE)
    tone = OnePole(brightness)
    body = Resonator(140)
    phase = 0.0
    flutter_phase = 0.0
    wet_until = -1
    wet_freq = 0.0
    out = []
    for i in range(count):
        t = i / count
        f0 = f0_curve(t) * (1 + rng.uniform(-0.06, 0.06) * rasp)
        phase += f0 / SAMPLE_RATE
        if phase >= 1.0:
            phase -= 1.0
        # Asymmetric pulse: a short burst of air then a closed phase.
        duty = 0.38
        pulse = math.sin(math.pi * phase / duty) if phase < duty else -0.12
        pulse += rng.uniform(-1, 1) * rasp * (0.5 if phase < duty else 0.15)
        flutter = 1.0
        if flutter_rate > 0:
            flutter_phase += 2 * math.pi * flutter_rate / SAMPLE_RATE
            flutter = 1 - flutter_depth * (0.5 + 0.5 * math.sin(flutter_phase))
        sample = tone.process(pulse)
        sample = sample * 0.75 + body.process(sample, f0 * 2.2) * 6.0
        if wetness > 0:
            if i > wet_until and rng.random() < wetness / SAMPLE_RATE * 40:
                wet_until = i + int(rng.uniform(0.008, 0.02) * SAMPLE_RATE)
                wet_freq = rng.uniform(350, 900)
            if i <= wet_until:
                sample += math.sin(2 * math.pi * wet_freq * i / SAMPLE_RATE) * 0.35
        out.append(sample * amp_curve(t) * flutter)
    return out


def env(attack, release, sustain=1.0):
    def curve(t):
        return smoothstep(t / attack) * (1 - smoothstep((t - (1 - release)) / release)) * sustain
    return curve


def make_fart_squeaker(rng):
    return buzz(rng, 0.55, lambda t: lerp(320, 480, smoothstep(t)) + 20 * math.sin(t * 40), env(0.05, 0.25),
                rasp=0.15, brightness=2600) + silence(0.05)


def make_fart_classic(rng):
    return buzz(rng, 0.95, lambda t: lerp(105, 68, t) * (1 + 0.08 * math.sin(t * 22)), env(0.03, 0.35),
                rasp=0.55, brightness=1300) + silence(0.05)


def make_fart_bubbly(rng):
    parts = []
    for index in range(6):
        length = rng.uniform(0.07, 0.13)
        base = rng.uniform(70, 110)
        parts += buzz(rng, length, lambda t, b=base: b * (1 - 0.2 * t), env(0.15, 0.4), rasp=0.35,
                      brightness=1100, wetness=1.5)
        parts += silence(rng.uniform(0.02, 0.06) if index < 5 else 0.05)
    return parts


def make_fart_tuba(rng):
    return buzz(rng, 0.75, lambda t: 118 * (1 - 0.12 * smoothstep(t)) * (1 + 0.012 * math.sin(t * 45)),
                env(0.08, 0.3), rasp=0.06, brightness=900) + silence(0.05)


def make_fart_flutter(rng):
    return buzz(rng, 1.15, lambda t: lerp(130, 85, t), env(0.04, 0.3), rasp=0.4, brightness=1500,
                flutter_rate=17, flutter_depth=0.85) + silence(0.05)


def make_fart_sneaky(rng):
    count = int(1.25 * SAMPLE_RATE)
    hiss = OnePole(900)
    hiss_body = Resonator(300)
    out = []
    for i in range(count):
        t = i / count
        noise = hiss.process(rng.uniform(-1, 1))
        rumble = math.sin(2 * math.pi * 55 * i / SAMPLE_RATE) * 0.25
        envelope = smoothstep(t / 0.2) * (1 - smoothstep((t - 0.75) / 0.25))
        out.append((hiss_body.process(noise, 420) * 3.0 + noise * 0.7 + rumble * noise * 2) * envelope * 0.6)
    squeak = buzz(rng, 0.18, lambda t: lerp(260, 380, t), env(0.1, 0.4), rasp=0.1, brightness=2400)
    # Overlap the little squeak onto the end of the hiss for the punchline.
    start = len(out) - int(0.12 * SAMPLE_RATE)
    for index, value in enumerate(squeak):
        if start + index < len(out):
            out[start + index] += value * 0.9
        else:
            out.append(value * 0.9)
    return out + silence(0.05)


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


SOUNDS = {
    "Crying": [
        ("S_BabyCry_Wail", make_cry_wail, 11),
        ("S_BabyCry_Sob", make_cry_sob, 12),
        ("S_BabyCry_Hiccup", make_cry_hiccup, 13),
    ],
    "Farts": [
        ("S_Fart_Squeaker", make_fart_squeaker, 21),
        ("S_Fart_ClassicRip", make_fart_classic, 22),
        ("S_Fart_Bubbly", make_fart_bubbly, 23),
        ("S_Fart_TubaToot", make_fart_tuba, 24),
        ("S_Fart_Flutter", make_fart_flutter, 25),
        ("S_Fart_Sneaky", make_fart_sneaky, 26),
    ],
    "Mom": [
        ("S_MomEw_Cough", make_mom_ew, 31),
        ("S_MomEw_Ugh", make_mom_ugh, 32),
    ],
}

# Folder -> (cue name, pitch min, pitch max, volume min, volume max, falloff distance)
CUES = {
    "Crying": ("SC_BabyCry", 0.92, 1.08, 0.9, 1.0, 2800.0),
    "Farts": ("SC_Fart", 0.90, 1.12, 0.95, 1.0, 2200.0),
    "Mom": ("SC_MomEw", 0.96, 1.04, 0.95, 1.0, 2000.0),
}


def render_all(directory):
    written = {}
    for folder, entries in SOUNDS.items():
        for name, maker, seed in entries:
            path = directory / folder / f"{name}.wav"
            write_wav(path, finish(maker(random.Random(seed))))
            written.setdefault(folder, []).append((name, path))
            print(f"Wrote {path}")
    return written


def import_into_unreal(written):
    import unreal as ue

    assets = ue.EditorAssetLibrary
    tools = ue.AssetToolsHelpers.get_asset_tools()
    for folder, entries in written.items():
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

        cue_name, pitch_min, pitch_max, vol_min, vol_max, falloff = CUES[folder]
        cue_path = f"{destination}/{cue_name}"
        if assets.does_asset_exist(cue_path):
            assets.delete_asset(cue_path)
        cue = tools.create_asset(cue_name, destination, ue.SoundCue, ue.SoundCueFactoryNew())
        if not cue:
            raise RuntimeError(f"Could not create {cue_path}")
        if not ue.HouseEditorTools.build_random_sound_cue(cue, waves, pitch_min, pitch_max, vol_min, vol_max, falloff):
            raise RuntimeError(f"Could not build {cue_path}")
        assets.save_loaded_asset(cue)
        print(f"Built {cue_path} from {len(waves)} waves")


def main():
    if "--wav-only" in sys.argv:
        out = Path(sys.argv[sys.argv.index("--wav-only") + 1]) if len(sys.argv) > sys.argv.index("--wav-only") + 1 \
            else Path("Saved/HouseGenerator/ComedyAudio")
        render_all(out.resolve())
        return
    import unreal as ue
    scratch = Path(ue.Paths.project_saved_dir()).resolve() / "HouseGenerator" / "ComedyAudio"
    import_into_unreal(render_all(scratch))


main()
