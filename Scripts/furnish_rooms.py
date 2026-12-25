"""Finishes the rooms of /Game/House/L_House: millwork along every wall, walls and floors of their own for each room, and the things
that a family leaves lying about.

It reads the walls from the level, so baseboards, chair rails and crowns end exactly where a doorway or a window begins. Every
profile is one instanced mesh per room, tagged `HouseTrim`, so that nothing is drawn behind a closed wall. Nothing bumps into it and
it casts no shadow. A wall stands between two rooms and has one material, so the side that wants another one gets a thin skin,
tagged `RoomSkin`. Props are tagged `RoomProp`.

Everything placed here has the tag `RoomFinish` and is rebuilt from scratch on every run. Run it after create_room_meshes.py,
enclose_house.py and upgrade_house_art.py, then settle_house.py, optimize_house_performance.py, solidify_props.py and
build_navigation.py. generate_house.py and refine_house_presentation.py call it themselves.

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/furnish_rooms.py -AllowCommandletRendering

MomsSlipper.Map.TrimMaterialsAndPropsAudit checks the result.
"""

from collections import namedtuple
import math
from pathlib import Path
import random
import re
import sys

import unreal as ue

if str(Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_second_floor as kit
import create_room_meshes as shapes
import enclose_house as shell
import house_materials
import upgrade_house_art as art
from tag_step_surfaces import tag_step_surfaces

TAG, TRIM, SKIN, PROP, LID = "RoomFinish", "HouseTrim", "RoomSkin", "RoomProp", shell.LID
CRAFTED = art.CRAFTED
DOWN, UP, HALL = kit.CHANNELS_DOWN, kit.CHANNELS_UP, kit.CHANNELS_HALL
RAIL, BASE = shapes.WAINSCOT, shapes.BASEBOARD_HIGH
SKIN_THICK = 0.5
# Tiny things and middling ones disappear at these distances.
TINY, MIDDLING = 1400.0, 3000.0

# ---------------------------------------------------------------------------
# The rooms
# ---------------------------------------------------------------------------

# A box between walls and what covers them. `accent` has the walls that differ, `tile` covers the lower part of all of them.
Room = namedtuple("Room", "name x0 x1 y0 y1 z0 z1 channels wall accent tile")
ROOMS = (
    Room("Great room", -1940, 1950, -1430, 1430, 0, 650, DOWN, "EggshellSageWall", {}, None),
    Room("Great room", -1940, 1950, -1430, 1430, 650, 1350, DOWN, "PlainPlasterWall", {}, None),
    Room("Hallway", -1940, 1950, 1530, 2000, 0, 650, DOWN, "HoneyStripeWall", {}, None),
    Room("Kids Bedroom", -1940, -600, 2100, 4380, 0, 650, DOWN, "BlueKidsWall", {"n": "StarryKidsWall"}, None),
    Room("Bathroom", -500, 600, 2100, 4380, 0, 650, DOWN, "MistBathWall", {}, "AquaSubwayTile"),
    Room("Master Bedroom", 700, 1950, 2100, 4380, 0, 650, DOWN, "RoseMasterWall", {"n": "TerracottaWall"}, None),
    Room("Stair hall", -3240, -2040, 1530, 2350, 0, 1350, HALL, "SageHallWall", {}, None),
    Room("Gallery", -1940, 1950, 1430, 2000, 700, 1350, UP, "SageHallWall", {}, None),
    Room("Playroom", -1940, -600, 2100, 4380, 700, 1350, UP, "ButterPlayWall", {"e": "MintStarWall"}, None),
    Room("Upstairs Bathroom", -500, 600, 2100, 4380, 700, 1350, UP, "BlushBathWall", {}, "PorcelainSubwayTile"),
    Room("Master Suite", 700, 1950, 2100, 4380, 700, 1350, UP, "LinenSuiteWall", {"n": "NavySuiteWall"}, None),
    Room("Laundry room", 700, 2000, 2100, 3650, -640, -70, UP, None, {}, "PorcelainSubwayTile"),
)
# The glazed bricks behind the sink and the stove, on the kitchen's east wall: (from, to, bottom, top).
BACKSPLASH = ((-582.0, -248.0, 146.0, 284.0), (-248.0, -72.0, 146.0, 420.0))

# Where millwork runs: a level piece of wall base between `x0..x1` and `y0..y1`, on the sides that are named.
Run = namedtuple("Run", "room x0 x1 y0 y1 floor channels sides panels")
RUNS = (
    Run("great room", -1940, 1950, -1430, 1430, 0, DOWN, "wesn", True), Run("hallway", -1940, 1950, 1530, 2000, 0, DOWN, "wesn", True),
    Run("kids' bedroom", -1940, -600, 2100, 4380, 0, DOWN, "wesn", False), Run("bathroom", -500, 600, 2100, 4380, 0, DOWN, "wesn", False),
    Run("master bedroom", 700, 1950, 2100, 4380, 0, DOWN, "wesn", False),
    Run("gallery", -1940, 1950, 1430, 2000, 700, UP, "wen", True), Run("playroom", -1940, -600, 2100, 4380, 700, UP, "wesn", False),
    Run("upstairs bathroom", -500, 600, 2100, 4380, 700, UP, "wesn", False), Run("master suite", 700, 1950, 2100, 4380, 700, UP, "wesn", False),
    # The stair hall: the foyer, the landing halfway and the one at the top.
    Run("stair hall", -2339, -2040, 1530, 2350, 0, HALL, "wesn", True), Run("stair hall", -3240, -2890, 1530, 2350, 350, HALL, "wesn", True),
    Run("stair hall", -2340, -2040, 1530, 1880, 700, HALL, "s", True),
)
# Free-standing walls, seen from outside: (room, x0, x1, y0, y1, floor, height, channels, sides).
BLOCKS = (("great room", 40, 140, 785, 1430, 0, 430, DOWN, "wes"),)
# Where a run stops for something in the way: (side, wall, from, to, what stops).
BREAKS = (
    ("s", -1430, 988, 1372, "base rail panel"), ("e", 1950, -582, -72, "rail panel"), ("n", 1430, -982, -712, "rail"), ("n", 1430, 38, 142, "base rail panel"),
    ("w", -2339, 1598, 1812, "base rail panel"),
)
# Posts that cover the corners that stick out into a room: room, x, y, floor, channels.
CORNERS = (("great room", 40, 785, 0, DOWN), ("great room", 140, 785, 0, DOWN), ("stair hall", -2340, 2000, 0, HALL), ("stair hall", -2890, 2000, 350, HALL),
           ("stair hall", -2890, 1880, 350, HALL))
# Crowns: (room, x0, x1, y0, y1, ceiling, channels, sides, whether it goes with the lid).
CROWNS = (
    ("hallway", -1940, 1950, 1530, 2000, 650, DOWN, "wesn", False), ("kids' bedroom", -1940, -600, 2100, 4380, 650, DOWN, "wesn", False),
    ("bathroom", -500, 600, 2100, 4380, 650, DOWN, "wesn", False), ("master bedroom", 700, 1950, 2100, 4380, 650, DOWN, "wesn", False),
    ("great room", -1940, 1950, -1430, 1402, 1350, DOWN, "wes", True), ("gallery", -1940, 1950, 1458, 2000, 1350, UP, "wen", True),
    ("playroom", -1940, -600, 2100, 4380, 1350, UP, "wesn", True), ("upstairs bathroom", -500, 600, 2100, 4380, 1350, UP, "wesn", True),
    ("master suite", 700, 1950, 2100, 4380, 1350, UP, "wesn", True), ("stair hall", -3240, -2040, 1530, 2350, 1350, HALL, "wesn", True),
)
# Flights of stairs along a wall: (foot, floor there, direction it climbs, wall, way out of the wall, whether it is panelled).
FLIGHTS = ((-2340.0, 0.0, -1, 2350.0, -1, True), (-2340.0, 0.0, -1, 2000.0, 1, True), (-2890.0, 350.0, 1, 1530.0, 1, True), (-2890.0, 350.0, 1, 1880.0, -1, False))
PANELS_PER_FLIGHT = 5

# What the floors are made of. The footstep sounds follow: tag_step_surfaces.py knows a carpet by its material.
FLOORS = {
    "Kids Bedroom | Floor": "OatmealCarpet", "Playroom | Floor": "SkyCarpet", "Master Bedroom | Floor": "CocoaCarpet", "Master Suite | Floor": "DoveCarpet",
    "Gallery | Floor": "HallCarpet", "Stair hall | Top landing": "HallCarpet", "Stair hall | Mid landing rug": "HallCarpet",
    "Bathroom | Floor": "BathCeramicTile", "Upstairs Bathroom | Floor": "BathCeramicTile", "Balcony | Wood deck": "CedarDeck",
}
# Everything with the first material gets the second one.
RESURFACED = {"MI_GarageSlab": "GarageConcrete", "MI_CellarFloor": "CellarConcrete", "MI_GarageWall": "GaragePlaster"}
# The gallery's carpet reaches from wall to wall now. The rest was plain boxes along the walls.
RETIRED = re.compile(r"^Gallery \| Runner rug$|^SecondFloorISM_\d+_Baseboard$|baseboard|\| Ceiling moulding", re.I)
# The lower edge of the pictures along the stairs, clear of the chair rail below them.
RAISED = {"Stair hall | Lower family photo 2": 470.0, "Stair hall | Upper family photo 1": 655.0, "Stair hall | Upper family photo 2": 800.0,
          "Stair hall | Upper family photo 3": 895.0}

# Solid, but it stands in the hallway, where it would push Mom's camera into her back.
CAMERA_FREE = {"Hallway Coat Rack"}

# Sides of a room: (axis that the wall runs along, which way the room lies, yaw of something that hangs there).
SIDES = {"w": ("y", 1, 90.0), "e": ("y", -1, -90.0), "s": ("x", 1, 180.0), "n": ("x", -1, 0.0)}


# ---------------------------------------------------------------------------
# Walls
# ---------------------------------------------------------------------------

Block = namedtuple("Block", "actor part low high lid")


def read_walls():
    """Every upright block that is part of the building, but not the ones from this script."""
    walls = []
    for actor in kit.ACTORS.get_all_level_actors():
        if not isinstance(actor, ue.StaticMeshActor) or actor.get_editor_property("hidden"):
            continue
        block = shell.Block.read(actor, actor.static_mesh_component, actor.get_actor_transform())
        label = actor.get_actor_label()
        if block and (block.is_wall or label in ("Stair hall | Cupboard face", "Room divider")):
            walls.append(Block(actor, actor.static_mesh_component, block.low, block.high, actor.actor_has_tag(LID)))
    return walls


def plane_of(side, x0, x1, y0, y1):
    return {"w": x0, "e": x1, "s": y0, "n": y1}[side]


def along_of(side, x0, x1, y0, y1):
    return (y0, y1) if side in "we" else (x0, x1)


def facing(walls, side, plane):
    """(from, to, bottom, top, block) of every wall whose face lies in this plane and looks into the room."""
    axis, out, _ = SIDES[side]
    across, along = ("xy".index("x" if axis == "y" else "y"), "xy".index(axis))
    found = []
    for wall in walls:
        face = wall.high[across] if out > 0 else wall.low[across]
        if abs(face - plane) < 1.6:
            found.append((wall.low[along], wall.high[along], wall.low[2], wall.high[2], wall))
    return found


def merged(spans):
    out = []
    for a, b in sorted(spans):
        if out and a <= out[-1][1] + 0.5:
            out[-1][1] = max(out[-1][1], b)
        else:
            out.append([a, b])
    return out


def stops(side, plane, what):
    return [(a, b) for s, at, a, b, kinds in BREAKS if s == side and abs(at - plane) < 1.6 and what in kinds.split()]


def minus(spans, cuts):
    for c0, c1 in cuts:
        spans = [piece for a, b in spans for piece in ((a, min(b, c0)), (max(a, c1), b)) if piece[1] - piece[0] > 0.5]
    return spans


def covered(faces, low, high, start, end):
    """Where the wall is there all the way from low to high, and which of its parts go with the lid."""
    cuts = sorted({start, end, *(x for f in faces for x in f[:2] if start < x < end)})
    spans, lid = [], []
    for a, b in zip(cuts, cuts[1:]):
        here = [f for f in faces if f[0] < b - 0.01 and f[1] > a + 0.01]
        z = low
        for bottom, top in sorted((f[2], f[3]) for f in here):
            if bottom <= z + 0.5:
                z = max(z, top)
        if z >= high - 0.5:
            spans.append((a, b))
            if any(f[4].lid and f[3] > low and f[2] < high for f in here):
                lid.append((a, b))
    return merged(spans), merged(lid)


# ---------------------------------------------------------------------------
# Batches
# ---------------------------------------------------------------------------

class Batch:
    """Collects pieces and places them as one instanced mesh per look and room."""

    def __init__(self, materials):
        self.materials, self.pieces = materials, {}

    def add(self, name, room, mesh, material, transform, channels, *, kind, lid=False, cull=0.0):
        self.pieces.setdefault((name, room, mesh, material, channels, kind, lid, cull), []).append(transform)

    def box(self, name, room, material, low, high, channels, *, kind, lid=False):
        middle, size = [(a + b) / 2 for a, b in zip(low, high)], [abs(b - a) / 100.0 for a, b in zip(low, high)]
        self.add(name, room, kit.CUBE.get_path_name(), material, ue.Transform(ue.Vector(*middle), ue.Rotator(), ue.Vector(*size)), channels, kind=kind, lid=lid)

    def place(self):
        for (name, room, mesh, material, channels, kind, lid, cull), transforms in self.pieces.items():
            many = kit.instanced(f"{name} | {room}{' lid' if lid else ''}", kit.load(mesh), self.materials[material] if material else None, transforms, channels=channels, cull=cull,
                                 tags=(kind, *((LID,) if lid else ())))
            many.set_editor_property("affect_distance_field_lighting", False)
            many.set_editor_property("can_ever_affect_navigation", False)
        return len(self.pieces), sum(len(t) for t in self.pieces.values())


def crafted(name):
    return f"{CRAFTED}/{name}"


# ---------------------------------------------------------------------------
# Skins and floors
# ---------------------------------------------------------------------------

def paint_walls(walls, batch, m):
    """Gives each wall the look of the room that sees most of it, and a skin on every face that wants another one."""
    wanted = {}
    for room in ROOMS:
        for side, (axis, out, _) in SIDES.items():
            plane, (start, end) = plane_of(side, *room[1:5]), along_of(side, *room[1:5])
            for a, b, bottom, top, wall in facing(walls, side, plane):
                a, b, bottom, top = max(a, start), min(b, end), max(bottom, room.z0), min(top, room.z1)
                if b - a < 1 or top - bottom < 1:
                    continue
                split = min(max(room.z0 + RAIL, bottom), top) if room.tile else bottom
                for material, low, high in ((room.tile, bottom, split), (room.accent.get(side, room.wall), split, top)):
                    if material and high - low > 0.5:
                        wanted.setdefault(id(wall), (wall, []))[1].append((material, room, axis, plane, out, a, b, low, high))
    skins = 0
    for wall, faces in wanted.values():
        area = {}
        for material, *_, a, b, low, high in faces:
            area[material] = area.get(material, 0.0) + (b - a) * (high - low)
        # Brick stays brick.
        own = None if wall.part.get_material(0).get_name() == "MI_CellarBlock" else max(area, key=area.get)
        if own and wall.part.get_material(0) != m[own]:
            wall.part.modify()
            wall.part.set_material(0, m[own])
        for material, room, axis, plane, out, a, b, low, high in faces:
            if material == own:
                continue
            near, far = sorted((plane - out * SKIN_THICK, plane + out * SKIN_THICK))
            box = ((near, a, low), (far, b, high)) if axis == "y" else ((a, near, low), (b, far, high))
            batch.box("Wall skin " + material, room.name.lower(), material, *box, room.channels, kind=SKIN, lid=wall.lid)
            skins += 1
    for a, b, low, high in BACKSPLASH:
        batch.box("Wall skin backsplash", "great room", "SubwayTile", (1950 - 1.6, a, low), (1950.4, b, high), DOWN, kind=SKIN)
    return skins


def lay_floors(actors, m):
    left = set(FLOORS)
    for actor in actors:
        label = actor.get_actor_label()
        if label in FLOORS:
            actor.static_mesh_component.modify()
            actor.static_mesh_component.set_material(0, m[FLOORS[label]])
            left.discard(label)
        for part in actor.get_components_by_class(ue.StaticMeshComponent):
            for slot, material in enumerate(part.get_materials()):
                name = material.get_name() if material else ""
                new = RESURFACED.get(name)
                # The runner on the stairs is the same carpet as the landing's.
                if label.startswith("SecondFloorISM") and name == "MI_PBR_HallRunner":
                    new = "HallCarpet"
                if new:
                    part.modify()
                    part.set_material(slot, m[new])
    if left:
        raise RuntimeError(f"Floors missing: {sorted(left)}")


# ---------------------------------------------------------------------------
# Millwork
# ---------------------------------------------------------------------------

def lay(batch, name, room, mesh, side, plane, a, b, z, channels, lid=False, tall=1.0):
    """A profile of 100 cm, stretched from a to b along a wall."""
    axis, _, yaw = SIDES[side]
    at = (plane, (a + b) / 2, z) if axis == "y" else ((a + b) / 2, plane, z)
    batch.add(name, room, crafted(mesh), None, ue.Transform(ue.Vector(*at), ue.Rotator(yaw=yaw), ue.Vector((b - a) / 100.0, 1.0, tall)), channels, kind=TRIM, lid=lid)


def run_along(batch, room, faces, side, plane, start, end, floor, channels, panels):
    spans, _ = covered(faces, floor + 1, floor + BASE, start, end)
    for a, b in minus(spans, stops(side, plane, "base")):
        lay(batch, "Trim baseboard", room, "SM_Baseboard", side, plane, a, b, floor, channels)
    if not panels:
        return
    low = floor + BASE - 2
    spans, lid = covered(faces, floor + RAIL - 12, floor + RAIL, start, end)
    for a, b in minus(spans, stops(side, plane, "rail")):
        lay(batch, "Trim chair rail", room, "SM_ChairRail", side, plane, a, b, floor + RAIL, channels, any(x < b and y > a for x, y in lid))
    # Below a window that reaches lower than the rail, the panels are lower too.
    tops = sorted({f[3] for f in faces if low + 40 < f[3] < floor + RAIL - 12}, reverse=True)
    done = []
    for top, high in ((floor + RAIL, shapes.PANEL_HIGH), *((t, t - 12 - low) for t in tops)):
        spans, lid = covered(faces, low, top - 1 if top < floor + RAIL else top, start, end)
        for a, b in minus(minus(spans, stops(side, plane, "panel")), done):
            if b - a < 26:
                continue
            count = max(1, round((b - a) / 100.0))
            for n in range(count):
                left, right = a + (b - a) * n / count, a + (b - a) * (n + 1) / count
                lay(batch, "Trim wainscot", room, "SM_WainscotPanel", side, plane, left, right, low, channels, any(x < right and y > left for x, y in lid), high / shapes.PANEL_HIGH)
        done += spans


def climb(batch, foot, floor, way, wall, out, panelled):
    """The skirting, the panels and the rail beside a flight of stairs. All of it leans along with the steps."""
    wide, yaw = shapes.RAKE_WIDE, 0.0 if out < 0 else 180.0
    # Seen from the front, a flight that climbs to the right goes up along the model's X.
    up = way * (1 if out < 0 else -1) > 0
    kind = "Up" if up else "Down"
    for n in range(PANELS_PER_FLIGHT):
        run = wide * (n + 0.5)
        at = ue.Vector(foot + way * run, wall, floor + shapes.RAKE_SLOPE * run)
        batch.add("Trim stair skirting", "stair hall", crafted(f"SM_StairSkirt{kind}"), None, ue.Transform(at, ue.Rotator(yaw=yaw)), HALL, kind=TRIM)
        if panelled:
            batch.add("Trim stair wainscot", "stair hall", crafted(f"SM_WainscotRake{kind}"), None, ue.Transform(at + ue.Vector(0, 0, shapes.SKIRT_HIGH - 2), ue.Rotator(yaw=yaw)), HALL,
                      kind=TRIM)
    if panelled:
        run = wide * PANELS_PER_FLIGHT
        angle = math.degrees(math.atan(shapes.RAKE_SLOPE))
        at = ue.Vector(foot + way * run / 2, wall, floor + shapes.RAKE_SLOPE * run / 2 + RAIL)
        batch.add("Trim chair rail", "stair hall", crafted("SM_ChairRail"), None,
                  ue.Transform(at, ue.Rotator(pitch=angle if up else -angle, yaw=yaw), ue.Vector((math.hypot(run, run * shapes.RAKE_SLOPE) + 5) / 100.0, 1, 1)), HALL, kind=TRIM)


def fit_millwork(walls, batch):
    for run in RUNS:
        for side in run.sides:
            plane, (start, end) = plane_of(side, *run[1:5]), along_of(side, *run[1:5])
            run_along(batch, run.room, facing(walls, side, plane), side, plane, start, end, run.floor, run.channels, run.panels)
    opposite = {"w": "e", "e": "w", "s": "n", "n": "s"}
    for room, x0, x1, y0, y1, floor, height, channels, sides in BLOCKS:
        for side in sides:
            plane, (start, end) = plane_of(side, x0, x1, y0, y1), along_of(side, x0, x1, y0, y1)
            inward = opposite[side]
            run_along(batch, room, facing(walls, inward, plane), inward, plane, start, end, floor, channels, True)
        batch.box("Trim corner", room, "Trim", (x0 - 7, y0 - 7, floor + height - 7), (x1 + 7, y1, floor + height + 0.6), channels, kind=TRIM)
    for room, x, y, floor, channels in CORNERS:
        batch.box("Trim corner", room, "Trim", (x - 5.6, y - 5.6, floor), (x + 5.6, y + 5.6, floor + RAIL + 0.5), channels, kind=TRIM)
    for flight in FLIGHTS:
        climb(batch, *flight)
    for room, x0, x1, y0, y1, ceiling, channels, sides, lid in CROWNS:
        for side in sides:
            plane, (start, end) = plane_of(side, x0, x1, y0, y1), along_of(side, x0, x1, y0, y1)
            spans, _ = covered(facing(walls, side, plane), ceiling - shapes.CROWN_HIGH, ceiling - 1, start, end)
            for a, b in spans:
                lay(batch, "Trim crown", room, "SM_Crown", side, plane, a, b, ceiling, channels, lid)


# ---------------------------------------------------------------------------
# Props
# ---------------------------------------------------------------------------

# (label, model, place, yaw, whether it is in the way, channels). Models face -Y at yaw 0. Things in the way are solid.
STANDING = (
    # By the front door.
    ("Foyer console table", "SM_ConsoleTable", (1662, -1397, 0), 180, True, DOWN),
    ("Foyer key bowl", "SM_KeyBowl", (1610, -1396, 148), 200, False, DOWN),
    ("Foyer umbrella stand", "SM_UmbrellaStand", (1524, -1398, 0), 20, True, DOWN),
    ("Foyer coat rack", "SM_CoatRack", (812, -1366, 0), 180, False, DOWN),
    ("Foyer kicked-off shoes", "SM_ShoesKickedOff", (952, -1262, 0), 150, False, DOWN),
    ("Foyer tidy shoes", "SM_Shoes", (1424, -1392, 0), 0, False, DOWN),
    ("Foyer good shoes", "SM_Shoes", (1690, -1398, 36.5), 90, False, DOWN),
    # Living room.
    ("Living fiddle-leaf fig", "SM_FiddleFig", (-1100, -1336, 0), 70, False, DOWN),
    ("Living games console", "SM_GamesConsole", (-944, 1342, 96), 0, False, DOWN),
    # Kitchen.
    ("Kitchen counter run", "SM_CounterRun", (1950, -322.5, 0), -90, True, DOWN),
    ("Kitchen dish rack", "SM_DishRack", (1868, -372, 150), -90, False, DOWN),
    ("Kitchen fruit bowl", "SM_FruitBowl", (1826, -272, 150), 30, False, DOWN),
    ("Kitchen knife block", "SM_KnifeBlock", (1912, -286, 150), -90, False, DOWN),
    ("Kitchen high chair", "SM_HighChair", (1352, -538, 0), 0, True, DOWN),
    # Bedrooms and bathrooms.
    ("Kids overflowing toy chest", "SM_OpenToyChest", (-1690, 2172, 0), 180, True, DOWN),
    ("Kids bed teddy", "SM_Plushie", (-1742, 2766, 90), 70, False, DOWN),
    ("Kids bunk teddy", "SM_Plushie", (-1632, 3846, 221), 100, False, DOWN),
    ("Kids floor teddy", "SM_Plushie", (-1612, 2292, 0), 205, False, DOWN),
    ("Bathroom step stool", "SM_StepStool", (378, 2920, 0), -90, True, DOWN),
    ("Master laundry basket", "SM_FoldedLaundry", (752, 3212, 0), 90, True, DOWN),
    ("Master good shoes", "SM_Shoes", (1546, 3806, 0), 96, False, DOWN),
    ("Playroom bed teddy", "SM_Plushie", (-1872, 2404, 790), 80, False, UP),
    ("Suite slippers by the bed", "SM_Shoes", (1032, 3916, 700), -80, False, UP),
)
DUCK = "/Game/House/Yard/SM_RubberDuck"
DUCKS = (("Bathtub rim duck 1", (-262, 4205, 89), 200), ("Bathtub rim duck 2", (-226, 4206, 89), 170), ("Bathtub rim duck 3", (-186, 4205, 89), 215))
# (label, model, side of the room it hangs on, wall, along it, height, scale, channels)
HUNG = (
    ("Hung | Knitted blanket", "SM_SofaBlanket", "n", 552, -866, 152.4, 1.0, DOWN),
    ("Hung | Fridge magnets", "SM_FridgeMagnets", "n", 1038.6, 1478, 262, 1.0, DOWN),
    ("Hung | Fridge drawing of home", "SM_FridgeArtHouse", "n", 1041.6, 1462, 146, 1.0, DOWN),
    ("Hung | Fridge drawing of us", "SM_FridgeArtFamily", "n", 1041.6, 1524, 122, 1.0, DOWN),
    ("Hung | Bathroom towels", "SM_TowelBar", "w", -500, 3172, 262, 1.0, DOWN),
    ("Hung | Bathroom toilet roll", "SM_ToiletRoll", "w", -500, 3040, 100, 1.0, DOWN),
    ("Hung | Upstairs toilet roll", "SM_ToiletRoll", "w", -500, 2790, 800, 1.0, UP),
    ("Hung | Kids night light", "SM_NightLight", "w", -1940, 2560, 52, 1.0, DOWN),
    ("Hung | Hallway night light", "SM_NightLight", "s", 1530, -860, 52, 1.0, DOWN),
    ("Hung | Gallery night light", "SM_NightLight", "n", 2000, 560, 752, 1.0, UP),
    ("Hung | Playroom night light", "SM_NightLight", "w", -1940, 3300, 752, 1.0, UP),
)
LEDGES = ((-160.0, 150.0), (-487.0, 154.0))
PORTRAITS = ((1580, 236, 0.78), (1662, 226, 1.0), (1744, 236, 0.78))
PLACEMATS = ((1338, -722, 90), (1338, -636, 90), (1562, -722, -90), (1562, -636, -90))
BLOCKS_ON_THE_FLOOR = ((-1446, 905, 0, 12, "Red"), (-1424, 872, 0, 48, "Blue"), (-1451, 872, 0, 80, "Yellow"), (-1438, 888, 20.3, 30, "Blue"), (-1398, 812, 0, 20, "Yellow"),
                       (-1492, 742, 3.2, 65, "Red"), (-1418, 968, 0, 5, "Red"), (-1512, 956, 0, 33, "Yellow"), (-1366, 896, 0, 71, "Blue"))
# The island's quartz top, over the seam between its two cupboards.
WORKTOP = ((990, 212, 144.4), (1570, 512, 148.4))
# Shelves to fill with books: (from, to, back of the shelf, heights, how full, channels).
SHELVES = (
    ("Living", -1452, -1290, 1404, (13.0, 97.0, 178.0, 248.0), 0.55, DOWN), ("Kids", -1238, -1122, 4296, (42.9, 122.0, 201.0), 0.85, DOWN),
    ("Playroom", -1658, -1542, 4346, (742.9, 822.0, 901.0), 0.8, UP),
)
# What stood on the living room's shelves before.
TAKEN = {"Living": ((-1444, -1416, 13.0), (-1366, -1330, 97.0), (-1420, -1380, 178.0), (-1354, -1308, 248.0))}
# Things that kids can throw, and turn into in Toy Prop Hunt: (name, model, place, yaw).
THROWN = (("the step-stool", "SM_StepStool", (-1010, 4150, 0), 15), ("the rubber boots", "SM_Wellies", (916, -1388, 0), 188), ("the whistling kettle", "SM_Kettle", (1796, -196, 150), 130),
          ("the game controller", "SM_GamesPad", (-762, 1334, 96), 24))


def place_prop(label, path, at, yaw, channels, solid=False, scale=1.0):
    actor = shell.place(label, path, at, yaw, scale=(scale, scale, scale), channels=channels, shadow=solid)
    actor.tags = [ue.Name(TAG), ue.Name(PROP)]
    if solid:
        kit.apply_collision(actor, actor.static_mesh_component, "block")
    return actor


def on_wall(side, wall, along):
    return (wall, along) if SIDES[side][0] == "y" else (along, wall)


def fill_shelves(batch):
    rng = random.Random(17)
    for name, start, end, back, heights, full, channels in SHELVES:
        for z in heights:
            x = start + 4
            while x < end - 4:
                gap = any(a - 4 < x < b + 4 and abs(at - z) < 1 for a, b, at in TAKEN.get(name, ()))
                if gap or rng.random() > full:
                    x += rng.uniform(4, 12)
                    continue
                size, thick = rng.uniform(0.82, 1.12), rng.uniform(0.7, 1.15)
                where = ue.Transform(ue.Vector(x, back - 12.0 * size, z), ue.Rotator(yaw=rng.uniform(-2, 2)), ue.Vector(thick, size, size))
                batch.add("Storybooks", name.lower(), crafted("SM_Book" + rng.choice(("Red", "Blue", "Green", "Yellow"))), None, where, channels, kind=PROP, cull=TINY)
                x += 7.0 * thick + 0.5


def dress(batch):
    for label, model, at, yaw, solid, channels in STANDING:
        place_prop(label, crafted(model), at, yaw, channels, solid)
    for label, at, yaw in DUCKS:
        place_prop(label, DUCK, at, yaw, DOWN, scale=0.62)
    for label, model, side, wall, along, z, scale, channels in HUNG:
        actor = place_prop(label, crafted(model), (*on_wall(side, wall, along), z), SIDES[side][2], channels, scale=scale)
        actor.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)
    for y, wide in LEDGES:
        actor = place_prop(f"Kitchen counter ledge {'behind the stove' if y > -300 else 'behind the sink'}", crafted("SM_CounterLedge"), (1950, y, 0), -90, DOWN, True)
        actor.set_actor_scale3d(ue.Vector(wide / 100.0, 1, 1))
    batch.box("Island worktop", "great room", "Quartz", *WORKTOP, DOWN, kind=TRIM)
    pose = lambda x, y, z, yaw=0.0, size=1.0: ue.Transform(ue.Vector(x, y, z), ue.Rotator(yaw=yaw), ue.Vector(size, size, size))
    for x, z, size in PORTRAITS:
        batch.add("Family portraits", "great room", crafted("SM_FamilyPortrait"), None, pose(x, -1430 + SKIN_THICK, z, 180, size), DOWN, kind=PROP, cull=MIDDLING)
    for x, y, yaw in PLACEMATS:
        batch.add("Dining placemats", "great room", crafted("SM_Placemat"), None, pose(x, y, 128, yaw), DOWN, kind=PROP, cull=TINY)
    for x, y, z, yaw, color in BLOCKS_ON_THE_FLOOR:
        batch.add("Toy blocks", "great room", crafted(f"SM_Block{color}"), None, pose(x, y, z, yaw), DOWN, kind=PROP, cull=TINY)
    fill_shelves(batch)
    for name, model, at, yaw in THROWN:
        mesh = kit.load(crafted(model))
        box = mesh.get_bounding_box()
        prop = kit.yeet_prop(name, mesh, at[:2], [getattr(box.max, k) - getattr(box.min, k) for k in "xyz"], floor=at[2], yaw=yaw)
        prop.tags = [ue.Name(TAG), ue.Name(PROP), ue.Name("SmallThrowable")]


