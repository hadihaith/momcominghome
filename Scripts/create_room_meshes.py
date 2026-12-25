"""Models the millwork and the small things that make a room look lived in, for furnish_rooms.py.

Original geometry, made with the modeller in create_yard_meshes.py and imported to /Game/House/Furniture/Crafted next to the furniture
from create_house_meshes.py. Each material slot is named after a finish in house_materials.py. The house is built at about 1.9 times
life size, and so is everything here: a baseboard of 26 cm stands for one of 13.7 cm.

Millwork has its back on the wall at y = 0, faces -Y and is 100 long around x = 0, ready to be stretched along a wall. Everything
that hangs has its back at y = 0 as well. The rest stands on z = 0 and faces -Y.

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_room_meshes.py
    python Scripts/create_room_meshes.py --obj-only
"""

import math
from pathlib import Path
import random
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from create_house_meshes import FOLDER, cushion, lathe
from create_yard_meshes import Model, build_and_import, triangulate

BASEBOARD_HIGH, CROWN_HIGH, CROWN_DEEP, RAIL_HIGH = 26.0, 23.0, 19.0, 10.0
# The top of the chair rail: 95 cm in a house of ordinary size.
WAINSCOT = 180.0
PANEL_HIGH = WAINSCOT - RAIL_HIGH - BASEBOARD_HIGH + 2.0
# A flight of stairs is five panels long, and this is how much it climbs per centimetre. Its skirting reaches this far above the line
# that the risers stand on, and covers the ends of the steps.
RAKE_WIDE, RAKE_SLOPE, SKIRT_HIGH = 110.0, 350.0 / 550.0, 58.0
RAKE_PANEL_HIGH = WAINSCOT - RAIL_HIGH - SKIRT_HIGH + 2.0


# ---------------------------------------------------------------------------
# Millwork
# ---------------------------------------------------------------------------

def moulding(outline):
    """A profile of (out from the wall, up), counter-clockwise, drawn out along the wall."""
    m = Model()
    ends = [[(x, -out, up) for out, up in outline] for x in (-50.0, 50.0)]
    m.grid("TrimPaint", ends[::-1])
    for a, b, c in triangulate(outline):
        for x, corners in ((-50.0, (a, b, c)), (50.0, (a, c, b))):
            m.faces("TrimPaint", [tuple((x, -outline[i][0], outline[i][1]) for i in corners)], smooth=False)
    return m


def baseboard():
    """With a quarter round along the floor."""
    top = BASEBOARD_HIGH
    return moulding([(0, 0), (5.4, 0), (5.2, 1.5), (4.6, 2.7), (3.6, 3.4), (3.6, top - 7), (3.1, top - 6.2), (2.3, top - 5.6), (2.2, top - 4.2),
                     (1.8, top - 2.2), (1.0, top - 0.8), (0.4, top), (0, top)])


def crown():
    """Hangs from the ceiling at z = 0: a bead, a cove and a lip."""
    cove = [(3.6 + 12.4 * (1 - math.cos(a)), -CROWN_HIGH + 4.6 + 14.6 * math.sin(a)) for a in (math.pi / 2 * n / 7 for n in range(8))]
    return moulding([(0, -CROWN_HIGH), (1.6, -CROWN_HIGH), (3.0, -CROWN_HIGH + 1.2), (3.0, -CROWN_HIGH + 3.4), *cove,
                     (CROWN_DEEP - 1.6, -3.4), (CROWN_DEEP, -2.2), (CROWN_DEEP, 0.4), (0, 0.4)])


def chair_rail():
    """Its top is at z = 0."""
    return moulding([(0, -RAIL_HIGH), (2.9, -RAIL_HIGH), (3.6, -8.6), (3.8, -6.4), (5.6, -4.4), (6.8, -3.2), (7.0, -1.4), (6.2, -0.2), (5.4, 0), (0, 0)])


def wainscot_panel(wide=100.0, slope=0.0, high=PANEL_HIGH):
    """One shaker panel in its frame, standing on the baseboard. On the stairs it leans along with the steps."""
    m = Model()
    front, field, half = 2.8, 0.9, wide / 2

    def ring(stile, low, top, out):
        return [(u, -out, v + slope * u) for u, v in ((-half + stile, low), (half - stile, low), (half - stile, high - top), (-half + stile, high - top))]

    edge, inner, sunk = ring(0, 0, 0, front), ring(7, 9, 10, front), ring(9.2, 11.2, 12.2, field)
    for outside, inside in ((edge, inner), (inner, sunk), (ring(0, 0, 0, 0), edge)):
        for n in range(4):
            k = (n + 1) % 4
            m.quad("TrimPaint", outside[n], outside[k], inside[k], inside[n])
    m.quad("TrimPaint", *sunk)
    return m


def stair_skirt(slope):
    """The board along the wall that the steps end against, one panel wide."""
    m = Model()
    half = RAKE_WIDE / 2
    rows = [[(u, -out, v + slope * u) for u in (-half, half)] for out, v in ((3.4, -14), (3.4, SKIRT_HIGH - 4), (2.2, SKIRT_HIGH - 1.2), (0.6, SKIRT_HIGH), (0, SKIRT_HIGH))]
    m.grid("TrimPaint", rows, closed_u=False)
    return m


# ---------------------------------------------------------------------------
# By the front door
# ---------------------------------------------------------------------------

