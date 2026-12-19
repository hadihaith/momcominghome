"""Synthesizes and imports the baby crying, Mom's voice, footstep and house mischief sounds.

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
MUSIC_CLASS = "/Game/House/Audio/Mix/SCL_HouseMusic"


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
    """Adds (samples, gain, offset in seconds) layers, as long as the last one to finish."""
    starts = [int(offset * SAMPLE_RATE) for _, _, offset in layers]
    out = [0.0] * max(start + len(layer) for start, (layer, _, _) in zip(starts, layers))
    for start, (layer, gain, _) in zip(starts, layers):
        for i, value in enumerate(layer, start):
            out[i] += value * gain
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


# ---------------------------------------------------------------------------
# House mischief: Mom's "OWWW!" and grumbling, squeaky toys, spilled Lego
# ---------------------------------------------------------------------------

def curve(points, t):
    """Piecewise-linear lookup through (time, value) points; values may be tuples."""
    for (t0, v0), (t1, v1) in zip(points, points[1:]):
        if t <= t1:
            u = smoothstep((t - t0) / max(1e-6, t1 - t0))
            return tuple(lerp(a, b, u) for a, b in zip(v0, v1)) if isinstance(v0, tuple) else lerp(v0, v1, u)
    return points[-1][1]


MOM_AH, MOM_OH, MOM_OO, MOM_MM = (880, 1280, 2850), (560, 920, 2650), (380, 840, 2600), (280, 1050, 2200)


def voice(rng, duration, pitch, formants, breath=0.06, rasp=0.0, vibrato=0.02, attack=0.03, release=0.25):
    """Mom's voice: a glottal source through three moving formants."""
    count = int(duration * SAMPLE_RATE)
    filters = [Resonator(110), Resonator(150), Resonator(260)]
    air = OnePole(5200)
    phase = sub = 0.0
    out = []
    for i in range(count):
        t = i / count
        f0 = curve(pitch, t) * (1 + vibrato * math.sin(2 * math.pi * 6.2 * i / SAMPLE_RATE) + rng.uniform(-0.01, 0.01))
        phase = (phase + f0 / SAMPLE_RATE) % 1.0
        sub = (sub + 0.5 * f0 / SAMPLE_RATE) % 1.0
        noise = air.process(rng.uniform(-1, 1))
        # A shout tears a little: noise gated by the glottis and a hint of the octave below.
        source = glottal(phase) - 0.33 + noise * breath + rasp * (noise * glottal(phase) * 0.8 + 0.3 * (glottal(sub) - 0.33))
        centres = curve(formants, t)
        y = sum(f.process(source, c) * g for f, c, g in zip(filters, centres, (1.0, 0.75, 0.4)))
        envelope = smoothstep(t * duration / attack) * (1 - smoothstep((t - 1 + release) / release))
        out.append(math.tanh(y * (1.0 + 2.0 * rasp) * 2.2) * envelope)
    return out


def make_oww_long(rng):
    return voice(rng, 1.35, [(0, 340), (0.16, 620), (0.45, 560), (1, 300)],
                 [(0, MOM_AH), (0.42, MOM_AH), (0.72, MOM_OH), (1, MOM_OO)], rasp=0.55, vibrato=0.035) + silence(0.05)


def make_oww_triple(rng):
    parts = []
    for peak, length in ((520, 0.24), (580, 0.24), (660, 0.95)):
        parts += voice(rng, length, [(0, peak * 0.75), (0.25, peak), (1, peak * 0.6)],
                       [(0, MOM_AH), (0.5, MOM_AH), (1, MOM_OO)], rasp=0.5, vibrato=0.03)
        parts += silence(0.07)
    return parts


def make_oww_yelp(rng):
    parts = voice(rng, 0.2, [(0, 420), (1, 900)], [(0, MOM_OH), (1, MOM_AH)], rasp=0.3, release=0.12)
    parts += voice(rng, 1.15, [(0, 880), (0.2, 640), (1, 280)], [(0, MOM_AH), (0.55, MOM_AH), (1, MOM_OO)], rasp=0.6, vibrato=0.05)
    return parts + silence(0.05)


def make_mutter(rng):
    """Cross grumbling with no real words in it, ending in a huff through the nose."""
    parts = []
    vowels = [MOM_MM, MOM_OH, MOM_AH, MOM_OO]
    for index in range(rng.randint(6, 8)):
        a, b = rng.choice(vowels), rng.choice(vowels)
        f0 = rng.uniform(165, 235) * (1.16 if index % 3 == 0 else 1.0)
        parts += voice(rng, rng.uniform(0.09, 0.17), [(0, f0), (1, f0 * rng.uniform(0.82, 1.05))], [(0, a), (1, b)],
                       breath=0.12, attack=0.018, release=0.3)
        parts += silence(rng.uniform(0.008, 0.035))
    huff = decay_noise(rng, 0.34, 0.1, 400, 2600)
    return parts + voice(rng, 0.2, [(0, 240), (1, 170)], [(0, MOM_MM), (1, MOM_MM)]) + [v * 1.6 for v in huff]


def reed(rng, duration, pitch, bright=0.5, noise=0.05, attack=0.006, release=0.2):
    """The little plastic reed in a squeaky toy: buzzy, nasal and pitched by how hard it is squeezed."""
    count = int(duration * SAMPLE_RATE)
    nasal, shell = Resonator(500), Resonator(700)
    phase = 0.0
    out = []
    for i in range(count):
        t = i / count
        f0 = curve(pitch, t) * (1 + rng.uniform(-0.006, 0.006))
        phase = (phase + f0 / SAMPLE_RATE) % 1.0
        buzz = math.sin(2 * math.pi * phase) + bright * math.sin(4 * math.pi * phase) + bright * 0.6 * math.sin(6 * math.pi * phase)
        x = math.tanh(buzz * 1.6) + rng.uniform(-1, 1) * noise
        y = x * 0.45 + nasal.process(x, 1900) * 0.8 + shell.process(x, 3300) * 0.6
        out.append(y * smoothstep(t * duration / attack) * (1 - smoothstep((t - 1 + release) / release)))
    return out