# ---------------------------------------------------------------------------
# All of it
# ---------------------------------------------------------------------------

def is_ready():
    return kit.ASSETS.does_asset_exist(crafted("SM_WainscotPanel"))


def furnish(m=None):
    """Works on the level that is open, and leaves saving it to the caller. Returns whether the models it needs are there."""
    if not is_ready():
        ue.log_warning("The rooms stay bare: run create_room_meshes.py, then furnish_rooms.py")
        return False
    if not m:
        m = house_materials.build_all()
        art.prepare_models(m)
    kit.use_tag(TAG, "Room finish")
    kit.clear_previous()
    for actor in kit.ACTORS.get_all_level_actors():
        if RETIRED.search(actor.get_actor_label()):
            kit.ACTORS.destroy_actor(actor)
    actors = kit.ACTORS.get_all_level_actors()
    for actor in actors:
        bottom = RAISED.get(actor.get_actor_label())
        if bottom is not None:
            middle, half = actor.get_actor_bounds(False)
            actor.modify()
            actor.set_actor_location(actor.get_actor_location() + ue.Vector(0, 0, bottom - (middle.z - half.z)), False, True)
        if actor.get_actor_label() in CAMERA_FREE:
            actor.static_mesh_component.modify()
            actor.static_mesh_component.set_collision_response_to_channel(ue.CollisionChannel.ECC_CAMERA, ue.CollisionResponseType.ECR_IGNORE)
    walls = read_walls()
    batch = Batch(m)
    skins = paint_walls(walls, batch, m)
    lay_floors(actors, m)
    fit_millwork(walls, batch)
    dress(batch)
    looks, pieces = batch.place()
    tag_step_surfaces(save=False)
    count = sum(1 for a in kit.ACTORS.get_all_level_actors() if a.actor_has_tag(PROP))
    ue.log_warning(f"FURNISH {len(walls)} walls, {skins} skins, {pieces} pieces in {looks} batches, {count} props")
    return True


def main():
    if not kit.LEVELS.load_level(kit.MAP):
        raise RuntimeError(f"Could not open {kit.MAP}")
    if not furnish():
        raise RuntimeError("Models are missing")
    kit.ACTORS.set_selected_level_actors([])
    if not kit.LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {kit.MAP}")


if __name__ == "__main__":
    main()
