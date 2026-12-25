"""Synthesizes and imports the music and effects of the round's intro and the two victory cutscenes.

The instruments come from create_comedy_audio.py, so this is original work too: no recordings. The hits are timed to
the cuts in HouseCutscene.h and to the cues in HouseVictoryStage.cpp and HouseIntroStage.cpp. After moving a cut or a
cue, move its hit here and run:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_cutscene_audio.py

Add --only S_Cin_Keys,S_Cin_CarDoor to make just those. Or run with --wav-only outside Unreal to just write the WAV files for listening.
"""

from pathlib import Path
import math
import random
import sys

SCRIPT_DIR = str(Path(__file__).resolve().parent)
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import create_comedy_audio as kit  # noqa: E402

FOLDER = "/Game/House/Audio/Cutscene"
SLAM, CUT_TWO, CUT_HERO, SETTLE = 0.46, 1.8, 3.8, 6.0
POP = 0.24
# The intro: headlights, front door, Mom, the door flying open, everybody let go.
LIGHTS, CUT_DOOR, REVEAL, BURST, RELEASE = 0.9, 1.7, 2.4, 3.55, 5.0


def drum(rng, heavy=1.0):
    thump = [math.sin(2 * math.pi * (58 + 70 * math.exp(-t * 34)) * t) * math.exp(-t * 11) for t in (i / kit.SAMPLE_RATE for i in range(int(0.4 * kit.SAMPLE_RATE)))]
    return kit.mix((thump, 1.1 * heavy, 0.0), (kit.decay_noise(rng, 0.12, 0.02, 200, 3500), 0.35 * heavy, 0.0))


def cymbal(rng, seconds=1.3):
    return kit.decay_noise(rng, seconds, seconds * 0.3, 3000, 14000)


def snap(rng):
    return kit.decay_noise(rng, 0.09, 0.018, 1200, 9000)


def chord(names, seconds, shape=kit.brass, vibrato=0.0, octave=0):
    return kit.mix(*((kit.held(kit.note(name, octave), seconds, shape, vibrato), 0.5, 0.0) for name in names))


def wah(frequency, seconds, bend=0.0):
    """A trombone with a plunger mute: the filter opens and closes over each note, and the last one sags."""
    count, phase, tone, out = int(seconds * kit.SAMPLE_RATE), 0.0, kit.OnePole(400), []
    for i in range(count):
        t = i / count
        phase += frequency * (1 - bend * t * t) * (1 + (0.02 if bend else 0.006) * math.sin(2 * math.pi * 6 * i / kit.SAMPLE_RATE)) / kit.SAMPLE_RATE
        tone.set_cutoff(260 + 1500 * math.sin(math.pi * min(1.0, t * 1.15)) ** 2)
        out.append(tone.process(kit.brass(phase)) * min(1.0, i / 900) * min(1.0, (count - i) / 1800) * 1.7)
    return out


HOOK = (("E5", "G5"), ("E5", "C5"), ("F5", "A5"), ("F5", None), ("D5", "G5"), ("B5", "G5"), ("C5", "E5"), ("C6", None))