def make_squeak(rng):
    top = rng.uniform(1450, 1750)
    squeeze = reed(rng, 0.19, [(0, top * 0.5), (0.35, top), (0.75, top * 1.06), (1, top * 0.8)])
    suck = reed(rng, 0.17, [(0, top * 0.72), (0.5, top * 0.85), (1, top * 0.45)], bright=0.3, noise=0.14)
    return squeeze + silence(0.035) + [v * 0.5 for v in suck] + silence(0.03)


def make_whoopee(rng):
    """Flapping rubber lips, then the air runs out in a squeak."""
    duration = rng.uniform(0.75, 0.95)
    count = int(duration * SAMPLE_RATE)
    low, mid = Resonator(130), Resonator(300)
    phase = 0.0
    flap = 1.0
    out = []
    for i in range(count):
        t = i / count
        phase += curve([(0, 78), (0.2, 132), (0.55, 92), (1, 190)], t) * (1 + rng.uniform(-0.05, 0.05)) / SAMPLE_RATE
        if phase >= 1.0:
            phase -= 1.0
            flap = rng.uniform(0.55, 1.0)
        pulse = flap * max(0.0, 1 - phase * 3.2) - 0.16
        x = pulse + rng.uniform(-1, 1) * 0.12 * max(0.0, 1 - phase * 2)
        y = low.process(x, 240) * 1.3 + mid.process(x, 720) * 0.9 + x * 0.35
        out.append(y * smoothstep(t / 0.03) * (1 - 0.5 * smoothstep((t - 0.8) / 0.2)))
    tail = reed(rng, 0.3, [(0, 520), (0.6, 980), (1, 1350)], bright=0.4, noise=0.2, release=0.35)
    return mix((out, 1.0, 0.0), (tail, 0.28, duration - 0.04)) + silence(0.04)


def make_lego_spill(rng):
    """Dozens of hollow plastic bricks clattering out, thinning to a few last bounces."""
    layers = [(decay_noise(rng, 0.5, 0.16, 900, 6000), 0.18, 0.0)]
    for index in range(85):
        when = min(1.25, rng.expovariate(3.4))
        size = rng.uniform(0.75, 1.35)
        hit = decay_noise(rng, 0.045, 0.004, 700, 14000)
        click = resonate(hit, [(1650 * size, 130, 1.0), (2900 * size, 200, 0.8), (4700 * size, 320, 0.5)])
        layers.append((click, rng.uniform(0.35, 1.0) * (1 - 0.5 * when), when))
    return mix(*layers) + silence(0.05)


# ---------------------------------------------------------------------------
# Appliance loops: seamless, so each plays for as long as the appliance runs
# ---------------------------------------------------------------------------

def make_loop(samples, seconds, peak=0.8):
    """Crossfades the overhang past `seconds` into the start, so the loop point is silent."""
    length = int(seconds * SAMPLE_RATE)
    overhang = len(samples) - length
    out = samples[:length]
    for i in range(overhang):
        u = i / overhang
        out[i] = samples[i] * math.sqrt(u) + samples[length + i] * math.sqrt(1 - u)
    # Compressed to one loudness: these have to turn Mom's head from the other end of the house.
    mean = sum(out) / length
    level = math.sqrt(sum((v - mean) ** 2 for v in out) / length) or 1.0
    return [peak * math.tanh((v - mean) * 0.42 / level) for v in out]


def saw(phase):
    return 2.0 * (phase % 1.0) - 1.0


NOTE = {name: 440.0 * 2 ** ((index - 9) / 12) for index, name in enumerate(
    ("C4", "C#4", "D4", "D#4", "E4", "F4", "F#4", "G4", "G#4", "A4", "A#4", "B4",
     "C5", "C#5", "D5", "D#5", "E5", "F5", "F#5", "G5", "G#5", "A5", "A#5", "B5", "C6"))}


def pluck(frequency, duration, wave_shape, decay):
    """One note of a tune. Returned as samples for `mix`."""
    count = int(duration * SAMPLE_RATE)
    return [wave_shape(frequency * i / SAMPLE_RATE) * math.exp(-i / (decay * SAMPLE_RATE)) * min(1.0, i / 90)
            * min(1.0, (count - i) / 200) for i in range(count)]


def square(p):
    return 0.6 if p % 1.0 < 0.5 else -0.6


def bell(p):
    return math.sin(2 * math.pi * p) + 0.4 * math.sin(2 * math.pi * 4.0 * p)


def boing(duration=0.5):
    return [math.sin(2 * math.pi * (190 * t + 1.6 * math.sin(2 * math.pi * 17 * t))) * math.exp(-t * 6)
            for t in (i / SAMPLE_RATE for i in range(int(duration * SAMPLE_RATE)))]


def slide_whistle(duration, start, end):
    phase = 0.0
    out = []
    count = int(duration * SAMPLE_RATE)
    for i in range(count):
        t = i / count
        phase += lerp(start, end, t * t) * (1 + 0.012 * math.sin(2 * math.pi * 7 * t)) / SAMPLE_RATE
        out.append(math.sin(2 * math.pi * phase) * math.sin(math.pi * min(1.0, t * 1.2 + 0.05)) ** 0.5)
    return out


def speaker(samples, low, high, drive=1.5):
    """A cheap little speaker: band-limited and slightly overdriven."""
    top, bottom = OnePole(high), OnePole(low)
    out = []
    for x in samples:
        x = top.process(x)
        out.append(math.tanh((x - bottom.process(x)) * drive))
    return out