def console_table():
    """210 x 52 x 148, with a drawer and a shelf."""
    m = Model()
    m.box("Walnut", (0, 0, 145), (210, 52, 6), bevel=3)
    m.box("TrimPaint", (0, 1, 131), (190, 42, 22), bevel=1)
    for x in (-46, 46):
        m.box("TrimPaint", (x, -21, 131), (82, 3, 16), bevel=1)
        m.ball("Brass", (x, -24.5, 131), (3, 3, 3), 10, 6)
    for x in (-88, 88):
        for y in (-16, 17):
            m.box("TrimPaint", (x, y, 60), (9, 9, 120), bevel=1.5)
    m.box("Walnut", (0, 1, 34), (186, 42, 5), bevel=2)
    return m


def key_bowl():
    """34 across, with the keys that Mom is always looking for."""
    m = Model()
    lathe(m, "MintPaint", [(0.1, 0), (7, 0), (8, 1.5), (14, 6), (17, 12), (16.2, 12.4)], sides=24)
    lathe(m, "Enamel", [(0.1, 3), (12, 6), (16.2, 12.4)], sides=24, inside=True)
    m.ring("Brass", (2, -2, 8), (0.3, 0.2, 1), 4.6, 0.6, 16, 6)
    for turn, slot in ((20, "Brass"), (75, "Steel"), (140, "Brass")):
        a = math.radians(turn)
        x, y = 2 + 9 * math.cos(a), -2 + 9 * math.sin(a)
        m.box(slot, (x, y, 8.6), (11, 2.2, 0.8), yaw=turn, pitch=8)
        m.tube(slot, [(2 + 4 * math.cos(a), -2 + 4 * math.sin(a), 7.6), (2 + 4 * math.cos(a), -2 + 4 * math.sin(a), 8.6)], 2.8, 10)
    m.ball("ToyRed", (-7, 5, 8.5), (3, 3, 3), 10, 6)
    return m


def coat(m, slot, x, y, turn, long):
    """A coat on a peg, seen from outside: shoulders, folds and two sleeves."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))

    def at(u, v, z):
        return (x + u * c - v * s, y + u * s + v * c, z)

    rows, sides = [], 20
    for t, wide, deep in ((0, 3, 3), (0.05, 13, 8), (0.14, 21, 10), (0.5, 22, 11), (0.85, 26, 13), (1, 28, 14)):
        rows.append([at((wide + 1.6 * t * math.sin(5 * a)) * math.cos(a), (deep + 2.2 * t * math.sin(5 * a)) * math.sin(a), 232 - long * t)
                     for a in (2 * math.pi * j / sides for j in range(sides))])
    m.grid(slot, rows[::-1])
    m.fan(slot, rows[-1][::-1])
    for side in (-1, 1):
        m.tube(slot, [at(side * 15, 0, 214), at(side * 25, -4, 185), at(side * 27, -7, 214 - long * 0.62)], [8, 7.5, 6.5], 10)
    m.ring(slot, at(0, 0, 227), (0, 0, 1), 8, 3.2, 14, 6)


def coat_rack():
    """A turned stand of 275 with the family's coats, a hat and a scarf. 95 across."""
    m = Model()
    lathe(m, "Walnut", [(0.1, 14), (6.5, 14), (7, 24), (5, 34), (4.2, 120), (5.4, 180), (4, 200), (4.4, 262), (6.5, 266), (4, 274), (0.1, 276)], sides=16)
    for n in range(4):
        a = math.radians(45 + 90 * n)
        c, s = math.cos(a), math.sin(a)
        m.tube("Walnut", [(3 * c, 3 * s, 26), (24 * c, 24 * s, 14), (44 * c, 44 * s, 3.4)], [4.5, 4, 3.4], 10)
        m.tube("Walnut", [(3 * c, 3 * s, 236), (17 * c, 17 * s, 240), (25 * c, 25 * s, 256)], [3, 2.6, 2.2], 8)
        m.ball("Brass", (25.5 * c, 25.5 * s, 258), (3.4, 3.4, 3.4), 10, 6)
    coat(m, "Felt", 17, -17, 45, 150)
    coat(m, "MustardCloth", -17, -17, -45, 112)
    coat(m, "BlueCloth", 14, 18, -45, 128)
    lathe(m, "Walnut", [(24, 262), (22, 263), (12, 264), (12, 276), (9, 280), (0.1, 281)], (-18, 18, 0), 20)
    return m


def umbrella_stand():
    """A 44 x 92 ceramic drum with three umbrellas; 165 high."""
    m = Model()
    lathe(m, "MintPaint", [(0.1, 0), (18, 0), (20, 3), (19, 40), (21, 84), (22, 88), (20, 90)], sides=26)
    lathe(m, "Ink", [(0.1, 60), (18.6, 60), (20, 90)], sides=26, inside=True)
    for z in (22, 66):
        m.ring("Brass", (0, 0, z), (0, 0, 1), 19.8 if z < 40 else 20.8, 1.2, 26, 6)
    for (x, y), (tx, ty), slot in (((-6, 4), (-15, 5), "ToyRed"), ((7, 5), (14, 11), "BlueCloth"), ((1, -7), (5, -15), "ToyYellow")):
        at = lambda t: (x + (tx - x) * t, y + (ty - y) * t, 12 + 128 * t)
        m.tube(slot, [at(0.1), at(0.55), at(0.86), at(0.92)], [2, 5.4, 6.4, 2], 10)
        m.tube("Walnut", [at(0.9), at(1.06), at(1.14)], 1.5, 8)
        x1, y1, z1 = at(1.14)
        m.tube("Walnut", [(x1 + 5 - 5 * math.cos(b), y1, z1 + 6 * math.sin(b)) for b in (math.pi * n / 6 for n in range(8))], 1.7, 8)
    return m


