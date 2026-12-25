"""Models furniture and toys for the things in the house that used to be bare boxes, cylinders and balls.

Original geometry, made with the modeller in create_yard_meshes.py and imported to /Game/House/Furniture/Crafted. Each material
slot is named after a finish in house_materials.py. The meshes are life-size for this house (Mom is 338 cm tall), stand on z = 0
and, unless noted, face -Y. upgrade_house_art.py puts them in the level.

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_house_meshes.py
    python Scripts/create_house_meshes.py --obj-only
"""

import math
from pathlib import Path
import random
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_yard_meshes import Model, across, add, build_and_import, bumpy, cross, dot, mul, sub, unit

FOLDER = "/Game/House/Furniture/Crafted"


def lathe(m, slot, profile, center=(0.0, 0.0, 0.0), sides=20, inside=False):
    """Turns (radius, height) pairs, listed from the bottom up, around a vertical axis."""
    rows = [[(center[0] + r * math.cos(2 * math.pi * j / sides), center[1] + r * math.sin(2 * math.pi * j / sides), center[2] + z) for j in range(sides)]
            for r, z in profile]
    m.grid(slot, [row[::-1] for row in rows] if inside else rows)


def cushion(m, slot, center, half, squareness=4.0, sides=28, rows=10, pinch=0.0):
    """A plump, square-cornered cushion. `pinch` thins its rim, like a throw pillow."""
    def lump(d):
        plan = math.hypot(d[0], d[1])
        k = (abs(d[0]) ** squareness + abs(d[1]) ** squareness) ** (-1.0 / squareness) if plan > 1e-6 else 1.0
        blend = plan ** 2
        return (1.0 - blend) + blend * k * (1.0 + pinch * (abs(d[0] * d[1]) / max(plan, 1e-6) ** 2 - 0.25))
    m.ball(slot, center, half, sides, rows, lump)


def ottoman():
    """The storage ottoman: 205 x 154 x 73, with a lid a kid can hide under."""
    m = Model()
    for x in (-84, 84):
        for y in (-58, 58):
            m.tube("Walnut", [(x * 1.04, y * 1.05, 0), (x, y, 13)], [5, 8], 10)
    m.box("MustardCloth", (0, 0, 33), (196, 146, 42), bevel=16)
    for z in (13, 53):
        corner = [(sx * 82 + 17 * math.cos(math.radians(a)), sy * 57 + 17 * math.sin(math.radians(a)), z)
                  for sx, sy, start in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)) for a in (start, start + 30, start + 60, start + 90)]
        m.tube("CreamCloth", corner + corner[:1], 2.2, 6, caps=False)
    cushion(m, "MustardCloth", (0, 0, 58), (101, 76, 15), 6.0)
    for x in (-52, 0, 52):
        for y in (-34, 34):
            m.ball("CreamCloth", (x, y, 71.5), (4.4, 4.4, 2.2), 10, 5)
    return m


def washer():
    """A front loader, 192 x 115 x 150."""
    m = Model()
    for x in (-82, 82):
        for y in (-42, 42):
            m.tube("Ink", [(x, y, 0), (x, y, 6)], 7, 10)
    m.box("Enamel", (0, 2, 76), (190, 108, 140), bevel=7)
    m.box("Enamel", (0, 2, 148), (192, 113, 5), bevel=8)
    m.box("DarkSteel", (0, -52.5, 13), (170, 2, 10))
    m.box("Steel", (0, -52.6, 131), (178, 2.4, 22), bevel=1)
    m.box("Enamel", (-62, -54, 131), (44, 3, 15), bevel=1)
    m.box("Steel", (-62, -56, 126), (26, 3, 3), bevel=1)
    m.tube("DarkSteel", [(14, -53, 131), (14, -60, 131)], [8.5, 7.5], 18)
    m.box("ToyRed", (14, -60.4, 136), (1.6, 1, 5))
    m.box("Ink", (56, -54, 131), (38, 2, 12), bevel=0.8)
    for n, slot in enumerate(("ToyGreen", "ToyYellow", "ToyRed")):
        m.ball(slot, (80, -54, 125 + 6 * n), (1.8, 1.4, 1.8), 8, 5)
    m.ring("Steel", (0, -54, 68), (0, 1, 0), 45, 6.5, 32, 10)
    m.ring("DarkSteel", (0, -55, 68), (0, 1, 0), 37, 3.2, 32, 8)
    m.ball("Ink", (0, -50, 68), (36, 13, 36), 24, 10)
    m.box("Steel", (47, -62, 68), (6, 5, 22), bevel=1.6)
    return m