def make_loop_tv(rng):
    """A cartoon chase: scampering xylophone, tuba, slide whistle, boings and a crash."""
    beat = 60 / 188
    seconds = 16 * beat
    tune = ["E5", "G5", "C6", "G5", "E5", "G5", "B5", "G5", "D5", "F5", "B5", "F5", "D5", "F5", "A5", "F5",
            "C5", "E5", "G5", "E5", "C#5", "E5", "A5", "E5", "D5", "F5", "A5", "F5", "G5", "B5", "D5", "G4"]
    layers = [([0.0] * int((seconds + 0.2) * SAMPLE_RATE), 1.0, 0.0)]
    for index, name in enumerate(tune):
        layers.append((pluck(NOTE[name], 0.2, bell, 0.07), 0.5, index * beat / 2))
    for index, name in enumerate(("C4", "G4", "C4", "G4", "G4", "D4", "G4", "D4", "C4", "G4", "A4", "E4", "D4", "A4", "G4", "B4")):
        layers.append((pluck(NOTE[name] / 4, 0.22, square, 0.12), 0.6, index * beat))
        layers.append((decay_noise(rng, 0.05, 0.012, 3000, 12000), 0.5, (index + 0.5) * beat))
    layers.append((slide_whistle(0.62, 500, 1900), 0.5, 4 * beat))
    layers.append((slide_whistle(0.7, 1800, 420), 0.5, 11 * beat))
    layers.append((boing(), 0.9, 7 * beat))
    layers.append((boing(0.4), 0.7, 14 * beat))
    layers.append((decay_noise(rng, 0.7, 0.2, 500, 9000), 0.7, 13.2 * beat))
    return make_loop(speaker(mix(*layers)[:int((seconds + 0.2) * SAMPLE_RATE)], 220, 5200, 1.8), seconds)


def make_loop_radio(rng):
    """An oom-pah polka on a wheezy accordion."""
    beat = 60 / 168
    seconds = 16 * beat
    def accordion(p):
        return 0.5 * saw(p) + 0.35 * saw(p * 1.006) + 0.3 * saw(p * 2.003)
    tune = [("C5", 1), ("E5", 1), ("G5", 1), ("E5", 1), ("A5", 0.5), ("G5", 0.5), ("F5", 0.5), ("E5", 0.5), ("D5", 2),
            ("B4", 1), ("D5", 1), ("G5", 1), ("F5", 1), ("E5", 0.5), ("F5", 0.5), ("D5", 0.5), ("B4", 0.5), ("C5", 2)]
    layers = [([0.0] * int((seconds + 0.2) * SAMPLE_RATE), 1.0, 0.0)]
    at = 0.0
    for name, length in tune:
        layers.append((pluck(NOTE[name], length * beat * 0.92, accordion, 0.5), 0.45, at * beat))
        at += length
    for index, (low, chord) in enumerate((("C4", ("E4", "G4")), ("G4", ("E4", "C5")), ("F4", ("A4", "C5")), ("D4", ("F4", "B4")),
                                          ("G4", ("B4", "D5")), ("D4", ("F4", "B4")), ("C4", ("E4", "G4")), ("C4", ("E4", "G4")))):
        layers.append((pluck(NOTE[low] / 4, beat * 0.8, square, 0.2), 0.75, index * 2 * beat))
        for note in chord:
            layers.append((pluck(NOTE[note], beat * 0.45, accordion, 0.12), 0.3, (index * 2 + 1) * beat))
        layers.append((decay_noise(rng, 0.08, 0.02, 1500, 9000), 0.5, (index * 2 + 1) * beat))
    return make_loop(speaker(mix(*layers)[:int((seconds + 0.2) * SAMPLE_RATE)], 160, 4200, 1.6), seconds)


def machine(rng, seconds, motor, wobble_hz, wobble, whine, noise_band, noise_gain, whine_gain, grit):
    """An electric motor: buzzing commutator, gear whine and rushing air, all wobbling together."""
    extra = 0.25
    hiss, body = Resonator(noise_band[1]), Resonator(140)
    phase = whine_phase = 0.0
    out = []
    for i in range(int((seconds + extra) * SAMPLE_RATE)):
        t = i / SAMPLE_RATE
        speed = 1 + wobble * math.sin(2 * math.pi * wobble_hz * t)
        phase += motor * speed / SAMPLE_RATE
        whine_phase += whine * speed / SAMPLE_RATE
        noise = rng.uniform(-1, 1)
        x = saw(phase) * 0.5 + 0.35 * saw(phase * 2.01) + grit * noise * max(0.0, math.sin(2 * math.pi * phase))
        y = body.process(x, motor * 4.2) * 1.2 + x * 0.35
        y += hiss.process(noise, noise_band[0]) * noise_gain * speed
        y += whine_gain * (math.sin(2 * math.pi * whine_phase) + 0.5 * math.sin(4 * math.pi * whine_phase))
        out.append(math.tanh(y * 1.4))
    return out


def make_loop_blender(rng):
    """Full speed with ice cubes rattling round in it."""
    seconds = 2.4
    motor = machine(rng, seconds, 196, 2.5, 0.05, 2350, (3200, 2400), 1.5, 0.16, 0.7)
    layers = [(motor, 1.0, 0.0)]
    for index in range(26):
        size = rng.uniform(0.7, 1.4)
        chunk = resonate(decay_noise(rng, 0.06, 0.008, 300, 9000), [(820 * size, 90, 1.2), (2100 * size, 160, 0.8)])
        layers.append((chunk, rng.uniform(0.8, 1.8), rng.uniform(0.0, seconds)))
    return make_loop(mix(*layers)[:len(motor)], seconds)


def make_loop_vacuum(rng):
    """Suction howl, with a sock flapping in the hose."""
    seconds = 3.0
    motor = machine(rng, seconds, 104, 1.0, 0.07, 1180, (1500, 1700), 2.6, 0.2, 0.35)
    layers = [(motor, 1.0, 0.0)]
    at = 1.1
    while at < 2.2:
        layers.append((resonate(decay_noise(rng, 0.09, 0.02, 40, 900), [(150, 60, 2.2), (420, 120, 1.0)]), 1.3, at))
        at += rng.uniform(0.055, 0.085)
    layers.append((slide_whistle(0.8, 900, 1500), 0.3, 1.6))
    return make_loop(mix(*layers)[:len(motor)], seconds)