def shoe(m, slot, x, y, turn, sole="CreamCloth", size=1.0):
    """A sneaker of 40 cm, pointing to -Y before it is turned."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    at = lambda u, v, z: (x + (u * c - v * s) * size, y + (u * s + v * c) * size, z * size)
    plan = ((-20, 5.0), (-17, 7.2), (-10, 8.0), (0, 6.6), (10, 6.4), (16, 6.0), (19, 4.0))
    ring = [(w, v) for v, w in plan] + [(-w, v) for v, w in plan[::-1]]
    low, high = [at(u, v, 0) for u, v in ring], [at(u, v, 4.2) for u, v in ring]
    m.grid(sole, [low, high])
    m.fan(sole, low[::-1])
    m.fan(sole, high)
    tops = {-20: 6.0, -17: 9.0, -10: 11.0, 0: 15.0, 10: 18.5, 16: 19.5, 19: 18.0}
    rows = [[at(w * 0.94 * math.cos(b), v, 4 + (tops[v] - 4) * math.sin(b)) for b in (math.pi * n / 10 for n in range(11))] for v, w in plan]
    m.grid(slot, rows[::-1], closed_u=False)
    for n in range(3):
        v, z = -8 + 5 * n, 12.2 + 2.2 * n
        m.tube(sole, [at(-3.6, v, z), at(0, v - 0.4, z + 0.9), at(3.6, v, z)], 0.7, 6)
    m.ball("Ink", at(0, 12.5, 18.0), (4.4 * size, 5.2 * size, 1.6 * size), 10, 5)


def shoes_kicked_off():
    """One on its way to the closet, the other one not."""
    m = Model()
    shoe(m, "ToyRed", -14, 0, 14)
    shoe(m, "ToyRed", 18, 10, -58)
    return m


def shoes_side_by_side():
    m = Model()
    shoe(m, "BlueCloth", -10, 0, 3)
    shoe(m, "BlueCloth", 10, 1, -4)
    return m


def wellies():
    """A pair of rubber boots, 44 x 42 x 58."""
    m = Model()
    for side in (-1, 1):
        x = side * 11.5
        m.tube("ToyYellow", [(x, 8, 5), (x, 8, 26), (x, 9, 55)], [8.2, 7.6, 9.6], 16)
        m.ring("ToyRed", (x, 9, 55), (0, 0, 1), 9.2, 1.5, 18, 6)
        m.tube("Ink", [(x, 9, 54.6), (x, 9, 55.4)], 8.8, 16)
        m.ball("ToyYellow", (x, -4, 8), (8.4, 15, 8), 14, 8)
        m.box("Ink", (x, -1, 1.6), (17, 36, 3.2), bevel=7.5)
    return m


def portrait():
    """A family portrait in a 76 x 96 frame: Mom, two kids and the slipper."""
    m = Model()
    for x, z, wide, high in ((-34.5, 48, 7, 96), (34.5, 48, 7, 96), (0, 3.5, 62, 7), (0, 92.5, 62, 7)):
        m.box("Walnut", (x, -2.4, z), (wide, 4.8, high), bevel=1)
    m.box("CreamCloth", (0, -0.8, 48), (64, 1.6, 84))
    m.box("MintPaint", (0, -1.8, 50), (50, 0.6, 68))

    def person(x, foot, tall, body, hair):
        m.plate(body, [(x - tall * 0.17, foot), (x + tall * 0.17, foot), (x + tall * 0.10, foot + tall * 0.62), (x - tall * 0.10, foot + tall * 0.62)], "y", -2.9, -1.9)
        for n, (slot, radius, up) in enumerate(((hair, 0.17, 0.80), ("BlushCloth", 0.135, 0.76))):
            m.tube(slot, [(x, -1.9, foot + tall * up), (x, -3.0 - 0.5 * n, foot + tall * up)], tall * radius, 18)

    person(-3, 18, 58, "RoseCloth", "Walnut")
    person(-17, 18, 32, "ToyYellow", "Oak")
    person(14, 18, 36, "ToyBlue", "Walnut")
    m.box("ToyRed", (9, -3.6, 45), (9, 1.4, 3.6), pitch=24, bevel=0.6)
    return m


# ---------------------------------------------------------------------------
# Living room
# ---------------------------------------------------------------------------

def fiddle_fig(rng):
    """A fiddle-leaf fig of 330 in a wicker planter, 170 across."""
    m = Model()
    lathe(m, "Oak", [(0.1, 0), (29, 0), (33, 6), (35, 30), (33, 52), (34, 56), (30, 57)], sides=26)
    for n in range(6):
        m.ring("Oak", (0, 0, 7 + 8 * n), (0, 0, 1), 33.6 + 1.6 * math.sin(math.pi * n / 5), 1.7, 26, 6)
    m.tube("Walnut", [(0, 0, 48), (0, 0, 50)], 30.5, 20)
    stems = (((0, 0, 48), (4, -3, 130), (-6, 2, 215), (0, 6, 300)), ((2, 2, 60), (20, 12, 130), (38, 16, 190), (44, 10, 250)), ((-2, 0, 70), (-20, -14, 140), (-34, -20, 205)))
    leaves = []
    for stem in stems:
        m.tube("Walnut", stem, [3.4, 2.8, 2.2, 1.4][:len(stem)], 8)
        for n in range(8 if len(stem) == 4 else 6):
            t = 0.36 + 0.64 * n / (7 if len(stem) == 4 else 5)
            k = min(int(t * (len(stem) - 1)), len(stem) - 2)
            f = t * (len(stem) - 1) - k
            leaves.append((tuple(a + (b - a) * f for a, b in zip(stem[k], stem[k + 1])), n * 2.4 + rng.uniform(-0.3, 0.3), rng.uniform(0.85, 1.15)))
    outline = ((0, 0), (0.10, 0.5), (0.24, 0.72), (0.42, 0.62), (0.62, 0.95), (0.82, 0.86), (1.0, 0))
    for (x, y, z), turn, size in leaves:
        c, s, long, rows = math.cos(turn), math.sin(turn), 46 * size, []
        for t, w in outline:
            reach, lift = 4 + long * t, 16 * math.sin(math.pi * 0.62 * t) + 4 * t
            half = 14 * size * w
            rows.append([(x + reach * c - e * half * s, y + reach * s + e * half * c, z + lift + 3.4 * abs(e)) for e in (-1, 0, 1)])
        for flip in (1, -1):
            m.grid("LeafGreen", rows[::flip], closed_u=False)
    return m


def sofa_blanket():
    """A knitted throw over the back of the sofa, 92 wide. The top of the sofa's back is at z = 0, y = 0 and its front at -Y."""
    m = Model()
    path = [(24, -27), (23.5, -14), (21, -3), (12, 1.4), (0, 2.2), (-12, 1.4), (-19, -4), (-21.5, -14), (-23, -36), (-26, -60)]
    rows, steps = [], 16
    for k, (y, z) in enumerate(path):
        t = k / (len(path) - 1)
        rows.append([(46 * u + 3 * math.sin(5 * t + 2 * u), y + (0.9 if y > 0 else -0.9) * (1 + math.sin(9 * u + 4 * t)), z + 0.6 * math.sin(8 * u) + (0 if 0 < k < 9 else 3 * math.sin(4 * u)))
                     for u in (-1 + 2 * j / steps for j in range(steps + 1))])
    m.grid("BlanketKnit", rows[::-1], closed_u=False)
    m.grid("BlanketKnit", [[(x, y * 0.985, z - 0.8) for x, y, z in row] for row in rows], closed_u=False)
    for row, down in ((rows[0], -1), (rows[-1], -1)):
        for x, y, z in row:
            m.tube("CreamCloth", [(x, y, z + 1), (x * 1.01, y, z + 7 * down)], [0.9, 0.5], 5)
    return m


