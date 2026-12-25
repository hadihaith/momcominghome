"""Paints the evening clouds that M_HouseDuskSky (house_materials.py) lays over its sky: /Game/House/Materials/T_DuskClouds.

One picture of the whole upper half of the sky: left to right all the way round, starting in the east, and top to bottom from
the zenith to the horizon. Red is how much of the sun a cloud catches, green how thick it is. The sun stands where
refine_house_presentation.py puts it. Drawing the clouds once costs the game one texture lookup instead of a cloud simulation.

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_sky_texture.py
    python Scripts/create_sky_texture.py --png-only
"""

import math
from multiprocessing import Pool
from pathlib import Path
import random
import struct
import sys
import zlib

WIDTH, HEIGHT = 2048, 512
FOLDER, NAME = "/Game/House/Materials", "T_DuskClouds"
OUT = Path(__file__).resolve().parents[1] / "Saved" / "HouseGenerator" / f"{NAME}.png"
# Where the light comes from, as an angle in the level: opposite to the way the sun shines.
SUN_AZIMUTH = math.radians(60.0 + 180.0)
SUN_HEIGHT = math.radians(16.0)
GRID = 64

_dice = random.Random(1730)
_LATTICE = [[_dice.random() for _ in range(GRID)] for _ in range(GRID)]


def noise(x, y):
    """Smooth random values from 0 to 1 that repeat every GRID units."""
    cx, cy = math.floor(x), math.floor(y)
    fx, fy = x - cx, y - cy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    x0, y0 = cx % GRID, cy % GRID
    top, bottom = _LATTICE[y0], _LATTICE[(y0 + 1) % GRID]
    x1 = (x0 + 1) % GRID
    a, b = top[x0] + (top[x1] - top[x0]) * fx, bottom[x0] + (bottom[x1] - bottom[x0]) * fx
    return a + (b - a) * fy


def layers(x, y, count):
    total, weight = 0.0, 0.5
    for _ in range(count):
        total += weight * noise(x, y)
        x, y, weight = x * 2.03 + 17.1, y * 2.03 + 5.3, weight * 0.5
    return total / (1.0 - 2.0 * weight)


def thickness(x, y, detail):
    """Heaps in long bands that lie across the sun's way, with clear sky between them."""
    c, s = math.cos(SUN_AZIMUTH), math.sin(SUN_AZIMUTH)
    x, y = 1.25 * (x * c + y * s) + 20.0, 0.62 * (y * c - x * s) + 20.0
    band = noise(x * 0.23 + 3.0, y * 0.23 + 9.0)
    puff = layers(x + 0.6 * noise(x * 0.5, y * 0.5 + 30.0), y, detail)
    return max(0.0, puff + 0.42 * band - 0.725) * 3.4


def row(v):
    """One line of the picture as bytes. A square root gives the horizon most of the lines."""
    up = (1.0 - (v + 0.5) / HEIGHT) ** 2
    flat = math.sqrt(max(0.0, 1.0 - up * up))
    away = 1.55 / (up + 0.16)
    toward = (math.cos(SUN_AZIMUTH) * 0.34, math.sin(SUN_AZIMUTH) * 0.34)
    line = bytearray([0])
    for u in range(WIDTH):
        around = 2.0 * math.pi * (u + 0.5) / WIDTH
        x, y = math.cos(around) * flat * away, math.sin(around) * flat * away
        # It clears up around the sun.
        to_sun = math.hypot(math.remainder(around - SUN_AZIMUTH, 2.0 * math.pi), math.asin(up) - SUN_HEIGHT)
        thick = thickness(x, y, 5) * (1.0 - 0.9 * math.exp(-((to_sun / 0.30) ** 2)))
        lit = 0.0
        if thick > 0.0:
            shade = sum(thickness(x + toward[0] * step, y + toward[1] * step, 3) for step in (0.5, 1.2, 2.2))
            lit = math.exp(-0.85 * shade) * (0.55 + 0.45 * math.exp(-1.4 * thick))
        cover = 1.0 - math.exp(-2.6 * thick)
        # The last two degrees belong to the haze.
        cover *= min(1.0, up / 0.045) * (1.0 - 0.55 * max(0.0, up - 0.55) / 0.45)
        line += bytes((round(255 * min(1.0, lit)), round(255 * min(1.0, cover)), 0))
    return bytes(line)


def write_png(path):
    if "--png-only" in sys.argv:
        with Pool() as pool:
            rows = pool.map(row, range(HEIGHT), 8)
    else:
        # The editor cannot start copies of itself, so there it takes a minute.
        rows = [row(v) for v in range(HEIGHT)]

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))
    print(f"Wrote {path}")


def bring_in(path):
    import unreal as ue
    task = ue.AssetImportTask()
    for key, value in dict(filename=str(path), destination_path=FOLDER, destination_name=NAME, automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = ue.EditorAssetLibrary.load_asset(f"{FOLDER}/{NAME}")
    if not isinstance(texture, ue.Texture2D):
        raise RuntimeError(f"{NAME} did not import")
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
    texture.set_editor_property("address_x", ue.TextureAddress.TA_WRAP)
    texture.set_editor_property("address_y", ue.TextureAddress.TA_CLAMP)
    ue.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)


if __name__ == "__main__":
    if "--png-only" in sys.argv or not OUT.exists():
        write_png(OUT)
    if "--png-only" not in sys.argv:
        bring_in(OUT)
