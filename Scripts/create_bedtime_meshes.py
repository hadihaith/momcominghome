"""Models the bedclothes of Midnight Snack Run for place_midnight_snack.py: a quilt, the lump somebody makes under it, the edge of a
blanket right in front of the eyes, and a sleeping bag to lay on the floor.

Original geometry, made with the modeller in create_yard_meshes.py and imported to /Game/House/Furniture/Crafted. A sleeper is about
two metres tall in this house and lies along X, with the pillow at -X. AHouseBed stretches the quilt from its origin at the foot end
and breathes with the lump.

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_bedtime_meshes.py
    python Scripts/create_bedtime_meshes.py --obj-only
"""

import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_house_meshes import FOLDER, cushion
from create_yard_meshes import Model, build_and_import

# From the foot of the bed to the chin, and how wide a quilt is before a bed stretches it.
QUILT_LONG, QUILT_HALF = 142.0, 60.0


def smooth(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3 - 2 * t)


def quilt():
    """Stitched into squares, with the top turned back."""
    m = Model()
    rows, across = [], 24
    for i in range(29):
        t = i / 28
        row = []
        for j in range(across + 1):
            u = -1 + 2 * j / across
            puff = 1.9 * abs(math.sin(math.pi * 5 * t) * math.sin(math.pi * 2.5 * (u + 1))) ** 0.5
            edge = smooth((1 - abs(u)) / 0.12) * smooth(t / 0.05)
            row.append((-QUILT_LONG * t, QUILT_HALF * u, -1.0 + edge * (4.2 + puff)))
        rows.append(row)
    m.grid("BlueCloth", rows, closed_u=False)
    fold = [(-QUILT_LONG + 25, 4.0), (-QUILT_LONG + 23, 7.2), (-QUILT_LONG + 12, 8.2), (-QUILT_LONG + 1, 7.4), (-QUILT_LONG - 1.6, 4.6), (-QUILT_LONG, 0.0)]
    m.grid("CreamCloth", [[(x, QUILT_HALF * 0.985 * u, z * (0.35 + 0.65 * smooth((1 - abs(u)) / 0.1))) for u in (-1 + 2 * j / across for j in range(across + 1))]
                          for x, z in fold], closed_u=False)
    return m


def rounded(points, steps):
    """A curve through every point. It is close to the eyes of whoever lies in it, so no corners."""
    line = []
    for n in range(len(points) - 1):
        a, b, c, d = (points[min(max(n + k, 0), len(points) - 1)] for k in (-1, 0, 1, 2))
        for k in range(steps):
            t = k / steps
            line.append(tuple(0.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - s) * t * t + (3 * q - p - 3 * r + s) * t ** 3)
                              for p, q, r, s in zip(a, b, c, d)))
    return line + [points[-1]]


def lump():
    """A kid on their back: toes, knees, a round tummy and shoulders. (along, half as wide, high)"""
    joints = [(103, 20, 0), (100, 24, 12), (94, 28, 25), (86, 30, 29), (76, 31, 25), (60, 34, 23), (44, 38, 27), (28, 43, 37), (12, 46, 45), (-4, 47, 46), (-18, 47, 41),
            (-30, 47, 35), (-40, 46, 31)]
    body = rounded(joints, 4)
    m = Model()
    rows = []
    for x, wide, high in body:
        row = []
        for j in range(41):
            a = math.pi * j / 40
            y = -wide * math.copysign(abs(math.cos(a)) ** 0.75, math.cos(a))
            fold = 1.0 + 0.035 * math.sin(0.31 * x + 5 * a)
            row.append((x, y * 1.06, max(0.0, high) * math.sin(a) ** 0.85 * fold))
        # It runs out into the quilt instead of ending in a wall.
        rows.append([(x, -wide - 9, -1.5), *row, (x, wide + 9, -1.5)])
    m.grid("BlueCloth", rows, closed_u=False)
    x, wide, high = body[-1]
    chin = rows[-1][1:-1]
    m.tube("CreamCloth", [(px - 0.5, py, pz + 0.8) for px, py, pz in chin], 3.2, 8)
    return m


def hem():
    """Held up to the nose with both hands: a thick, crooked edge, falling away in front."""
    m = Model()
    points = [(y, 1.6 * math.sin(0.12 * y) + 0.9 * math.sin(0.31 * y + 1.0)) for y in range(-46, 47, 4)]
    profile = [(-1.6, -5.0), (-2.4, 0.0), (-1.0, 3.0), (1.4, 3.6), (4.0, 2.2), (9.0, -1.5), (18.0, -6.5), (34.0, -14.0)]
    m.grid("BlueCloth", [[(x, y, z + rise * (1.0 - 0.02 * x)) for y, rise in points] for x, z in profile[::-1]], closed_u=False)
    return m


def sleeping_bag():
    """Its top, without the pillow, is at z = 13."""
    m = Model()
    cushion(m, "CreamCloth", (4, 0, 6.5), (112, 60, 6.5), 7.0, 64, 10)
    cushion(m, "BlueCloth", (4, 0, 4.0), (117, 64, 5.0), 8.0, 64, 10)
    cushion(m, "CreamCloth", (-84, 0, 17), (25, 42, 9), 3.6, 48, 12)
    return m


def models():
    return {"SM_BedCover": quilt(), "SM_BedLump": lump(), "SM_BedHem": hem(), "SM_SleepingBag": sleeping_bag()}


if __name__ == "__main__":
    build_and_import(models(), FOLDER, "BedtimeMeshes")