def games_console():
    """A 62 x 40 x 13 box of games with its pad, for the television stand."""
    m = Model()
    m.box("Ink", (0, 0, 6), (58, 36, 10), bevel=2.5)
    m.box("Slate", (0, -1, 11.8), (54, 32, 1.6), bevel=2)
    m.box("DarkSteel", (-6, -18.4, 6), (30, 1, 1.6))
    m.box("LedBlue", (21, -18.4, 6), (5, 1, 1.4))
    for x in (-24, 24):
        m.box("Ink", (x, 0, 0.6), (6, 28, 1.2))
    return m


def games_pad():
    """34 x 24 x 8."""
    m = Model()
    m.box("Trim", (0, 0, 4), (24, 12, 5), bevel=4)
    for side in (-1, 1):
        m.ball("Trim", (side * 11, -4, 3.6), (5.4, 8.6, 3.6), 12, 7)
        m.tube("Ink", [(side * 5, -2, 6), (side * 5, -2, 8)], [1.6, 2.2], 10)
    for n, slot in enumerate(("ToyRed", "ToyYellow", "ToyGreen", "ToyBlue")):
        a = math.pi / 2 * n
        m.ball(slot, (10 + 2.2 * math.cos(a), 2 + 2.2 * math.sin(a), 6.8), (1.1, 1.1, 0.8), 8, 4)
    m.box("Ink", (-10, 2, 6.8), (5, 1.6, 0.8))
    m.box("Ink", (-10, 2, 6.8), (1.6, 5, 0.8))
    return m


# ---------------------------------------------------------------------------
# Kitchen
# ---------------------------------------------------------------------------

def counter_run():
    """The cabinet between the sink and the stove: 172 wide, 196 deep, 150 high. Its back is on the wall."""
    m = Model()
    m.box("TrimPaint", (0, -94, 78), (172, 176, 128), bevel=0.5)
    m.box("Ink", (0, -96, 7), (168, 164, 14))
    m.box("ButcherBlock", (0, -98, 146), (172, 196, 8), bevel=1.5)
    for x in (-43, 43):
        m.box("TrimPaint", (x, -183, 60), (80, 3, 84), bevel=1)
        m.box("TrimPaint", (x, -185, 60), (58, 2, 62), bevel=1)
        m.box("TrimPaint", (x, -183, 121), (80, 3, 28), bevel=1)
        for z in (88, 121):
            m.tube("Brass", [(x - 9, -189, z), (x + 9, -189, z)], 1.4, 8)
            for end in (-8, 8):
                m.tube("Brass", [(x + end, -184, z), (x + end, -189, z)], 1, 6)
    return m


def counter_ledge():
    """What closes the gap behind the stove or the sink: 100 wide, 52 deep, 150 high."""
    m = Model()
    m.box("TrimPaint", (0, -25, 71), (100, 50, 142))
    m.box("ButcherBlock", (0, -26, 146), (100, 52, 8), bevel=0.5)
    return m