def door_leaf(m, c, side):
    """Half of the front door around x = c: a window over two raised panels. The other half is towards -side."""
    # Two stiles, and what lies between them below and above the glass.
    for x, z, wide, high in ((c - 67.25, 195, 28.5, 382), (c + 67.25, 195, 28.5, 382), (c, 132.5, 106, 257), (c, 373.5, 106, 25)):
        m.box("MintPaint", (x, 0, z), (wide, 14, high))
    knob, hinge = c - side * 65, c + side * 80
    m.box("WindowGlass", (c, 0, 311), (106, 2, 100))
    m.box("MintPaint", (c, 0, 311), (6, 20, 100))
    m.box("MintPaint", (c, 0, 311), (106, 20, 6))
    for out in (1, -1):
        for z, h in ((70, 100), (188, 100)):
            m.box("MintPaint", (c, out * 8, z), (112, 4, h), bevel=1.5)
            m.box("MintPaint", (c, out * 11, z), (88, 5, h - 24), bevel=2.5)
        # The moulding that holds the glass.
        for x, z, wide, high in ((c - 57, 311, 8, 116), (c + 57, 311, 8, 116), (c, 257, 106, 8), (c, 365, 106, 8)):
            m.box("MintPaint", (x, out * 9, z), (wide, 5, high))
        m.tube("Brass", [(knob, out * 7, 178), (knob, out * 18, 178)], 3.2, 10)
        m.ball("Brass", (knob, out * 24, 178), (8, 7.5, 8), 14, 8)
        m.box("Brass", (knob, out * 7.6, 178), (11, 2, 30), bevel=1)
    for z in (40, 195, 350):
        m.tube("Brass", [(hinge, 9, z - 9), (hinge, 9, z + 9)], 2.4, 8)
    if side > 0:
        # Covers the slit between the two halves.
        m.box("MintPaint", (c - side * 83, 0, 195), (9, 18, 382), bevel=1)


def door_frame(m):
    for x in (-178, 178):
        m.box("Trim", (x, 4, 205), (26, 34, 410), bevel=1.5)
        # What the doors close against. They open inwards.
        m.box("Trim", (math.copysign(160, x), -10, 195), (12, 6, 390))
    m.box("Trim", (0, 4, 399), (384, 36, 24), bevel=1.5)
    m.box("Trim", (0, -10, 384), (330, 6, 10))
    m.box("DarkSteel", (0, 6, 2), (332, 40, 4))
    m.box("RoseCloth", (0, 22, 2.5), (250, 1, 2))


def front_door():
    """A painted, panelled pair of front doors in their casing, 380 x 410. Faces +Y, into the house."""
    m = Model()
    door_frame(m)
    for side in (-1, 1):
        door_leaf(m, side * 83, side)
    for y in (-14.2, 14.2):
        m.box("Brass", (-83, y, 129), (44, 2, 9), bevel=1)
    return m


def front_door_frame():
    """The casing alone, for the round's intro (HouseIntroStage.cpp), where the doors open."""
    m = Model()
    door_frame(m)
    return m


def front_door_leaf():
    """The right-hand door, hinged at its origin and reaching towards -X."""
    m = Model()
    door_leaf(m, -82, 1)
    return m


# A window four metres wide is what the drapes and the rod are made for: they are stretched a little for others.
ROD_END, DRAPE_WIDE = 245.0, 115.0