def party(rng, start, beats, beat, tune=HOOK):
    """The kids' ukulele band, as layers for a mix."""
    layers, progression = [], (("C4", "E4", "G4"), ("F4", "A4", "C5"), ("G4", "B4", "D5"), ("C4", "E4", "G4"))
    for n in range(beats):
        at, harmony = start + beat * n, progression[(n // 2) % 4]
        layers.append((drum(rng, 0.9 if n % 2 == 0 else 0.5), 0.75, at))
        layers.append((snap(rng), 0.7, at + beat * 0.5))
        layers.append((kit.pluck(kit.note(harmony[0], -1), beat * 0.9, kit.square, 0.12), 0.6, at))
        for half in (0.5, 0.75):
            for string, name in enumerate(harmony):
                layers.append((kit.pluck(kit.note(name), beat * 0.45, kit.bell, 0.07), 0.3, at + beat * half + 0.008 * string))
        for step, name in enumerate(tune[n % len(tune)]):
            if name:
                layers.append((kit.pluck(kit.note(name, 1 if name[-1] == "4" else 0), beat * 0.48, kit.square, 0.11), 0.42, at + beat * 0.5 * step))
    return layers


def mom_wins(rng):
    """A drum roll into the slam, a trombone that is not sorry for anybody, then Mom's own fanfare."""
    layers = [(drum(rng, 0.35 + 0.06 * n), 0.7, 0.05 * n) for n in range(9)]
    layers += [(chord(("C4", "G4", "C5"), 0.75, octave=-1), 1.0, SLAM), (drum(rng, 1.4), 1.1, SLAM), (cymbal(rng), 0.5, SLAM)]
    layers += [(kit.pluck(kit.note(name, -1), 0.24, kit.square, 0.09), 0.55, 1.18 + 0.15 * n) for n, name in enumerate(("G4", "F#4", "F4", "E4"))]
    # Shot two: wah, wah, wah, waaaah over a tuba that plods.
    for n, (name, length, bend) in enumerate((("D#5", 0.36, 0.0), ("D5", 0.36, 0.0), ("C#5", 0.36, 0.0), ("C5", 0.86, 0.10))):
        layers.append((wah(kit.note(name, -1), length, bend), 0.95, CUT_TWO + 0.04 + 0.38 * n))
    layers += [(kit.pluck(kit.note(name, -2), 0.3, kit.square, 0.16), 0.85, CUT_TWO + 0.04 + 0.38 * n) for n, name in enumerate(("C5", "G4", "C5", "G4", "C4"))]
    # Shot three: she struts. The tune climbs to the last chord, which lands as the results slide in.
    beat = (SETTLE - CUT_HERO) / 8
    for n, name in enumerate(("G4", "C5", "E5", "G5", "E5", "F5", "G5", "B5")):
        layers.append((kit.held(kit.note(name), beat * 0.82, kit.brass), 0.55, CUT_HERO + beat * n))
        layers.append((kit.held(kit.note(name, -1), beat * 0.82, kit.brass), 0.35, CUT_HERO + beat * n))
        layers.append((drum(rng, 0.9 if n % 2 == 0 else 0.4), 0.8, CUT_HERO + beat * n))
        layers.append((snap(rng), 0.45, CUT_HERO + beat * (n + 0.5)))
    layers += [(chord(("C4", "E4", "G4", "C5"), 1.5, vibrato=0.01), 0.95, SETTLE), (chord(("E5", "C5"), 1.5, vibrato=0.012), 0.6, SETTLE),
               (cymbal(rng, 2.2), 0.6, SETTLE), (drum(rng, 1.4), 1.0, SETTLE)]
    # One last smug little tail.
    layers += [(kit.pluck(kit.note(name), 0.5, kit.bell, 0.22), 0.4, SETTLE + 1.75 + 0.16 * n) for n, name in enumerate(("G4", "A4", "B4", "C5"))]
    layers.append((drum(rng, 0.7), 0.7, SETTLE + 2.23))
    return kit.speaker(kit.mix(*layers), 45, 11000, 0.9) + kit.silence(0.3)


def kids_win(rng):
    """The gate goes and so does everything else: a runaway ukulele party with one sad note for Mom in the middle."""
    layers = [(kit.slide_whistle(0.24, 300, 1400), 0.5, 0.0), (cymbal(rng), 0.6, POP), (drum(rng, 1.4), 1.1, POP)]
    for n, (name, length) in enumerate((("G4", 0.14), ("C5", 0.14), ("E5", 0.14), ("G5", 0.66))):
        layers += [(kit.held(kit.note(name), length, kit.brass, 0.01), 0.7, POP + 0.03 + 0.15 * n), (kit.held(kit.note(name, -1), length, kit.brass), 0.45, POP + 0.03 + 0.15 * n)]
    layers += [(snap(rng), 0.6, 1.3 + 0.125 * n) for n in range(4)]

    layers += party(rng, CUT_TWO, 6, 2.0 / 6)
    # Shot three opens on Mom: the band trips, one muted trombone, and off again as the focus finds the kids.
    layers += [(wah(kit.note("F4", -1), 0.34), 0.95, CUT_HERO), (wah(kit.note("C4", -1), 0.6, 0.16), 1.0, CUT_HERO + 0.36)]
    layers += party(rng, CUT_HERO + 1.0, 4, 0.3)
    layers += [(chord(("C4", "E4", "G4", "C5"), 0.9), 0.9, SETTLE), (chord(("E5", "G5", "C6"), 0.9, vibrato=0.012), 0.6, SETTLE), (cymbal(rng, 1.8), 0.6, SETTLE), (drum(rng, 1.4), 1.0, SETTLE)]
    layers += party(rng, SETTLE + 1.0, 8, 0.3)
    layers += [(chord(("C4", "E4", "G4", "C5"), 0.5), 0.85, SETTLE + 3.4), (drum(rng, 1.2), 1.0, SETTLE + 3.4), (cymbal(rng, 0.9), 0.5, SETTLE + 3.4)]
    return kit.speaker(kit.mix(*layers), 45, 12000, 0.9) + kit.silence(0.3)


def intro(rng):
    """The party trips over its own needle, something creeps up to the front door, DUN DUN, and everybody runs for it."""
    layers = party(rng, 0.0, 4, LIGHTS / 4)
    scratch = [v * (1 - i / 6000) for i, v in enumerate(kit.resonate(kit.decay_noise(rng, 0.136, 0.5, 300, 6000), [(900, 500, 1.0), (2300, 700, 0.6)]))]
    layers += [(scratch, 1.6, LIGHTS), (scratch[::-1], 1.1, LIGHTS + 0.13)]
    # Tiptoe in the bass, half a step apart, closer and closer together.
    at, gap = CUT_DOOR, 0.17
    for n in range(20):
        if at >= REVEAL - 0.03:
            break
        layers.append((kit.pluck(kit.note(("C4", "C#4")[n % 2], -1), 0.2, kit.saw, 0.07), 0.45 + 0.06 * n, at))
        at, gap = at + gap, gap * 0.86
    layers.append(([v * (i / (0.7 * kit.SAMPLE_RATE)) for i, v in enumerate(chord(("F#4", "C5"), 0.7, kit.saw, 0.03))], 0.4, CUT_DOOR))
    for hit, names in ((REVEAL, ("C4", "D#4", "F#4", "C5")), (REVEAL + 0.55, ("C4", "D#4", "F#4", "A4", "D#5"))):
        layers += [(chord(names, 0.46, vibrato=0.012), 1.0, hit), (chord(names[:2], 0.46, octave=-1), 0.7, hit), (drum(rng, 1.4), 1.1, hit), (cymbal(rng, 0.9), 0.45, hit)]
    layers += [(drum(rng, 1.6), 1.2, BURST), (cymbal(rng, 1.4), 0.65, BURST), (kit.slide_whistle(0.26, 1500, 420), 0.4, BURST + 0.06)]
    # Little legs, very fast.
    step = (RELEASE - 0.1 - (BURST + 0.33)) / 10
    for n, name in enumerate(("G4", "C5", "E5", "G5", "F5", "E5", "D5", "G5", "A5", "B5")):
        hit = BURST + 0.33 + step * n
        layers += [(kit.pluck(kit.note(name), step * 0.9, kit.square, 0.07), 0.6, hit), (kit.pluck(kit.note(name, 1), step * 0.9, kit.bell, 0.06), 0.4, hit + step * 0.5),
                   (drum(rng, 0.7 if n % 2 == 0 else 0.35), 0.75, hit), (snap(rng), 0.55, hit + step * 0.5)]
    layers += [(chord(("C4", "E4", "G4", "C5"), 0.5), 0.95, RELEASE - 0.1), (kit.held(kit.note("C6"), 0.5, kit.brass, 0.01), 0.4, RELEASE - 0.1),
               (drum(rng, 1.4), 1.0, RELEASE - 0.1), (cymbal(rng, 0.8), 0.5, RELEASE - 0.1)]
    return kit.speaker(kit.mix(*layers), 45, 11500, 0.9) + kit.silence(0.15)


def tire_screech(rng):
    """Two bald tyres, not quite in tune, and a last little chirp as the car rocks to a stop."""
    def skid(seconds, start, end):
        count, phases, air, out = int(seconds * kit.SAMPLE_RATE), [0.0, 0.0], kit.OnePole(5200), []
        for i in range(count):
            t = i / count
            pitch = kit.lerp(start, end, t * t) * (1 + rng.uniform(-0.035, 0.035) + 0.012 * math.sin(2 * math.pi * 37 * i / kit.SAMPLE_RATE))
            phases = [(p + pitch * k / kit.SAMPLE_RATE) % 1.0 for p, k in zip(phases, (1.0, 1.19))]
            out.append((0.5 * kit.saw(phases[0]) + 0.4 * kit.square(phases[1]) + 0.5 * air.process(rng.uniform(-1, 1))) * min(1.0, i / 700) * min(1.0, (count - i) / 2600))
        return out
    return kit.speaker(kit.mix((skid(0.46, 1180, 860), 1.0, 0.0), (skid(0.09, 1350, 1100), 0.6, 0.5), (drum(rng, 0.5), 0.5, 0.52)), 420, 7500, 1.3)


def car_chirp(rng):
    """Beep-beep: locked."""
    beep = kit.mix((kit.held(2350, 0.055, kit.square, attack=0.002, release=0.012), 0.5, 0.0), (kit.held(1175, 0.055, kit.square, attack=0.002, release=0.012), 0.4, 0.0))
    return kit.speaker(kit.mix((beep, 1.0, 0.0), (beep, 1.0, 0.13)), 700, 9000, 1.1) + kit.silence(0.05)


def car_door(rng):
    """Shut by somebody with something on her mind."""
    return kit.mix((kit.clank(rng, 1500), 0.4, 0.0), (drum(rng, 1.8), 1.3, 0.03), (kit.resonate(kit.decay_noise(rng, 0.3, 0.02, 40, 1800), [(105, 40, 2.0), (240, 70, 1.1)]), 1.6, 0.03),
                   (kit.clank(rng, 340), 0.6, 0.035), (kit.decay_noise(rng, 0.35, 0.07, 60, 900), 0.4, 0.05))


def keys(rng):
    """A big bunch of them, and a door knob that will not give: rattle, rattle."""
    layers = [(kit.pluck(rng.uniform(2700, 5600), 0.16, kit.bell, 0.035), rng.uniform(0.16, 0.4), rng.uniform(0.0, 0.62)) for _ in range(26)]
    for start, tries in ((0.18, 4), (0.48, 5)):
        for n in range(tries):
            layers += [(kit.clank(rng, rng.uniform(560, 700)), 0.8, start + 0.042 * n), (kit.wood_tap(rng, rng.uniform(170, 230)), 1.3, start + 0.042 * n + 0.01)]
    return kit.mix(*layers) + kit.silence(0.05)


def kids_gasp(rng):
    """Everybody at once."""
    layers = [(kit.gasp(rng, 0.42), 1.5, 0.0), (kit.gasp(rng, 0.34), 1.3, 0.03)]
    for n, pitch in enumerate((520, 640, 760)):
        ah = kit.child(kit.MOM_AH, 1.25 + 0.06 * n)
        layers.append((kit.voice(rng, 0.34, [(0, pitch * 0.72), (0.5, pitch * 1.25), (1, pitch * 1.4)], [(0, kit.child(kit.MOM_OH)), (0.4, ah), (1, ah)],
                                 breath=0.45, vibrato=0.01, attack=0.05, release=0.4), 0.42, 0.02 * n))
    return kit.mix(*layers) + kit.silence(0.05)


def door_burst(rng):
    """Both doors against both walls."""
    layers = [(drum(rng, 2.0), 1.4, 0.0), (kit.resonate(kit.decay_noise(rng, 0.4, 0.03, 40, 3000), [(88, 30, 2.0), (190, 50, 1.4), (410, 90, 0.7)]), 1.8, 0.0)]
    for at, pitch in ((0.0, 230), (0.012, 310), (0.15, 205), (0.165, 270)):
        layers.append((kit.wood_tap(rng, pitch), 2.0, at))
    layers += [(drum(rng, 1.2), 0.9, 0.15), (kit.clank(rng, 720), 0.4, 0.16), (kit.decay_noise(rng, 0.5, 0.12, 100, 2200), 0.3, 0.02)]
    return kit.mix(*layers) + kit.silence(0.05)


def gate_slam(rng):
    """CLANG, then the latch: click."""
    return kit.mix((kit.clank(rng, 210), 2.2, 0.0), (kit.clank(rng, 330), 1.4, 0.008), (drum(rng, 1.6), 1.0, 0.0),
                   (kit.wood_tap(rng, 240), 1.2, 0.0), (kit.clank(rng, 262), 0.7, 0.13), (kit.clank(rng, 1250), 0.9, 0.36), (kit.wood_tap(rng, 1500), 0.8, 0.41))


def party_horn(rng):
    """The paper one that unrolls."""
    count, phase, out = int(0.85 * kit.SAMPLE_RATE), 0.0, []
    for i in range(count):
        t = i / count
        phase += (330 + 95 * min(1.0, t * 5) - 130 * max(0.0, t - 0.75) * 4) * (1 + 0.03 * math.sin(2 * math.pi * 31 * i / kit.SAMPLE_RATE)) / kit.SAMPLE_RATE
        out.append((kit.saw(phase) * 0.6 + kit.square(phase * 2) * 0.3 + rng.uniform(-0.12, 0.12)) * min(1.0, i / 500) * min(1.0, (count - i) / 4000))
    return kit.speaker(out, 300, 6500, 1.6)


def twinkle(rng):
    """Gold sparks off the lock."""
    return kit.mix(*((kit.pluck(kit.note(name, 2), 0.5, kit.bell, 0.12), 0.5, 0.045 * n + rng.uniform(0, 0.01)) for n, name in enumerate(("C5", "E5", "G5", "C6", "G5", "C6"))))


# Name, maker, whether it is music.
SOUNDS = (("MomWins_Cin_Music", mom_wins, True), ("KidsWin_Cin_Music", kids_win, True),
          ("S_Cin_GateSlam", gate_slam, False), ("S_Cin_PartyHorn", party_horn, False), ("S_Cin_Twinkle", twinkle, False),
          ("Intro_Cin_Music", intro, True), ("S_Cin_TireScreech", tire_screech, False), ("S_Cin_CarChirp", car_chirp, False),
          ("S_Cin_CarDoor", car_door, False), ("S_Cin_Keys", keys, False), ("S_Cin_KidsGasp", kids_gasp, False), ("S_Cin_DoorBurst", door_burst, False))


def render(directory):
    written = []
    only = sys.argv[sys.argv.index("--only") + 1].split(",") if "--only" in sys.argv else None
    for index, (name, maker, _) in enumerate(SOUNDS):
        if only and name not in only:
            continue
        path = directory / f"{name}.wav"
        kit.write_wav(path, kit.finish(maker(random.Random(4100 + index)), fade_in=0.001))
        written.append((name, path))
        print(f"Wrote {path}")
    return written


def main():
    if "--wav-only" in sys.argv:
        render(Path("Saved/HouseGenerator/CutsceneAudio").resolve())
        return
    import unreal as ue
    waves = kit.import_waves(render(Path(ue.Paths.project_saved_dir()).resolve() / "HouseGenerator" / "CutsceneAudio"), FOLDER)
    music = {name for name, _, is_music in SOUNDS if is_music}
    for wave_asset in waves:
        wave_asset.set_editor_property("sound_class_object", ue.EditorAssetLibrary.load_asset(kit.MUSIC_CLASS if wave_asset.get_name() in music else kit.SFX_CLASS))
        ue.EditorAssetLibrary.save_loaded_asset(wave_asset, only_if_is_dirty=False)
        ue.log_warning(f"Built {wave_asset.get_path_name()} {wave_asset.get_editor_property('duration'):.2f}s")


if __name__ == "__main__":
    main()
