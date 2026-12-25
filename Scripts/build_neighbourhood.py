"""What the windows of /Game/House/L_House look out at: an evening sky, two streets with their lamps, neighbours who are at home,
and woods and hills all the way round, so that the lawn never just ends.

enclose_house.py calls build(). Nobody gets here, so nothing is solid, casts a shadow or takes part in the bounced light, and
every kind of thing is one instanced draw in the single material M_HouseSuburb. The models come from create_yard_meshes.py.
Everything placed is tagged `HouseVista`.

MomsSlipper.Map.WindowsAndSkyboxAudit looks out of every window.
"""

import math
import random

import unreal as ue

import build_second_floor as kit
from build_second_floor import span
from build_yard_and_basement import YARD

TAG = "HouseVista"
SKY_LABEL = "Evening sky"
SKY_RADIUS = 380000.0
GRASS = -6.0
# (from, to) across each street, and where the drives cross the pavement on our side.
FRONT_STREET, SIDE_STREET = (-6100.0, -5200.0), (8600.0, 9500.0)
FRONT_DRIVE, SIDE_DRIVE = (1760.0, 2240.0), (1760.0, 3040.0)
FAR = 90000.0
KERB, PAVEMENT = 20.0, 240.0
MIDDLE = (0.0, 1500.0)
WOODS, HILLS = 15200.0, 52000.0

# (model, x, y, yaw). At yaw 0 a house faces the street in front of ours.
HOUSES = (
    ("A", -9900, -8250, 180), ("C", -6100, -8330, 180), ("B", -2300, -8200, 180), ("A", 1850, -8260, 180), ("C", 6050, -8340, 180),
    ("B", 11650, -3800, -90), ("A", 11700, 700, -90), ("C", 11680, 5000, -90), ("B", 11640, 9000, -90),
    ("C", 7150, -2550, 90), ("B", 7180, 5250, 90),
    ("A", -7650, -350, 0), ("B", -11700, -200, 0),
    ("B", -9800, 8900, 180), ("A", -5300, 9000, 180), ("C", -1150, 8850, 180), ("A", 3700, 8980, 180), ("B", 6400, 9150, 180),
)
# Where the garage of each model stands along its front, and how far back.
GARAGES = {"A": (1655.0, -550.0), "B": (-1375.0, -670.0), "C": (-1775.0, -510.0)}
# The big old trees around the garden, from the model that stands in it: (x, y, yaw, scale).
OLD_TREES = (
    (-1700, -3300, 60, 1.0), (-3500, -4300, 210, 1.15), (150, -7000, 130, 1.1), (-4500, 1900, 20, 1.15), (-4300, 4300, 260, 1.0), (-2790, -860, 20, 0.62),
    (5980, 700, 80, 0.85), (4700, -2500, 40, 0.9), (3300, -4100, 120, 1.05), (5900, 7100, 300, 1.0), (8000, 1300, 10, 0.8), (-2300, 6050, 70, 1.05), (2100, 6350, 190, 0.95),
)
TREES = (
    (-7700, -4300), (-10300, -4500), (-12800, -4400), (-3700, -7100), (-7900, -7000), (3900, -7050), (8100, -7250), (-12000, -7300), (-3900, -9900), (3700, -10000),
    (10400, -1400), (10350, 2900), (10300, 7100), (13400, -1200), (13500, 3000), (6200, 7600), (-5400, -1700), (-9700, 1900), (-5300, 5500),
    (-7300, 6700), (-3200, 10400), (900, 10500), (5300, 10300), (-12900, 3300), (-13000, 7000), (5200, -4500),
)
# Runs of fence and hedge: (from x, from y, to x, to y).
FENCES = ((-13000, 6550, 5900, 6550), (-5250, -1500, -5250, 6550), (-9850, -300, -9850, 6550), (-3520, -10300, -3520, -7450), (3800, -10300, 3800, -7450))
HEDGES = ((-9800, -4850, -5700, -4850), (-7900, -6480, -5100, -6480), (-3300, -6480, -700, -6480), (3700, -6480, 5700, -6480), (9880, -1500, 9880, 1300), (9880, 3400, 9880, 6200),
          (6300, 6600, 8300, 6600))