def drape(length, tie):
    """Half a pair of curtains, tied back `tie` below the rod: a single pleated sheet that hangs from z = 0 in the YZ plane.

    Its outer edge is y = 0, and it reaches 115 towards the middle of the window at the top, where it is widest."""
    m = Model()
    pleats, steps, lines = 7, 35, 13
    waist = tie / length

    def edge(t):
        if t < waist:
            return 46 + (DRAPE_WIDE - 46) * (1.0 - (t / waist) ** 2.2)
        return 46 + 30 * math.sin(0.5 * math.pi * (t - waist) / (1.0 - waist))

    def point(t, u):
        deep = 5.5 + 4.5 * math.exp(-(((t - waist) / 0.13) ** 2)) + 3.0 * max(0.0, t - waist)
        fold = math.sin(2 * math.pi * pleats * u + 0.5 * math.sin(5.0 * t))
        # The cloth bulges out over the tie-back.
        belly = 5.0 * math.exp(-(((t - waist + 0.09) / 0.07) ** 2)) * math.sin(math.pi * u)
        return (deep * fold + belly, 3.0 * min(1.0, t / waist) + edge(t) * u, -length * t)

    hem = 1.0 - 11.0 / length
    downs = sorted({*(n / lines * hem for n in range(lines + 1)), waist, waist - 0.035, 1.0})
    rows = [[point(t, j / steps) for j in range(steps + 1)] for t in downs]

    def normal(i, j):
        a, b = rows[min(i + 1, len(rows) - 1)][j], rows[max(i - 1, 0)][j]
        c, d = rows[i][min(j + 1, steps)], rows[i][max(j - 1, 0)]
        return unit(cross(sub(c, d), sub(b, a)))

    for i in range(len(rows) - 1):
        slot = "Hem" if downs[i] >= hem - 1e-6 else "Curtain"
        for j in range(steps):
            a, b, c, d = ((rows[y][x], normal(y, x)) for y, x in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)))
            m.slots.setdefault(slot, []).extend(([a, b, c], [a, c, d]))
    m.ring("Tie", (0, 26, -tie), (0, 0.12, 1), 20, 2.2, 18, 5, squash=3.4)
    # Round on the outside, but only as deep as the folds: a ring of 20 pressed to 12.
    m.slots["Tie"] = [[((p[0] * 0.62, 26 + (p[1] - 26) * 1.25, p[2]), n) for p, n in corners] for corners in m.slots["Tie"]]
    for slot, part in (("Curtain", 0.5), ("Hem", 1.5), ("Tie", 2.5)):
        m.looks[slot] = ("Curtain", lambda p, part=part: (p[1] * 0.016, part))
    return m


def curtain_rod():
    """Along Y, 520 long with its finials. The wall is at x = -34."""
    m = Model()
    m.tube("Brass", [(0, -252, 0), (0, 252, 0)], 3.6, 10)
    for side in (-1, 1):
        m.ball("Brass", (0, side * 260, 0), (7.5, 9.5, 7.5), 12, 8)
        m.tube("Brass", [(0, side * 251, 0), (0, side * 254, 0)], 6, 10)
        m.tube("Brass", [(0, side * 249, 0), (-34, side * 249, 0)], 2.4, 7)
        m.tube("Brass", [(-34, side * 249, 0), (-31, side * 249, 0)], 7, 10)
        for n in range(7):
            m.ring("Brass", (0, side * (ROD_END - 5 - 17.5 * n), -3), (0, 1, 0), 6.4, 1.1, 9, 4)
    return m


def blind():
    """A Venetian blind for a window of 364, let down a third of the way with its slats open. It hangs from z = 0 along Y."""
    m = Model()
    m.box("Trim", (0, 0, -4), (6, 364, 8))
    for n in range(9):
        m.box("Trim", (0, 0, -15 - 7.2 * n), (6.5, 358, 0.7), pitch=14)
    m.box("Trim", (0, 0, -81), (6, 358, 3))
    for y in (-120, 0, 120):
        m.box("Trim", (0, y, -43), (0.7, 0.9, 74))
    m.box("Trim", (4, 166, -60), (0.7, 0.7, 112))
    return m


def cereal_box():
    """45 x 30 x 56. Frosted Slippers: part of a complete tantrum."""
    m = Model()
    m.box("Carton", (0, 0, 28), (45, 28, 55), bevel=0.8)
    m.box("ToyYellow", (0, -14.4, 45), (38, 1, 13), bevel=0.4)
    m.box("ToyRed", (0, -15.1, 45), (30, 0.8, 5))
    m.tube("Enamel", [(0, -14, 20), (0, -15, 20)], [14, 14], 22)
    m.tube("ToyBlue", [(0, -14.8, 20), (0, -15.6, 20)], [10, 10], 20)
    for x, z in ((-4, 22), (3, 18), (5, 24), (-5, 16)):
        m.ball("ToyYellow", (x, -15.6, z), (2.6, 1.2, 2.6), 8, 5)
    m.box("CreamCloth", (0, 14.4, 30), (34, 0.8, 34))
    m.box("Carton", (0, 0, 56), (44, 13, 1))
    return m