def make_loop_faucet(rng):
    """Water hammering into the basin, gurgling, with a pipe that squeals."""
    seconds = 3.2
    count = int((seconds + 0.25) * SAMPLE_RATE)
    rush, splash, drum = Resonator(2600), Resonator(4200), Resonator(240)
    water = []
    for i in range(count):
        t = i / SAMPLE_RATE
        noise = rng.uniform(-1, 1)
        surge = 0.85 + 0.15 * math.sin(2 * math.pi * 1.25 * t) * math.sin(2 * math.pi * 5 * t)
        water.append((rush.process(noise, 2600) * 2.2 + splash.process(noise, 6200) * 1.8 + drum.process(noise, 380) * 1.6) * surge)
    layers = [(water, 1.0, 0.0)]
    for index in range(60):
        base = rng.uniform(320, 900)
        length = rng.uniform(0.03, 0.09)
        bubble = [math.sin(2 * math.pi * base * (u + 0.35 * u * u / length)) * math.sin(math.pi * u / length)
                  for u in (i / SAMPLE_RATE for i in range(int(length * SAMPLE_RATE)))]
        layers.append((bubble, rng.uniform(0.2, 0.6), rng.uniform(0.0, seconds)))
    squeal = reed(rng, 0.7, [(0, 620), (0.4, 1020), (0.7, 940), (1, 1250)], bright=0.25, noise=0.1, attack=0.1, release=0.3)
    layers.append((squeal, 0.32, 1.7))
    return make_loop(mix(*layers)[:count], seconds)


# ---------------------------------------------------------------------------
# Chaos events and Bedtime Overdrive
# ---------------------------------------------------------------------------

def brass(p):
    """A cheerful, slightly rude trumpet."""
    return 0.45 * saw(p) + 0.3 * saw(p * 1.004) + 0.25 * square(p * 2)


def note(name, octave=0):
    return NOTE[name] * 2 ** octave


def held(frequency, duration, shape, vibrato=0.0, attack=0.015, release=0.06):
    count = int(duration * SAMPLE_RATE)
    phase = 0.0
    out = []
    for i in range(count):
        t = i / SAMPLE_RATE
        phase += frequency * (1 + vibrato * math.sin(2 * math.pi * 6 * t)) / SAMPLE_RATE
        out.append(shape(phase) * min(1.0, t / attack) * min(1.0, (duration - t) / release))
    return out


def make_chaos_sting(rng):
    """Ta-ta-ta-DAAA, with a cymbal and a boing for luck."""
    layers = []
    at = 0.0
    for name, length in (("G4", 0.1), ("G4", 0.1), ("G4", 0.1), ("C5", 0.7)):
        for other, gain in ((name, 1.0), ({"G4": "D4", "C5": "E4"}[name], 0.6), ({"G4": "B4", "C5": "G4"}[name], 0.6)):
            layers.append((held(note(other), length * 0.92, brass, 0.012 if length > 0.5 else 0.0), gain, at))
        at += length
    layers.append((decay_noise(rng, 0.9, 0.3, 2500, 12000), 0.6, 0.3))
    layers.append((decay_noise(rng, 0.25, 0.05, 40, 300), 1.6, 0.3))
    layers.append((boing(0.6), 0.8, 0.62))
    return speaker(mix(*layers), 120, 7000, 1.3)


def make_overdrive(rng):
    """A bedtime alarm clock goes off, a siren climbs and the drums kick in."""
    layers = []
    for hit in range(14):
        layers.append((pluck(2093 if hit % 2 else 2489, 0.09, bell, 0.03), 0.55, hit * 0.055))
    siren = []
    phase = 0.0
    for i in range(int(1.3 * SAMPLE_RATE)):
        t = i / SAMPLE_RATE
        phase += lerp(300, 980, smoothstep(t / 1.2)) * (1 + 0.03 * math.sin(2 * math.pi * 9 * t)) / SAMPLE_RATE
        siren.append(brass(phase) * smoothstep(t / 0.3) * (1 - smoothstep((t - 1.15) / 0.15)))
    layers.append((siren, 0.55, 0.35))
    for at in (0.7, 0.95, 1.1, 1.22):
        layers.append((decay_noise(rng, 0.2, 0.05, 50, 900), 1.1, at))
    layers.append((decay_noise(rng, 0.9, 0.25, 30, 220), 2.6, 1.55))
    layers.append((decay_noise(rng, 1.0, 0.35, 2000, 12000), 0.8, 1.55))
    for name in ("C4", "G4", "C5", "D#5"):
        layers.append((held(note(name), 0.7, brass, 0.015, release=0.35), 0.6, 1.55))
    return speaker(mix(*layers), 60, 8000, 1.3)


def make_power(rng, down):
    """Every appliance in the house winding down, or humming back to life."""
    duration = 1.25 if down else 0.85
    phase = 0.0
    hum = []
    for i in range(int(duration * SAMPLE_RATE)):
        t = i / (duration * SAMPLE_RATE)
        phase += (lerp(420, 24, t ** 0.6) if down else lerp(40, 360, t * t)) / SAMPLE_RATE
        hum.append((0.5 * saw(phase) + 0.5 * saw(phase * 1.507)) * (1 - t if down else smoothstep(t / 0.3)) * min(1.0, (1 - t) / 0.12))
    clunk = resonate(decay_noise(rng, 0.2, 0.02, 60, 2500), [(140, 60, 2.0), (610, 120, 1.0)])
    zaps = [(decay_noise(rng, 0.05, 0.012, 2500, 14000), 0.6, t) for t in ((0.0, 0.07, 0.19) if down else (0.5, 0.56))]
    return speaker(mix((hum, 0.7, 0.0), (clunk, 1.6, 0.02 if down else 0.6), *zaps), 40, 6000, 1.3)