def is_ready():
    return kit.ASSETS.does_asset_exist(f"{YARD}/SM_NeighbourHouseA") and kit.ASSETS.does_asset_exist("/Game/House/Materials/T_DuskClouds")


def at(x, y, z=GRASS, yaw=0.0, scale=1.0):
    return ue.Transform(location=ue.Vector(x, y, z), rotation=ue.Rotator(yaw=yaw), scale=ue.Vector(*scale) if isinstance(scale, tuple) else ue.Vector(scale, scale, scale))


def scatter(label, model, places, material=None):
    many = kit.instanced(f"Neighbourhood | {label}", kit.load(model if model.startswith("/") else f"{YARD}/{model}"), material, places, channels=kit.CHANNELS_DOWN)
    leave_out_of_bounces(many)
    return many


def leave_out_of_bounces(part):
    for name in ("affect_dynamic_indirect_lighting", "affect_distance_field_lighting", "can_ever_affect_navigation"):
        part.set_editor_property(name, False)


def along(runs, step):
    """A piece every `step` from one end of each run to the other, turned the way it goes."""
    for x0, y0, x1, y1 in runs:
        length, yaw = math.hypot(x1 - x0, y1 - y0), math.degrees(math.atan2(y1 - y0, x1 - x0))
        count = max(1, round(length / step))
        for n in range(count):
            t = (n + 0.5) / count
            yield x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, yaw, length / count / step


def build_streets(m):
    """Asphalt, and a kerb and a pavement on either side."""
    def slab(label, along_x, line, side, u0, u1, d0, d1, top, material):
        near, far = sorted((line + side * d0, line + side * d1))
        leave_out_of_bounces(span(f"Neighbourhood | {label}", *((u0, u1, near, far) if along_x else (near, far, u0, u1)), GRASS - 20, top, material,
                                  channels=kit.CHANNELS_DOWN, shadow=False).static_mesh_component)

    south, north = FRONT_STREET
    west, east = SIDE_STREET
    slab("Street", True, south, 1, -FAR, west, 0, north - south, GRASS + 3, m["Asphalt"])
    slab("Street", False, west, 1, -FAR, FAR, 0, east - west, GRASS + 3.5, m["Asphalt"])
    corner = west - KERB - PAVEMENT
    for along_x, line, side, runs in ((True, north, 1, ((-FAR, FRONT_DRIVE[0]), (FRONT_DRIVE[1], west))), (True, south, -1, ((-FAR, west),)),
                                      (False, west, -1, ((-FAR, south - KERB), (north + KERB, SIDE_DRIVE[0]), (SIDE_DRIVE[1], FAR))), (False, east, 1, ((-FAR, FAR),))):
        for a, b in runs:
            slab("Kerb", along_x, line, side, a, b, 0, KERB, GRASS + 15, m["Sidewalk"])
            slab("Pavement", along_x, line, side, a, min(b, corner) if along_x else b, KERB, KERB + PAVEMENT, GRASS + 13, m["Sidewalk"])
    # A broken line down the middle, as far as anybody can make it out.
    dash = (3.0, 0.14, 0.04)
    lines = [at(-14600 + 700 * n, (south + north) / 2, GRASS + 3.4, 0.0, dash) for n in range(33)]
    lines += [at((west + east) / 2, -13000 + 700 * n, GRASS + 3.9, 90.0, dash) for n in range(40)]
    scatter("Road marking", "/Engine/BasicShapes/Cube", lines, m["WhitePaint"])


def build_houses(m):
    for kind in "ABC":
        scatter(f"House {kind}", f"SM_NeighbourHouse{kind}", [at(x, y, GRASS, yaw) for model, x, y, yaw in HOUSES if model == kind])
    drives = []
    for kind, x, y, yaw in HOUSES:
        across, front = GARAGES[kind]
        c, s, out = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), front - 800.0
        drives.append(at(x + across * c - out * s, y + across * s + out * c, GRASS + 1.5, yaw, (6.8, 16.0, 0.05)))
    scatter("Drive", "/Engine/BasicShapes/Cube", drives, m["Sidewalk"])