def crate(height, boards):
    """A sturdy toy crate to climb on: 142 x 114."""
    m = Model()
    for x in (-64, 64):
        for y in (-50, 50):
            m.box("Walnut", (x, y, (height - 7) / 2), (13, 13, height - 7), bevel=1.5)
    gap = (height - 10) / boards
    for n in range(boards):
        z = 5 + gap * (n + 0.5)
        for side in (-1, 1):
            m.box("Oak", (0, side * 53.5, z), (139, 6, gap - 3.5), bevel=1)
            m.box("Oak", (side * 67.5, 0, z), (6, 104, gap - 3.5), bevel=1)
    for n in range(5):
        m.box("Oak", (0, -45.6 + 22.8 * n, height - 3.5), (142, 21, 7), bevel=1.6)
    for x in (-64, 64):
        for n in range(5):
            m.ball("DarkSteel", (x, -45.6 + 22.8 * n, height), (2, 2, 0.8), 8, 4)
    return m


def toy_chest():
    """280 x 150 x 112, planked and painted."""
    m = Model()
    for n in range(4):
        z = 10 + 22.5 * n + 11
        for side in (-1, 1):
            m.box("MintPaint", (0, side * 70, z), (270, 7, 21), bevel=1)
            m.box("MintPaint", (side * 134, 0, z), (7, 138, 21), bevel=1)
    for x in (-134, 134):
        for y in (-69, 69):
            m.box("Trim", (x, y, 50), (14, 14, 100), bevel=2)
    m.box("MintPaint", (0, 0, 8), (266, 134, 6))
    m.slab("ToyYellow", [(-146, 100), (146, 100), (146, 106), (128, 112), (-128, 112), (-146, 106)], 81, bevel=3)
    for x in (-80, 80):
        m.box("Brass", (x, -76, 97), (16, 4, 22), bevel=1.5)
    for x, slot in ((-70, "ToyRed"), (0, "ToyYellow"), (70, "ToyBlue")):
        m.tube(slot, [(x, -73, 54), (x, -76, 54)], 17, 20)
        m.tube("Trim", [(x, -75.5, 54), (x, -77, 54)], 11, 20)
    return m


def lamp(height, radius, shade, foot):
    """A turned stem under a tapered linen shade."""
    m = Model()
    lathe(m, "Walnut", [(0.1, 0), (foot, 0), (foot, 3), (foot * 0.75, 6), (foot * 0.22, 10), (foot * 0.16, 16), (foot * 0.26, height * 0.22),
                        (foot * 0.13, height * 0.36), (foot * 0.13, height - shade * 0.9), (0.1, height - shade * 0.9)], sides=18)
    lathe(m, "Brass", [(0.1, height - shade * 0.92), (foot * 0.2, height - shade * 0.92), (foot * 0.2, height - shade * 0.7), (0.1, height - shade * 0.7)], sides=12)
    low, high = height - shade, height
    lathe(m, "LampShade", [(radius, low), (radius * 0.68, high)], sides=32)
    lathe(m, "LampShade", [(radius - 1, low), (radius * 0.68 - 1, high)], sides=32, inside=True)
    for r, z in ((radius, low), (radius * 0.68, high)):
        m.ring("CreamCloth", (0, 0, z), (0, 0, 1), r - 0.5, 1.5, 32, 6)
    m.ball("Bulb", (0, 0, height - shade * 0.5), (7, 7, 9), 12, 8)
    return m


def beanbag(rng):
    """160 across and 82 high, with somebody's dent in it."""
    m = Model()
    bumps = bumpy(rng, 0.07)

    def sag(d):
        # Flat where it sits, fullest near the floor, with a seat pressed into the front.
        flat = min(1.0, 0.42 / max(0.42, -d[2])) if d[2] < 0 else 1.0
        return bumps(d) * flat * (1.0 - 0.20 * max(0.0, d[2] * 0.75 + d[0] * 0.66) ** 3)

    m.ball("ToyRed", (0, 0, 32), (80, 80, 54), 32, 20, sag)
    m.ball("ToyYellow", (-8, 0, 83), (7, 7, 4), 10, 5)
    return m