def kettle():
    """A whistling kettle, 40 x 30 x 40."""
    m = Model()
    lathe(m, "ToyRed", [(0.1, 0), (13, 0), (15, 2), (15.4, 9), (13, 17), (8, 22), (0.1, 23)], sides=24)
    lathe(m, "Steel", [(0.1, 0.1), (13.2, 0.1), (15.2, 2.2), (15.3, 3.6)], sides=24)
    m.ball("Ink", (0, 0, 25), (2.8, 2.8, 2.8), 10, 6)
    m.tube("ToyRed", [(12, 0, 11), (19, 0, 17), (23, 0, 22)], [4, 3, 2.2], 12)
    m.tube("Steel", [(22.6, 0, 21.5), (24.6, 0, 23.8)], 2.5, 12)
    m.tube("Ink", [(-12.5, 0, 16), (-14, 0, 28), (-6, 0, 37), (6, 0, 37), (12.5, 0, 27), (11.5, 0, 17)], 1.6, 8)
    return m


def knife_block():
    """26 x 36 x 44, out of reach. In theory."""
    m = Model()
    m.plate("Walnut", [(-14, 0), (15, 0), (15, 13), (-2, 31), (-14, 20)], "x", -11, 11)
    for x in (-6, 0, 6):
        for step in (0, 1):
            y, z = -7.2 + 6 * step - 1.4, 26 + 5.2 * step - 0.6
            m.tube("Ink", [(x, y, z), (x, y - 8.8, z + 9.4)], 1.5, 8)
            m.tube("Steel", [(x, y, z), (x, y - 1.6, z + 1.7)], 1.8, 8)
    return m