def build_lamps():
    """They stand on both pavements in turn, with the arm over the road."""
    south, north = FRONT_STREET
    west, east = SIDE_STREET
    out = KERB + 60
    lamps = [at(-13200 + 3000 * n, south - out, GRASS + 12, 180.0) for n in range(8)] + [at(-11700 + 3000 * n, north + out, GRASS + 12, 0.0) for n in range(7)]
    lamps += [at(east + out, -3600 + 3000 * n, GRASS + 12, -90.0) for n in range(5)] + [at(west - out, -2100 + 3000 * n, GRASS + 12, 90.0) for n in (0, 1, 2, 3)]
    scatter("Street lamp", "SM_StreetLamp", lamps)


def build_greenery():
    dice = random.Random(530)
    scatter("Old tree", "SM_Tree", [at(x, y, GRASS, yaw, scale) for x, y, yaw, scale in OLD_TREES])
    scatter("Tree", "SM_SuburbTree", [at(x, y, GRASS, dice.uniform(0, 360), dice.uniform(0.72, 1.12)) for x, y in TREES])
    scatter("Fence", "SM_SuburbFence", [at(x, y, GRASS, yaw, (stretch, 1.0, 1.0)) for x, y, yaw, stretch in along(FENCES, 1200.0)])
    scatter("Hedge", "SM_SuburbHedge", [at(x, y, GRASS, yaw, (stretch, 1.0, 1.0)) for x, y, yaw, stretch in along(HEDGES, 600.0)])


def ring(radius, step, dice, spread):
    """Places on a circle around the house that follow it round."""
    count = round(2.0 * math.pi * radius / step)
    for n in range(count):
        angle = 2.0 * math.pi * n / count
        out = radius + dice.uniform(-spread, spread)
        yield MIDDLE[0] + out * math.cos(angle), MIDDLE[1] + out * math.sin(angle), math.degrees(angle) + 90.0


def build_horizon():
    """Woods behind the last houses, open only where the streets run through, and hills behind the woods."""
    dice = random.Random(531)
    street, side = sum(FRONT_STREET) / 2, sum(SIDE_STREET) / 2
    woods = [at(x, y, GRASS - 30, yaw + dice.choice((0, 180)), (1.0, 1.0, dice.uniform(0.85, 1.25))) for x, y, yaw in ring(WOODS, 2700.0, dice, 500.0)
             if not (x < 0 and abs(y - street) < 1700) and not abs(x - side) < 1700]
    # Where a street leaves, the woods close behind it further out.
    woods += [at(x, y, GRASS - 30, yaw, (1.25, 1.0, 1.35)) for x, y, yaw in ((-24500, -7600, 90), (-24500, -3500, 90), (7000, -24500, 0), (11200, -24500, 0), (7000, 26500, 0), (11200, 26500, 0))]
    scatter("Woods", "SM_Treeline", woods)
    scatter("Hills", "SM_Hill", [at(x, y, -200.0, yaw + 180.0, (1.0, 1.0, dice.uniform(1.5, 2.3))) for x, y, yaw in ring(HILLS, 9000.0, dice, 5000.0)])


def build_sky(m):
    """A ball around everything. M_HouseDuskSky paints it by direction, so it needs no detail."""
    ball = kit.box(SKY_LABEL, (*MIDDLE, 0.0), (2 * SKY_RADIUS,) * 3, m["DuskSky"], mesh=kit.SPHERE, channels=kit.CHANNELS_ALL, shadow=False)
    leave_out_of_bounces(ball.static_mesh_component)


def build(m):
    kit.use_tag(TAG, "Neighbourhood")
    kit.clear_previous()
    build_streets(m)
    build_houses(m)
    build_lamps()
    build_greenery()
    build_horizon()
    build_sky(m)