# ---------------------------------------------------------------------------
# Things kids throw
# ---------------------------------------------------------------------------

def plushie():
    """A teddy, 44 x 40 x 46. Faces -Y."""
    m = Model()
    fur, pale = "BlushCloth", "CreamCloth"
    m.ball(fur, (0, 0, 14), (12.5, 11, 14), 16, 10)
    m.ball(pale, (0, -5.5, 14), (8, 7, 9.5), 14, 8)
    m.ball(fur, (0, -1, 33), (12, 11, 11), 16, 10)
    m.ball(pale, (0, -10.5, 30), (5.6, 5.4, 4.6), 12, 7)
    m.ball("Ink", (0, -15.6, 32), (2.2, 1.6, 1.6), 8, 5)
    for side in (-1, 1):
        m.ball(fur, (side * 10, 1, 42), (4.8, 3, 4.6), 12, 7)
        m.ball(pale, (side * 10, -0.8, 42), (2.9, 2, 2.8), 10, 6)
        m.ball("Ink", (side * 4.6, -10.8, 35.5), (1.5, 1.2, 1.8), 8, 5)
        m.ball(fur, (side * 15.5, -4, 18), (6.4, 6, 8.5), 12, 7)
        m.ball(fur, (side * 9, -11, 5.5), (6, 9, 5.6), 12, 7)
        m.ball(pale, (side * 9, -19, 5.5), (3.8, 1.4, 3.6), 10, 6)
    return m


def toy_block():
    """40 cm of wooden block, with a ring, a dot or a star on every side."""
    m = Model()
    m.box("Oak", (0, 0, 20), (39, 39, 39), bevel=2.5)
    for n, (axis, slot) in enumerate((((1, 0, 0), "ToyRed"), ((-1, 0, 0), "ToyBlue"), ((0, 1, 0), "ToyYellow"), ((0, -1, 0), "ToyGreen"), ((0, 0, 1), "ToyRed"))):
        at = lambda out: tuple(c + a * out for c, a in zip((0, 0, 20), axis))
        if n % 2:
            m.tube(slot, [at(19), at(20.2)], 11, 24)
        else:
            m.ring(slot, at(19.4), axis, 10.5, 2.6, 24, 8, squash=0.5)
            m.tube(slot, [at(19), at(20)], 4, 16)
    return m


def football():
    """A soccer ball, 42 across."""
    m = Model()
    golden = (1 + math.sqrt(5)) / 2
    spots = [unit(v) for s in (-1, 1) for t in (-golden, golden) for v in ((0, s, t), (s, t, 0), (t, 0, s))]
    sides, rows, skin = 40, 26, {"Trim": [], "Ink": []}
    point = lambda i, j: (lambda lat, a: (math.cos(lat) * math.cos(a), math.cos(lat) * math.sin(a), math.sin(lat)))(-math.pi / 2 + math.pi * i / rows, 2 * math.pi * j / sides)
    for i in range(rows):
        for j in range(sides):
            a, b, c, d = point(i, j), point(i, j + 1), point(i + 1, j + 1), point(i + 1, j)
            for tri in ((a, b, c), (a, c, d)):
                middle = unit(tuple(sum(p[k] for p in tri) for k in range(3)))
                slot = "Ink" if max(dot(middle, s) for s in spots) > 0.945 else "Trim"
                skin[slot].append(tuple((p[0] * 21, p[1] * 21, 21 + p[2] * 21) for p in tri))
    for slot, triangles in skin.items():
        m.faces(slot, triangles)
        # Shade it as one ball, across both colours.
        m.slots[slot] = [[(p, unit((p[0], p[1], p[2] - 21))) for p, _ in triangle] for triangle in m.slots[slot]]
    return m


def shampoo():
    """18 x 18 x 44."""
    m = Model()
    lathe(m, "ToyBlue", [(0.1, 0), (8.4, 0), (9, 2), (9, 27), (7.5, 32), (4, 35), (0.1, 35)], sides=20)
    lathe(m, "CreamCloth", [(9.15, 8), (9.15, 22)], sides=20)
    lathe(m, "Enamel", [(0.1, 35), (4.6, 35), (4.6, 39), (2, 39.5), (2, 42), (0.1, 42)], sides=14)
    m.box("Enamel", (3, 0, 42.6), (11, 5, 2.6), bevel=1.2)
    return m