def dish_rack():
    """62 x 44 x 32, with plates and a cup drying in it."""
    m = Model()
    m.box("Steel", (0, 0, 1.2), (62, 44, 2.4), bevel=3)
    for z, reach in ((5, 0.96), (15, 1.0)):
        ring = [(sx * 28 * reach, sy * 19 * reach, z) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        m.tube("Steel", ring + ring[:1], 0.8, 6, caps=False)
    for n in range(9):
        x = -24 + 6 * n
        m.tube("Steel", [(x, -18, 5), (x, -18, 15)], 0.55, 5)
        m.tube("Steel", [(x, 18, 5), (x, 18, 15)], 0.55, 5)
        m.tube("Steel", [(x, -18, 5), (x, 18, 5)], 0.55, 5)
    for n, slot in enumerate(("Enamel", "MintPaint", "Enamel", "ToyYellow")):
        x = -21 + 6 * n
        m.tube(slot, [(x, 2, 18), (x + 1, 2, 18), (x + 1.8, 2, 18.2)], [9, 13, 13.4], 22)
    for x, slot in ((9, "ToyBlue"), (20, "ToyRed")):
        m.tube(slot, [(x, -6, 5.6), (x, -6, 16)], [4.8, 4.2], 14)
    m.tube("Steel", [(14, 9, 6), (14, 9, 18)], 5, 14)
    for x, y, tall in ((12, 8, 28), (15, 10, 31), (14, 6, 27)):
        m.tube("Steel", [(x, y, 8), (x + 1, y, tall)], 0.6, 6)
        m.ball("Steel", (x + 1, y, tall), (1.8, 0.8, 2.8), 8, 5)
    return m


def fruit_bowl():
    """46 across and 30 high."""
    m = Model()
    lathe(m, "Oak", [(0.1, 0), (9, 0), (9.6, 2), (16, 6), (22, 14), (21, 14.6)], sides=26)
    lathe(m, "Oak", [(0.1, 4), (15, 8), (21, 14.6)], sides=26, inside=True)
    dent = lambda d: 1.0 - 0.18 * max(0.0, d[2]) ** 6
    for x, y, z, r, slot in ((-9, -5, 14, 7.6, "ToyRed"), (6, -9, 14, 7.4, "Carton"), (9, 6, 14, 7.6, "ToyGreen"), (-6, 9, 14, 7.4, "Carton"), (0, 0, 20, 7.6, "ToyRed")):
        m.ball(slot, (x, y, z), (r, r, r * 0.94), 14, 9, dent)
        m.tube("Walnut", [(x, y, z + r * 0.76), (x + 0.8, y, z + r * 0.76 + 3)], 0.5, 5)
    for n in range(3):
        m.tube("ToyYellow", [(-13 + 3 * n, -12, 15.5 + n), (-6 + 3 * n, -13 - n, 20 + n), (4 + 3 * n, -11 - n, 21 + n), (12 + 2 * n, -5 - n, 18 + n)], [0.9, 2.5, 2.5, 0.9], 8)
    return m


def fridge_art(kind):
    """A kid's drawing, 40 x 50, under two magnets."""
    m = Model()
    m.box("CreamCloth", (0, -0.3, 25), (40, 0.6, 50))

    def blob(slot, x, z, r, sides=16):
        m.tube(slot, [(x, -0.5, z), (x, -1.0, z)], r, sides)

    if kind == "house":
        m.box("ToyGreen", (0, -0.8, 5), (38, 0.4, 7))
        m.box("ToyBlue", (-6, -0.9, 17), (18, 0.4, 17))
        m.plate("ToyRed", [(-18, 25.5), (6, 25.5), (-6, 36)], "y", -1.2, -0.7)
        m.box("ToyYellow", (-6, -1.2, 13), (5, 0.4, 9))
        blob("ToyYellow", 13, 41, 4.6)
        for n in range(8):
            a = math.pi / 4 * n
            m.tube("ToyYellow", [(13 + 6 * math.cos(a), -0.8, 41 + 6 * math.sin(a)), (13 + 8 * math.cos(a), -0.8, 41 + 8 * math.sin(a))], 0.45, 5)
    else:
        for x, tall, slot in ((-11, 34, "ToyRed"), (3, 20, "ToyBlue"), (13, 16, "ToyGreen")):
            m.tube(slot, [(x, -0.8, 9), (x, -0.8, 5 + tall * 0.7)], 0.8, 6)
            for side in (-1, 1):
                m.tube(slot, [(x, -0.8, 9), (x + side * 3.4, -0.8, 3)], 0.7, 6)
                m.tube(slot, [(x, -0.8, 4 + tall * 0.55), (x + side * 4.6, -0.8, 4 + tall * 0.42 + side)], 0.7, 6)
            m.ring(slot, (x, -0.8, 5 + tall * 0.7 + 3.6), (0, 1, 0), 3.4, 0.6, 18, 6)
        m.box("Carton", (-3.6, -0.9, 5 + 34 * 0.5), (5, 0.6, 2.4), pitch=24)
    for x, slot in ((-15, "ToyRed" if kind == "house" else "ToyYellow"), (15, "ToyBlue")):
        m.tube(slot, [(x, -0.6, 47), (x, -2.6, 47)], [3, 2.4], 14)
    return m


def fridge_magnets():
    """Eight letters' worth of colour, 62 x 34. Nobody has spelled anything yet."""
    m = Model()
    for n, (x, z, slot) in enumerate(((-26, 6, "ToyRed"), (-14, 20, "ToyBlue"), (-6, 4, "ToyYellow"), (4, 26, "ToyGreen"), (10, 10, "ToyRed"), (20, 24, "ToyYellow"),
                                      (26, 6, "ToyBlue"), (-24, 29, "ToyGreen"))):
        if n % 3 == 0:
            m.ring(slot, (x, -1.2, z), (0, 1, 0), 3.4, 1.2, 14, 6)
        elif n % 3 == 1:
            m.box(slot, (x, -1.2, z), (2.4, 2.4, 9))
            m.box(slot, (x + 1.6, -1.2, z - 3.4), (5, 2.4, 2.4))
        else:
            m.box(slot, (x, -1.2, z), (2.4, 2.4, 9), pitch=16)
            m.box(slot, (x, -1.2, z), (7, 2.4, 2.2))
    return m


def placemat():
    """50 x 36, with a fork, a knife and a plate waiting for dinner."""
    m = Model()
    m.box("BlueCloth", (0, 0, 0.4), (50, 36, 0.8), bevel=3)
    lathe(m, "Enamel", [(0.1, 0.8), (8, 0.8), (12.4, 2.4), (12.2, 2.9), (8, 1.5), (0.1, 1.4)], sides=26)
    m.box("Steel", (-17, 0, 1.2), (1.2, 18, 0.7), bevel=0.4)
    m.box("Steel", (-17, 9.5, 1.2), (3.2, 6, 0.7), bevel=0.6)
    m.box("Steel", (17, 0, 1.2), (1.4, 24, 0.7), bevel=0.4)
    return m


def high_chair():
    """86 x 92 x 188, with a tray and what is left of lunch."""
    m = Model()
    for x in (-1, 1):
        for y, lean in ((-1, -1), (1, 1)):
            m.tube("Oak", [(x * 38, y * 40, 0), (x * 25, y * 22, 104)], 3.4, 10)
        m.tube("Oak", [(x * 33, -33, 40), (x * 33, 33, 40)], 2.4, 8)
        m.tube("Oak", [(x * 25, 22, 102), (x * 24, 29, 186)], 3, 10)
        m.tube("Oak", [(x * 25, 24, 136), (x * 25, -26, 134)], 2.6, 8)
        m.tube("Oak", [(x * 25, -22, 104), (x * 25, -24, 134)], 2.4, 8)
    m.tube("Oak", [(-33, -33, 40), (33, -33, 40)], 2.4, 8)
    m.box("Oak", (0, -30, 62), (56, 20, 4), bevel=2)
    m.box("Oak", (0, 0, 104), (56, 50, 5), bevel=4)
    cushion(m, "MintCloth", (0, 0, 109.5), (24, 22, 4.5), 5.0, sides=24, rows=8)
    for z in (146, 164, 181):
        m.box("Oak", (0, 26.5 + (z - 146) * 0.07, z), (46, 3, 11), bevel=1)
    m.box("Trim", (0, -34, 138), (72, 36, 4), bevel=9)
    lathe(m, "ToyYellow", [(0.1, 140), (6, 140), (10, 146), (9.2, 146.2), (5.6, 141.6), (0.1, 141.4)], (-12, -36, 0), 20)
    m.tube("ToyRed", [(16, -36, 140), (16, -36, 150)], [4, 4.6], 14)
    m.tube("ToyBlue", [(16, -36, 150), (16, -36, 152)], [4.8, 4.2], 14)
    for x, y in ((2, -28), (8, -43), (-26, -26)):
        m.ball("Carton", (x, y, 140.8), (1.6, 1.4, 1), 8, 5)
    return m


# ---------------------------------------------------------------------------
# Bedrooms and bathrooms
# ---------------------------------------------------------------------------

def open_toy_chest(rng):
    """A planked chest, 230 x 116 x 92, too full to close. Its lid leans against the wall behind it."""
    m = Model()
    for n in range(3):
        z = 8 + 26 * n + 13
        for side in (-1, 1):
            m.box("BluePaint", (0, side * 54, z), (218, 6, 24.4), bevel=1)
            m.box("BluePaint", (side * 108, 0, z), (6, 104, 24.4), bevel=1)
    for x in (-108, 108):
        for y in (-53, 53):
            m.box("Trim", (x, y, 45), (12, 12, 90), bevel=2)
    m.box("BluePaint", (0, 0, 7), (212, 104, 5))
    m.box("ToyYellow", (0, 62, 124), (226, 6, 78), bevel=2)
    m.box("Slate", (0, 0, 62), (210, 102, 4))
    slots = ("ToyRed", "ToyYellow", "ToyBlue", "ToyGreen", "RoseCloth", "MustardCloth")
    for n in range(26):
        x, y, r = rng.uniform(-88, 88), rng.uniform(-36, 36), rng.uniform(9, 15)
        z = 66 + r * 0.6 + 20 * (1 - (x / 100) ** 2) * (1 - (y / 60) ** 2)
        if n % 3 == 0:
            m.box(slots[n % 6], (x, y, z), (r * 1.7, r * 1.7, r * 1.7), yaw=rng.uniform(0, 90), pitch=rng.uniform(-30, 30), bevel=1.5)
        else:
            m.ball(slots[n % 6], (x, y, z), (r, r, r), 14, 8)
    for x, y, z in ((-52, -8, 88), (46, 12, 90)):
        m.ball("BlushCloth", (x, y, z), (14, 12, 14), 16, 9)
        m.ball("BlushCloth", (x, y - 2, z + 20), (12, 11, 11), 16, 9)
        m.ball("CreamCloth", (x, y - 11.5, z + 18), (5.4, 4.4, 4.2), 10, 6)
        for side in (-1, 1):
            m.ball("BlushCloth", (x + side * 9, y, z + 29), (4.6, 3, 4.6), 10, 6)
            m.ball("Ink", (x + side * 4.4, y - 11.6, z + 23), (1.4, 1.2, 1.7), 8, 5)
    for x, slot in ((-64, "ToyRed"), (0, "ToyYellow"), (64, "ToyGreen")):
        m.tube(slot, [(x, -56, 47), (x, -59, 47)], 14, 20)
        m.tube("Trim", [(x, -58.5, 47), (x, -60, 47)], 9, 20)
    return m


def night_light():
    """A glowing moon in a socket, 18 x 7 x 26. Hangs around z = 0."""
    m = Model()
    m.box("Trim", (0, -0.8, 0), (15, 1.6, 22), bevel=1.5)
    m.box("Trim", (0, -3.2, -2), (8, 5, 9), bevel=1.5)
    outer = [(9 * math.cos(a), 9 * math.sin(a)) for a in (math.radians(50 + 260 * n / 14) for n in range(15))]
    inner = [(3.6 + 7 * math.cos(a), 7 * math.sin(a)) for a in (math.radians(78 + 204 * n / 14) for n in range(15))]
    rows = [[(x, y, 3 + z) for x, z in line] for line, y in ((inner, -4.6), (inner, -7.0), (outer, -7.0), (outer, -4.6))]
    m.grid("NightGlow", rows, closed_u=False)
    m.grid("NightGlow", rows[::-1], closed_u=False)
    return m


def step_stool():
    """70 x 62 x 46: two steps up to the sink."""
    m = Model()
    for x in (-30, 30):
        m.plate("MintPaint", [(-28, 0), (28, 0), (28, 41), (-1, 41), (-1, 20), (-28, 20)][:3] + [(2, 41)], "x", x - 2.5, x + 2.5)
        m.plate("MintPaint", [(-28, 0), (6, 0), (6, 20), (-28, 20)], "x", x - 2.4, x + 2.4)
    m.box("Oak", (0, 14, 43.5), (70, 32, 5), bevel=2.5)
    m.box("Oak", (0, -16, 21.5), (70, 30, 4.4), bevel=2.5)
    m.box("Oak", (0, 26, 26), (56, 3, 18))
    for x in (-18, 0, 18):
        m.tube("ToyYellow", [(x, 14, 45.8), (x, 14, 46.6)], 5, 14)
    return m


def folded_laundry():
    """A wicker basket of 104 x 70 with a stack of folded washing; 78 high."""
    m = Model()
    rows = []
    for z, wide, deep in ((0, 42, 26), (3, 44, 28), (24, 48, 31), (46, 51, 34), (49, 52, 35), (49, 48, 31)):
        rows.append([((abs(math.cos(a)) ** 0.55) * math.copysign(wide, math.cos(a)), (abs(math.sin(a)) ** 0.55) * math.copysign(deep, math.sin(a)), z)
                     for a in (2 * math.pi * j / 32 for j in range(32))])
    m.grid("Oak", rows)
    m.fan("Oak", rows[0][::-1])
    for z, k in ((8, 0.92), (17, 0.95), (26, 0.975), (35, 1.0)):
        ring = [(x * k, y * k, z) for x, y, _ in rows[3]]
        m.tube("Oak", ring + ring[:1], 1.5, 6, caps=False)
    for side in (-1, 1):
        m.tube("Walnut", [(side * 51, -10, 46), (side * 55, -6, 56), (side * 55, 6, 56), (side * 51, 10, 46)], 1.8, 8)
    m.box("CreamCloth", (0, 0, 42), (92, 58, 4))
    for (x, y), pile in (((-22, 0), ("BlueCloth", "CreamCloth", "RoseCloth")), ((22, 0), ("CreamCloth", "MustardCloth", "CreamCloth", "BlushCloth"))):
        for n, slot in enumerate(pile):
            cushion(m, slot, (x + (n % 2) * 1.4, y - (n % 2), 48 + 7.6 * n), (20, 25, 4.6), 7.0, sides=24, rows=8)
    return m


def towel_bar():
    """130 wide with two hanging towels, 14 deep and 92 high. The bar is at z = 0."""
    m = Model()
    m.tube("Brass", [(-62, -9, 0), (62, -9, 0)], 1.7, 10)
    for side in (-1, 1):
        m.tube("Brass", [(side * 62, 0, 0), (side * 62, -9, 0)], 1.7, 10)
        m.tube("Brass", [(side * 62, 0, 0), (side * 62, -1.4, 0)], 4.6, 14)
        m.ball("Brass", (side * 64, -9, 0), (2.6, 2.6, 2.6), 10, 6)
    for x, wide, front, back, slot in ((-28, 50, 86, 60, "Terry"), (30, 42, 62, 44, "RoseCloth")):
        path = [(-6.4, -back), (-6.4, -4), (-7.2, 0.8), (-9, 2.2), (-10.9, 0.8), (-11.8, -4), (-12.2, -front * 0.6), (-12.6, -front)]
        rows = [[(x + wide * (u - 0.5), y + 0.5 * math.sin(9 * u + z * 0.03) * min(1.0, -z / 30 if z < 0 else 0.0), z) for u in (j / 10 for j in range(11))] for y, z in path]
        m.grid(slot, rows[::-1], closed_u=False)
        m.grid(slot, [[(px, py + 0.7, pz) for px, py, pz in row] for row in rows], closed_u=False)
        m.box("CreamCloth", (x, -12.8, -front + 9), (wide - 1, 0.8, 3.4))
    return m


def toilet_roll():
    """20 x 16 x 24, hung the right way round."""
    m = Model()
    m.box("Brass", (0, -0.8, 6), (22, 1.6, 6), bevel=1)
    for side in (-1, 1):
        m.tube("Brass", [(side * 9.6, -1, 6), (side * 9.6, -9, 0)], 1, 8)
    m.tube("Brass", [(-9.6, -9, 0), (9.6, -9, 0)], 1, 8)
    m.tube("CreamCloth", [(-7.6, -9, 0), (7.6, -9, 0)], 6.6, 22)
    m.tube("Carton", [(-7.8, -9, 0), (7.8, -9, 0)], 2.4, 14)
    m.box("CreamCloth", (0, -15.7, -7), (15, 0.5, 14))
    return m


def book(cover):
    """7 thick, 24 deep and 32 high, spine to -Y."""
    m = Model()
    for x in (-3, 3):
        m.box(cover, (x, 0, 16), (1, 24, 32))
    m.box(cover, (0, -11.6, 16), (7, 1.2, 32), bevel=0.5)
    m.box("CreamCloth", (0, 0.4, 16), (5.4, 22.4, 30.4))
    m.box("Brass", (0, -12.4, 25), (5, 0.4, 2))
    return m


def small_block(color):
    """A painted toy block of 20 cm with a dot on every side."""
    m = Model()
    m.box(color, (0, 0, 10), (19.6, 19.6, 20), bevel=1.3)
    for axis in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1)):
        m.tube("CreamCloth", [tuple(c + v * out for c, v in zip((0, 0, 10), axis)) for out in (9.7, 10.3)], 5.4, 14)
    return m