def make_flashlight(rng):
    click = resonate(decay_noise(rng, 0.05, 0.003, 900, 14000), [(2300, 240, 1.0), (4100, 400, 0.7)])
    return mix((click, 0.8, 0.0), (click, 1.0, 0.055)) + silence(0.03)


def make_sonar(rng):
    """One submarine ping with three echoes."""
    ping = [math.sin(2 * math.pi * 1180 * t) * math.exp(-t * 5.5) * min(1.0, t / 0.004) for t in (i / SAMPLE_RATE for i in range(int(0.9 * SAMPLE_RATE)))]
    return mix((ping, 1.0, 0.0), (ping, 0.4, 0.36), (ping, 0.18, 0.72), (ping, 0.08, 1.08))


def child(formants, size=1.28):
    """Mom's vowels on a shorter vocal tract."""
    return tuple(f * size for f in formants)


def make_phone_prank(rng):
    """"Beep beep! Buh-bye!" in a silly voice, then the line goes dead."""
    ee, buh, eye = child((310, 2100, 2900)), child(MOM_OH), child(MOM_AH)
    parts = []
    for _ in range(2):
        parts += voice(rng, 0.15, [(0, 640), (0.3, 860), (1, 820)], [(0, ee), (1, ee)], breath=0.04, attack=0.008, release=0.2) + silence(0.05)
    parts += silence(0.04) + voice(rng, 0.11, [(0, 560), (1, 500)], [(0, buh), (1, buh)], attack=0.008, release=0.3) + silence(0.015)
    parts += voice(rng, 0.42, [(0, 700), (0.35, 980), (1, 520)], [(0, eye), (0.45, eye), (1, ee)], vibrato=0.04, release=0.35)
    clunk = resonate(decay_noise(rng, 0.12, 0.01, 200, 5000), [(480, 90, 1.5), (1300, 160, 1.0)])
    tone = held(440, 0.5, lambda p: 0.5 * math.sin(2 * math.pi * p) + 0.5 * math.sin(2 * math.pi * p * 350 / 440))
    return parts + clunk + [v * 0.4 for v in tone]


def make_pinata(rng):
    """Whack, rip, party blower and a shower of sweets."""
    whack = resonate(decay_noise(rng, 0.2, 0.02, 60, 5000), [(190, 70, 2.0), (760, 150, 1.0)])
    layers = [(whack, 1.6, 0.0), (decay_noise(rng, 0.5, 0.12, 900, 12000), 1.0, 0.03)]
    layers.append((reed(rng, 0.85, [(0, 300), (0.15, 620), (0.8, 690), (1, 380)], bright=0.7, noise=0.1, release=0.15), 0.45, 0.12))
    for _ in range(40):
        size = rng.uniform(0.8, 1.6)
        tick = resonate(decay_noise(rng, 0.04, 0.004, 900, 12000), [(2100 * size, 170, 1.0), (3600 * size, 260, 0.6)])
        layers.append((tick, rng.uniform(0.3, 0.8), rng.uniform(0.25, 1.3)))
    for step, name in enumerate(("C5", "E5", "G5", "C6")):
        layers.append((pluck(note(name), 0.4, bell, 0.12), 0.45, 0.15 + step * 0.08))
    return mix(*layers) + silence(0.05)


def make_sugar_rush(rng):
    """Crunch, gulp, and off like a firework."""
    layers = [(decay_noise(rng, 0.07, 0.016, 700, 9000), 1.2, at) for at in (0.0, 0.1, 0.19)]
    for step in range(12):
        layers.append((pluck(523 * 2 ** (step / 6), 0.12, square, 0.05), 0.4, 0.28 + step * 0.04))
    layers.append((slide_whistle(0.55, 500, 2600), 0.5, 0.32))
    giggle = []
    for step in range(5):
        giggle += voice(rng, 0.075, [(0, 700 + step * 45), (1, 600 + step * 45)], [(0, child(MOM_AH)), (1, child(MOM_AH))], breath=0.2, attack=0.01, release=0.4) + silence(0.03)
    layers.append((giggle, 0.75, 0.72))
    return mix(*layers) + silence(0.04)