def chandelier():
    """A wagon wheel with eight milk glass cups, 260 across. Hangs from z = 0 down to -468."""
    m = Model()
    lathe(m, "Brass", [(0.1, -9), (6, -9), (20, -4), (20, 0)], sides=20)
    m.tube("DarkSteel", [(0, 0, -4), (0, 0, -330)], 2.6, 8)
    m.ball("Brass", (0, 0, -330), (8, 8, 8), 14, 8)
    m.ring("Walnut", (0, 0, -440), (0, 0, 1), 120, 8, 36, 8)
    m.ring("DarkSteel", (0, 0, -440), (0, 0, 1), 127, 2.6, 36, 6)
    m.tube("Walnut", [(0, 0, -456), (0, 0, -424)], 15, 16)
    m.ball("Brass", (0, 0, -458), (8, 8, 10), 14, 8)
    for n in range(4):
        x, y = math.cos(math.pi * n / 2), math.sin(math.pi * n / 2)
        m.tube("DarkSteel", [(0, 0, -332), (118 * x, 118 * y, -432)], 1.8, 6)
        m.box("Walnut", (60 * x, 60 * y, -440), (112, 9, 9), yaw=90 * n)
    for n in range(8):
        x, y = 120 * math.cos(math.pi * (n + 0.5) / 4), 120 * math.sin(math.pi * (n + 0.5) / 4)
        m.tube("Brass", [(x, y, -433), (x, y, -424)], [7, 10], 12)
        lathe(m, "OpalGlass", [(8, -424), (16, -414), (19, -398), (17, -382), (9, -376), (0.1, -375)], (x, y, 0), 14)
    return m


def ceiling_dome():
    """A flush light, 124 across. Hangs from z = 0 down to -35."""
    m = Model()
    lathe(m, "Brass", [(50, -9), (60, -9), (62, -5), (62, 0)], sides=32)
    lathe(m, "OpalGlass", [(0.1, -30), (18, -29), (34, -25), (46, -18), (54, -8)], sides=32)
    m.ball("Brass", (0, 0, -31), (4, 4, 4), 10, 6)
    return m


def lantern(drop, size=1.0):
    """A six-sided lantern on a rod, 56 x 84 at size 1. Hangs from z = 0; its cap is at -drop."""
    m = Model()
    corners = [add(mul(u, math.cos(math.pi * n / 3)), mul(v, math.sin(math.pi * n / 3))) for u, v in (across((0.0, 0.0, -1.0)),) for n in range(6)]
    at = lambda corner, reach, down: (corner[0] * reach * size, corner[1] * reach * size, -drop - down * size)
    lathe(m, "Brass", [(0.1, -8), (5, -8), (15, -4), (15, 0)], sides=18)
    m.tube("DarkSteel", [(0, 0, -4), (0, 0, -drop)], 1.8 * size, 8)
    m.tube("DarkSteel", [(0, 0, -drop), (0, 0, -drop - 15 * size)], [5 * size, 28 * size], 6)
    m.tube("OpalGlass", [(0, 0, -drop - 15 * size), (0, 0, -drop - 74 * size)], [22 * size, 17 * size], 6)
    for corner in corners:
        m.tube("DarkSteel", [at(corner, 23, 14), at(corner, 18, 75)], 1.5 * size, 6)
    m.tube("DarkSteel", [(0, 0, -drop - 73 * size), (0, 0, -drop - 79 * size)], [20 * size, 16 * size], 6)
    m.ball("Brass", (0, 0, -drop - 81 * size), (3.6 * size,) * 3, 10, 6)
    return m


def pillow():
    """56 x 56 x 22."""
    m = Model()
    cushion(m, "RoseCloth", (0, 0, 11), (25, 25, 11), 5.0, pinch=0.5)
    m.ball("CreamCloth", (0, 0, 21.6), (2.6, 2.6, 1.2), 10, 5)
    return m