def models():
    return {
        "SM_Baseboard": baseboard(), "SM_Crown": crown(), "SM_ChairRail": chair_rail(), "SM_WainscotPanel": wainscot_panel(),
        "SM_WainscotRakeUp": wainscot_panel(RAKE_WIDE, RAKE_SLOPE, RAKE_PANEL_HIGH), "SM_WainscotRakeDown": wainscot_panel(RAKE_WIDE, -RAKE_SLOPE, RAKE_PANEL_HIGH),
        "SM_StairSkirtUp": stair_skirt(RAKE_SLOPE), "SM_StairSkirtDown": stair_skirt(-RAKE_SLOPE),
        "SM_ConsoleTable": console_table(), "SM_KeyBowl": key_bowl(), "SM_CoatRack": coat_rack(), "SM_UmbrellaStand": umbrella_stand(),
        "SM_ShoesKickedOff": shoes_kicked_off(), "SM_Shoes": shoes_side_by_side(), "SM_Wellies": wellies(), "SM_FamilyPortrait": portrait(),
        "SM_FiddleFig": fiddle_fig(random.Random(41)), "SM_SofaBlanket": sofa_blanket(), "SM_GamesConsole": games_console(), "SM_GamesPad": games_pad(),
        "SM_CounterRun": counter_run(), "SM_CounterLedge": counter_ledge(), "SM_Kettle": kettle(), "SM_KnifeBlock": knife_block(),
        "SM_DishRack": dish_rack(), "SM_FruitBowl": fruit_bowl(), "SM_FridgeArtHouse": fridge_art("house"), "SM_FridgeArtFamily": fridge_art("family"),
        "SM_FridgeMagnets": fridge_magnets(), "SM_Placemat": placemat(), "SM_HighChair": high_chair(), "SM_OpenToyChest": open_toy_chest(random.Random(42)),
        "SM_NightLight": night_light(), "SM_StepStool": step_stool(), "SM_FoldedLaundry": folded_laundry(), "SM_TowelBar": towel_bar(),
        "SM_ToiletRoll": toilet_roll(), "SM_BookRed": book("ToyRed"), "SM_BookBlue": book("BluePaint"), "SM_BookGreen": book("MintPaint"),
        "SM_BookYellow": book("Mustard"), "SM_BlockRed": small_block("ToyRed"), "SM_BlockBlue": small_block("ToyBlue"), "SM_BlockYellow": small_block("ToyYellow"),
    }


if __name__ == "__main__":
    build_and_import(models(), FOLDER, "RoomMeshes")