def make_loop_toybox(rng):
    """A wind-up music box that is slightly too pleased with itself."""
    beat = 60 / 152
    seconds = 24 * beat
    def box(p):
        return math.sin(2 * math.pi * p) + 0.5 * math.sin(2 * math.pi * 3.0 * p) + 0.25 * math.sin(2 * math.pi * 6.27 * p)
    tune = ["G5", "E5", "C5", "E5", "G5", "C6", "B5", "G5", "D5", "F5", "A5", "B5",
            "A5", "F5", "D5", "F5", "A5", "C6", "G5", "E5", "D5", "C5", "G5", "C6"]
    layers = [([0.0] * int((seconds + 0.25) * SAMPLE_RATE), 1.0, 0.0)]
    for index, name in enumerate(tune):
        layers.append((pluck(note(name), 0.8, box, 0.22), 0.6, index * beat + rng.uniform(0, 0.012)))
        if index % 3 == 0:
            layers.append((pluck(note(("C4", "G4", "B4", "D4", "F4", "C4", "G4", "C4")[index // 3]), 0.9, box, 0.35), 0.5, index * beat))
        else:
            layers.append((pluck(note(("E4", "B4", "D4", "F4", "A4", "E4", "B4", "E4")[index // 3]), 0.3, box, 0.1), 0.22, index * beat))
        # The clockwork.
        layers.append((decay_noise(rng, 0.03, 0.004, 3000, 12000), 0.3, (index + 0.5) * beat))
    return make_loop(mix(*layers)[:int((seconds + 0.25) * SAMPLE_RATE)], seconds)


def make_loop_chase(rng):
    """Cartoon pursuit: galloping bass, pizzicato, wood blocks and nervous strings."""
    beat = 60 / 160
    seconds = 16 * beat
    def pizz(p):
        return math.sin(2 * math.pi * p) + 0.5 * math.sin(4 * math.pi * p) + 0.3 * math.sin(6 * math.pi * p)
    layers = [([0.0] * int((seconds + 0.2) * SAMPLE_RATE), 1.0, 0.0)]
    roots = ["A4", "A4", "F4", "E4"]
    melody = ["A4", "C5", "E5", "C5", "A4", "C5", "E5", "A5", "G#5", "E5", "B4", "E5", "A5", "E5", "C5", "E5",
              "F5", "C5", "A4", "C5", "F5", "A5", "F5", "C5", "E5", "B4", "G#4", "B4", "E5", "G#5", "B5", "G#5"]
    for bar, root in enumerate(roots):
        for step in range(8):
            at = (bar * 4 + step * 0.5) * beat
            layers.append((pluck(note(root, -2) * (1.0 if step % 4 != 3 else 1.5), 0.2, square, 0.09), 1.0, at))
            layers.append((pluck(note(melody[bar * 8 + step]), 0.2, pizz, 0.07), 0.55, at))
        for step in range(4):
            at = (bar * 4 + step) * beat
            layers.append((decay_noise(rng, 0.16, 0.035, 40, 260), 1.8, at))
            layers.append((decay_noise(rng, 0.1, 0.03, 1400, 9000), 0.55, at + 0.5 * beat))
            for ghost in (0.25, 0.75):
                block = resonate(decay_noise(rng, 0.04, 0.003, 500, 8000), [(1250 if ghost < 0.5 else 930, 60, 1.0)])
                layers.append((block, 0.7, at + ghost * beat))
        for other in (0, 3, 7):
            layers.append((held(note(root) * 2 ** (other / 12), 4 * beat * 0.97, lambda p: 0.3 * saw(p) + 0.3 * saw(p * 1.007), 0.012, attack=0.2, release=0.2), 0.16, bar * 4 * beat))
    return make_loop(mix(*layers)[:int((seconds + 0.2) * SAMPLE_RATE)], seconds)


def make_loop_phone(rng):
    """An old bell telephone: ring-ring, pause. AHouseEventPhone shakes in time with it."""
    seconds = 2.0
    layers = [([0.0] * int(2.1 * SAMPLE_RATE), 1.0, 0.0)]
    for start in (0.0, 0.6):
        for strike in range(11):
            base = 1480 if strike % 2 else 1245
            ding = [(math.sin(2 * math.pi * base * t) + 0.6 * math.sin(2 * math.pi * base * 2.41 * t) + 0.3 * math.sin(2 * math.pi * base * 3.9 * t))
                    * math.exp(-t * 13) * min(1.0, t / 0.001) for t in (i / SAMPLE_RATE for i in range(int(0.3 * SAMPLE_RATE)))]
            layers.append((ding, 0.7, start + strike * 0.037))
    return make_loop(mix(*layers)[:int(2.1 * SAMPLE_RATE)], seconds)


# ---------------------------------------------------------------------------
# Slapstick: sugar, decoys and tumbling
# ---------------------------------------------------------------------------

def make_loop_giggle(rng):
    """A toddler who has had far too much sugar: bursts of "hee-hee-hee" with gulps of air between."""
    seconds = 2.4
    layers = [([0.0] * int((seconds + 0.2) * SAMPLE_RATE), 1.0, 0.0)]
    at = 0.0
    for burst, count in enumerate((6, 4, 7)):
        top = (760, 880, 820)[burst]
        for step in range(count):
            pitch = top * (1 + 0.05 * math.sin(step * 1.7)) * (1 - 0.022 * step)
            vowel = child((340, 2300, 3000)) if step % 2 else child((480, 1900, 2800))
            layers.append((voice(rng, 0.066, [(0, pitch * 1.12), (1, pitch * 0.86)], [(0, vowel), (1, vowel)], breath=0.22, attack=0.008, release=0.45), 1.0, at))
            at += 0.092
        gasp = resonate(decay_noise(rng, 0.13, 0.08, 900, 7000), [(1900, 500, 1.0), (3300, 800, 0.7)])
        layers.append((gasp[::-1], 0.35, at))
        at += 0.17
    return make_loop(mix(*layers)[:int((seconds + 0.2) * SAMPLE_RATE)], seconds)


def make_loop_pant(rng):
    """Heavy, flat-out panting with a little whine on the way out."""
    seconds = 1.8
    layers = [([0.0] * int((seconds + 0.15) * SAMPLE_RATE), 1.0, 0.0)]
    for breath in range(4):
        at = breath * seconds / 4
        count = int(0.19 * SAMPLE_RATE)
        inhale = [rng.uniform(-1, 1) * math.sin(math.pi * i / count) ** 1.4 for i in range(count)]
        exhale = [rng.uniform(-1, 1) * math.sin(math.pi * (i / count) ** 0.6) for i in range(count)]
        layers.append((resonate(inhale, [(1500, 420, 1.0), (2900, 700, 0.8)]), 0.6, at))
        layers.append((resonate(exhale, [(760, 260, 1.4), (1650, 420, 0.8)]), 0.9, at + 0.215))
        whine = voice(rng, 0.17, [(0, 520), (1, 400)], [(0, child(MOM_AH)), (1, child(MOM_OH))], breath=0.5, attack=0.03, release=0.5)
        layers.append((whine, 0.3, at + 0.225))
    return make_loop(mix(*layers)[:int((seconds + 0.15) * SAMPLE_RATE)], seconds)


def make_bamboozled(rng):
    """Pillow goes pop, a clown horn honks twice, and a rubber duck has the last word."""
    layers = [(decay_noise(rng, 0.3, 0.05, 60, 1400), 1.9, 0.0), (decay_noise(rng, 0.7, 0.22, 1200, 9000), 0.55, 0.02)]
    for at, length, pitch in ((0.16, 0.19, 233), (0.42, 0.46, 220)):
        honk = held(pitch, length, lambda p: 0.6 * square(p) + 0.4 * saw(p * 1.5), 0.02, attack=0.012, release=0.07)
        layers.append((resonate(honk, [(620, 160, 1.6), (1250, 240, 1.0), (2300, 400, 0.5)]), 1.0, at))
    for step, name in enumerate(("E5", "D#5", "D5", "C#5")):
        layers.append((pluck(note(name), 0.22, square, 0.09), 0.28, 0.95 + step * 0.12))
    layers.append((make_squeak(rng), 0.8, 1.48))
    return speaker(mix(*layers), 60, 8000, 1.25)


def make_tumble(rng):
    """Thump, boing, thump-thump, all the way down."""
    layers = [(slide_whistle(0.7, 1500, 420), 0.3, 0.03)]
    for at, size in ((0.0, 1.0), (0.24, 0.8), (0.43, 0.95), (0.6, 0.7), (0.75, 0.85), (0.93, 0.6), (1.1, 1.0)):
        thump = mix((decay_noise(rng, 0.14, 0.03, 45, 420), 1.6, 0.0), (resonate(decay_noise(rng, 0.1, 0.008, 150, 3000), [(210 / size, 60, 1.6), (540 / size, 110, 0.7)]), 0.9, 0.0))
        layers.append((thump, size, at * 1.0))
    layers.append((boing(0.45), 0.5, 0.24))
    layers.append((boing(0.5), 0.4, 0.75))
    return speaker(mix(*layers), 50, 7000, 1.2) + silence(0.04)


# ---------------------------------------------------------------------------
# Menus: wooden toys. Short, bright and soft enough to hear a hundred times
# ---------------------------------------------------------------------------

def bubble(duration, start, end, decay):
    """A round little pop: a sine swept between two pitches."""
    phase = 0.0
    out = []
    count = int(duration * SAMPLE_RATE)
    for i in range(count):
        t = i / count
        phase += start * (end / start) ** (t ** 0.7) / SAMPLE_RATE
        out.append(math.sin(2 * math.pi * phase) * math.exp(-i / (decay * SAMPLE_RATE)) * min(1.0, i / 40) * min(1.0, (count - i) / 160))
    return out


def wood_tap(rng, pitch):
    """A fingertip on a toy block."""
    return resonate(decay_noise(rng, 0.11, 0.0022, 250, 9000), [(pitch, 70, 1.0), (pitch * 2.71, 160, 0.4), (pitch * 5.1, 420, 0.12)])


def sine(p):
    return math.sin(2 * math.pi * p)


def make_ui_hover(rng):
    return mix((wood_tap(rng, rng.uniform(980, 1320)), 1.0, 0.0), (bubble(0.05, 700, 1050, 0.012), 0.03, 0.0))


def make_ui_click(rng):
    """Pop, then two bright bars of a toy xylophone."""
    root = rng.choice((1046.5, 1174.7))
    return mix((wood_tap(rng, 760), 2.6, 0.0), (bubble(0.09, 330, 900, 0.028), 0.75, 0.0),
               (pluck(root, 0.22, bell, 0.05), 0.34, 0.028), (pluck(root * 1.5, 0.3, bell, 0.065), 0.34, 0.072))


def make_ui_tab(rng):
    return mix((wood_tap(rng, 620), 2.2, 0.0), (bubble(0.11, 760, 380, 0.035), 0.7, 0.0), (pluck(784.0, 0.2, sine, 0.045), 0.3, 0.03))


def make_ui_pop(rng):
    """Someone pops up on the lobby stage."""
    return mix((bubble(0.1, 240, 1150, 0.035), 1.0, 0.0), (slide_whistle(0.16, 900, 1750), 0.22, 0.03), (pluck(2093.0, 0.25, bell, 0.05), 0.2, 0.15))


def make_ui_creak(rng):
    return creak(rng, rng.uniform(0.6, 0.8), rng.uniform(34, 46)) + silence(0.05)


# Imported as bare looping waves: (folder, name, maker, seed). Code supplies the attenuation; music follows the Music slider.
LOOPS = [
    ("Mischief", "S_Loop_TV", make_loop_tv, 501),
    ("Mischief", "S_Loop_Blender", make_loop_blender, 502),
    ("Mischief", "S_Loop_Radio", make_loop_radio, 503),
    ("Mischief", "S_Loop_Faucet", make_loop_faucet, 504),
    ("Mischief", "S_Loop_Vacuum", make_loop_vacuum, 505),
    ("Chaos", "S_Loop_ToyBox", make_loop_toybox, 601),
    ("Chaos", "S_Loop_Chase", make_loop_chase, 602),
    ("Chaos", "S_Loop_Phone", make_loop_phone, 603),
    ("Slapstick", "S_Loop_Giggle", make_loop_giggle, 701),
    ("Slapstick", "S_Loop_Pant", make_loop_pant, 702),
]
MUSIC_LOOPS = {"S_Loop_ToyBox", "S_Loop_Chase"}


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
    # The game code supplies attenuation for these, so they carry through walls and floors.
    ("Mischief", "SC_MomOww", [
        ("S_MomOww_Long", make_oww_long, 401),
        ("S_MomOww_Triple", make_oww_triple, 402),
        ("S_MomOww_Yelp", make_oww_yelp, 403),
    ], 0.95, 1.05, 1.0, 1.0, 0.0),
    ("Mischief", "SC_MomMutter", [(f"S_MomMutter_{n + 1}", make_mutter, 410 + n) for n in range(3)], 0.95, 1.05, 0.9, 1.0, 0.0),
    ("Mischief", "SC_Squeak", [(f"S_Squeak_{n + 1}", make_squeak, 420 + n) for n in range(3)], 0.94, 1.08, 1.0, 1.0, 0.0),
    ("Mischief", "SC_Whoopee", [(f"S_Whoopee_{n + 1}", make_whoopee, 430 + n) for n in range(2)], 0.94, 1.08, 1.0, 1.0, 0.0),
    ("Mischief", "SC_LegoSpill", [(f"S_LegoSpill_{n + 1}", make_lego_spill, 440 + n) for n in range(2)], 0.95, 1.05, 0.95, 1.0, 0.0),
    ("Slapstick", "SC_Bamboozled", [(f"S_Bamboozled_{n + 1}", make_bamboozled, 710 + n) for n in range(2)], 0.95, 1.06, 0.8, 0.8, 0.0),
    ("Slapstick", "SC_Tumble", [(f"S_Tumble_{n + 1}", make_tumble, 720 + n) for n in range(2)], 0.95, 1.06, 1.0, 1.0, 0.0),
    ("Interface", "SC_UiHover", [(f"S_UiHover_{n + 1}", make_ui_hover, 800 + n) for n in range(4)], 0.97, 1.06, 1.0, 1.0, 0.0),
    ("Interface", "SC_UiClick", [(f"S_UiClick_{n + 1}", make_ui_click, 810 + n) for n in range(3)], 0.99, 1.02, 1.0, 1.0, 0.0),
    ("Interface", "SC_UiTab", [(f"S_UiTab_{n + 1}", make_ui_tab, 820 + n) for n in range(2)], 0.98, 1.04, 1.0, 1.0, 0.0),
    ("Interface", "SC_UiPop", [(f"S_UiPop_{n + 1}", make_ui_pop, 830 + n) for n in range(2)], 0.92, 1.12, 1.0, 1.0, 0.0),
    ("Interface", "SC_UiCreak", [(f"S_UiCreak_{n + 1}", make_ui_creak, 840 + n) for n in range(2)], 0.92, 1.1, 1.0, 1.0, 0.0),
    ("Chaos", "SC_ChaosSting", [("S_ChaosSting", make_chaos_sting, 610)], 1.0, 1.0, 1.0, 1.0, 0.0),
    ("Chaos", "SC_Overdrive", [("S_Overdrive", make_overdrive, 611)], 1.0, 1.0, 1.0, 1.0, 0.0),
    ("Chaos", "SC_PowerDown", [("S_PowerDown", lambda rng: make_power(rng, True), 612)], 1.0, 1.0, 1.0, 1.0, 0.0),
    ("Chaos", "SC_PowerUp", [("S_PowerUp", lambda rng: make_power(rng, False), 613)], 1.0, 1.0, 1.0, 1.0, 0.0),
    ("Chaos", "SC_Flashlight", [("S_Flashlight", make_flashlight, 614)], 0.98, 1.02, 1.0, 1.0, 0.0),
    ("Chaos", "SC_Sonar", [("S_Sonar", make_sonar, 615)], 1.0, 1.0, 0.9, 0.9, 0.0),
    ("Chaos", "SC_PhonePrank", [(f"S_PhonePrank_{n + 1}", make_phone_prank, 620 + n) for n in range(2)], 0.96, 1.08, 1.0, 1.0, 0.0),
    ("Chaos", "SC_Pinata", [("S_Pinata", make_pinata, 630)], 1.0, 1.0, 1.0, 1.0, 0.0),
    ("Chaos", "SC_SugarRush", [(f"S_SugarRush_{n + 1}", make_sugar_rush, 640 + n) for n in range(2)], 0.97, 1.08, 1.0, 1.0, 0.0),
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
            # Footsteps and menu ticks start on a sharp transient, so keep their fade-in under a millisecond.
            write_wav(path, finish(samples, fade_in=0.0006) if folder in ("Footsteps", "Interface") else finish(samples))
            paths.append((name, path))
            print(f"Wrote {path}")
        written.append((folder, cue_name, paths, settings))
    return written


def render_loops(directory, only=None):
    paths = []
    for folder, name, maker, seed in LOOPS:
        if only and folder not in only:
            continue
        path = directory / folder / f"{name}.wav"
        write_wav(path, maker(random.Random(seed)))
        paths.append((folder, name, path))
        print(f"Wrote {path}")
    return paths


def import_waves(entries, destination):
    import unreal as ue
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
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    waves = []
    for name, _ in entries:
        wave_asset = ue.EditorAssetLibrary.load_asset(f"{destination}/{name}")
        if not wave_asset:
            raise RuntimeError(f"Could not import {destination}/{name}")
        waves.append(wave_asset)
    return waves


def import_loops(entries):
    import unreal as ue
    for folder, name, path in entries:
        wave_asset, = import_waves([(name, path)], f"{ROOT}/{folder}")
        wave_asset.set_editor_property("looping", True)
        wave_asset.set_editor_property("sound_class_object", ue.EditorAssetLibrary.load_asset(MUSIC_CLASS if name in MUSIC_LOOPS else SFX_CLASS))
        ue.EditorAssetLibrary.save_loaded_asset(wave_asset, only_if_is_dirty=False)
        ue.log_warning(f"Built loop {wave_asset.get_path_name()}")


def import_into_unreal(written):
    import unreal as ue

    assets = ue.EditorAssetLibrary
    tools = ue.AssetToolsHelpers.get_asset_tools()
    sfx_class = assets.load_asset(SFX_CLASS)
    for folder, cue_name, entries, (pitch_min, pitch_max, vol_min, vol_max, falloff) in written:
        destination = f"{ROOT}/{folder}"
        waves = import_waves(entries, destination)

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
        render_loops(out.resolve(), only)
        return
    import unreal as ue
    scratch = Path(ue.Paths.project_saved_dir()).resolve() / "HouseGenerator" / "ComedyAudio"
    import_into_unreal(render_all(scratch, only))
    import_loops(render_loops(scratch, only))


main()