def alarm_clock():
    """24 x 14 x 22, with bells. Faces -Y."""
    m = Model()
    m.tube("ToyRed", [(0, -5, 10.5), (0, 5, 10.5)], 8.6, 26)
    m.ring("Brass", (0, -5, 10.5), (0, 1, 0), 8.4, 0.9, 26, 8)
    m.tube("Enamel", [(0, -5, 10.5), (0, -5.4, 10.5)], 7.6, 24)
    m.box("Ink", (0, -5.8, 13), (0.9, 0.5, 5))
    m.box("Ink", (1.8, -5.8, 10.5), (4, 0.5, 0.9))
    for side in (-1, 1):
        m.ball("Brass", (side * 5.6, 0, 18.6), (4, 3.6, 2.8), 14, 7)
        m.tube("Brass", [(side * 5, 0, 4), (side * 7.4, 0, 0)], 1, 8)
    m.tube("Brass", [(-4, 0, 20.6), (0, 0, 22), (4, 0, 20.6)], 0.7, 6)
    return m


def mug():
    """16 x 16 x 18, and Mom has not had it yet."""
    m = Model()
    lathe(m, "Enamel", [(0.1, 0), (6.4, 0), (7, 1), (7, 18), (6.3, 18)], (1, 0, 0), 22)
    lathe(m, "Enamel", [(6.3, 14), (6.3, 18)], (1, 0, 0), 22, inside=True)
    m.tube("Walnut", [(1, 0, 14), (1, 0, 14.6)], 6.3, 20)
    m.tube("Enamel", [(-5.6, 0, 15), (-8.8, 0, 13), (-8.8, 0, 7), (-5.6, 0, 4.5)], 1.1, 8)
    m.tube("ToyRed", [(1, 0, 5), (1, 0, 9)], 7.1, 22, caps=False)
    return m


# ---------------------------------------------------------------------------
# Garden
# ---------------------------------------------------------------------------

def grass(rng):
    """A tuft of lawn, about 13 cm high and 40 across."""
    m = Model()
    out = m.slots.setdefault("GrassBlade", [])
    for _ in range(13):
        a, reach = rng.uniform(0, 6.283), rng.uniform(0, 19)
        x, y, turn, tall = reach * math.cos(a), reach * math.sin(a), rng.uniform(0, 6.283), rng.uniform(8, 15)
        sx, sy = 0.95 * math.cos(turn), 0.95 * math.sin(turn)
        lean = (rng.uniform(-5, 5), rng.uniform(-5, 5))
        tip = (x + lean[0], y + lean[1], tall)
        # Lit like the ground it grows from, so it blends in from afar.
        up = unit((lean[0] * 0.03, lean[1] * 0.03, 1.0))
        left, right = (x - sx, y - sy, -1.0), (x + sx, y + sy, -1.0)
        out.append([(left, up), (right, up), (tip, up)])
        out.append([(right, up), (left, up), (tip, up)])
    return m


def models():
    return {
        "SM_Ottoman": ottoman(), "SM_FrontLoader": washer(), "SM_FrontDoor": front_door(), "SM_VenetianBlind": blind(),
        "SM_DrapeLong": drape(526, 290), "SM_DrapeShort": drape(384, 236), "SM_CurtainRod": curtain_rod(), "SM_CerealBox": cereal_box(), "SM_CrateLow": crate(52, 2),
        "SM_CrateTall": crate(100, 4), "SM_ToyChest": toy_chest(), "SM_FloorLamp": lamp(225, 36, 54, 27), "SM_TableLamp": lamp(68, 28, 34, 12.5),
        "SM_Beanbag": beanbag(random.Random(21)), "SM_Plushie": plushie(), "SM_ToyBlock": toy_block(), "SM_Football": football(),
        "SM_Shampoo": shampoo(), "SM_Pillow": pillow(), "SM_AlarmClock": alarm_clock(), "SM_Mug": mug(), "SM_GrassTuft": grass(random.Random(22)),
        "SM_FrontDoorFrame": front_door_frame(), "SM_FrontDoorLeaf": front_door_leaf(), "SM_Chandelier": chandelier(), "SM_CeilingDome": ceiling_dome(),
        "SM_FoyerLantern": lantern(650, 1.5), "SM_HallLantern": lantern(90, 1.3), "SM_PorchLantern": lantern(16),
    }


if __name__ == "__main__":
    build_and_import(models(), FOLDER, "HouseMeshes")
