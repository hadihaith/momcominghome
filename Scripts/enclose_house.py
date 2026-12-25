"""Closes /Game/House/L_House: outer walls on every side, windows and their curtains, ceilings, a roof, ceiling lights, and a front
yard to look out at. build_neighbourhood.py adds what lies beyond it.

Everything placed is tagged `HouseEnclosure`, or `HouseLid` when it is in the way of the overview that Mom gets of the
house: AHouseController lifts the lid while that camera is on. Both are rebuilt from scratch on every run. Run it after
create_yard_meshes.py, create_house_meshes.py, create_sky_texture.py and every other script that builds rooms; generate_house.py and
refine_house_presentation.py call it themselves. Then run optimize_house_performance.py, solidify_props.py and
build_navigation.py.

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/enclose_house.py -AllowCommandletRendering

MomsSlipper.Map.CeilingAndEnclosureAudit and MomsSlipper.Map.WindowsAndSkyboxAudit check the result.
"""

import math
from pathlib import Path
import re
import sys

import unreal as ue

if str(Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_neighbourhood as neighbourhood
import build_second_floor as kit
from build_second_floor import span
import build_yard_and_basement as yard
import house_materials
import refine_house_presentation as presentation
import upgrade_house_art as art

SHELL, LID = "HouseEnclosure", "HouseLid"
CRAFTED = art.CRAFTED
DOWN, UP, HALL, ALL = kit.CHANNELS_DOWN, kit.CHANNELS_UP, kit.CHANNELS_HALL, kit.CHANNELS_ALL

# Outer faces of the walls. The living room and the kitchen are two storeys high and take up the south half.
WEST, EAST, SOUTH, NORTH = kit.HOUSE_W, kit.HOUSE_E, -1530.0, kit.UP_N
MIDDLE = kit.UP_S
GROUND = -25.0
CEILING, TOP = kit.WALL_TOP, kit.WALL_TOP + 10.0
CEILING_THICK = 25.0
LOW_CEILING = kit.SLAB_BOTTOM
PLINTH = 108.0                       # What the overview leaves standing of the south wall.
LOW_WALL = 625.0                     # Where the west and east walls of the ground floor end.
JOINT = 10.0                         # How far two parts reach into each other.
DOORWAY = (1008.0, 1352.0, GROUND, 396.0)
SIDE_FENCE = -3330.0                  # The west end of the garden beside the house.
SPECTATOR = ((-1800.0, -1300.0, 728.0), (-330.0, 480.0, 75.0))

# Openings along their wall: (from, to, bottom, top).
LIVING_WINDOWS = ((-1650.0, -1250.0, 230.0, 530.0), (-950.0, -550.0, 230.0, 530.0))
KITCHEN_WINDOW = (280.0, 680.0, 230.0, 530.0)
LOW_WINDOWS = (*LIVING_WINDOWS, KITCHEN_WINDOW)
HIGH_WINDOWS = tuple((a, b, 900.0, 1220.0) for a, b in ((-1650.0, -1250.0), (-950.0, -550.0), (280.0, 680.0), (980.0, 1380.0)))
SIDE_WINDOWS = tuple((a, b, 900.0, 1220.0) for a, b in ((-1090.0, -690.0), (-210.0, 190.0), (670.0, 1070.0)))
NURSERY_WINDOWS = tuple((a, b, 900.0, 1220.0) for a, b in ((2700.0, 3150.0), (3650.0, 4100.0)))
NORTH_WINDOWS = tuple((a, b, 900.0, 1220.0) for a, b in ((-1450.0, -1050.0), (-150.0, 250.0), (1080.0, 1520.0)))
LANDING_WINDOW = (1700.0, 2180.0, 620.0, 940.0)
LIVING_WEST = (-720.0, -320.0, 230.0, 530.0)
KITCHEN_EAST = yard.KITCHEN_WINDOW
# The narrow panes on both sides of the front door.
SIDELIGHTS = ((890.0, 974.0, 130.0, 396.0), (1386.0, 1470.0, 130.0, 396.0))
BED_WINDOW = (3000.0, 3450.0, 900.0, 1220.0)
CURTAIN_TAG = "Curtain"

# What stood in for walls and a roof while the house was open like a dollhouse.
RETIRED = {
    "Front skirting", "Front boundary", "House | Over the west wall | Boundary", "House | Over the front wall | Boundary", "House | Lid | Boundary",
    "Overlook | West wall guard", "Overlook | East wall guard", "Upstairs | west wall cap", "Upstairs | east wall cap", "Upstairs | north wall cap",
    "Stair hall | Wall cap", "House siding | Gallery end",
    # Lamps that played daylight behind a painted window.
    "Living window bounce", "Living west bounce", "Living foreground fill",
}

# What close_joints() counts as a wall.
WALLS = re.compile(r"wall|partition|lintel|\| seg |pier|opening", re.I)
NO_WALLS = re.compile(r"vent|cabinet|bulkhead|handrail|treehouse|doghouse|kitchen block", re.I)
# Whatever repeats becomes one instanced mesh per look.
REPEATED = ("| Boards", "| Casing", "| Jamb", "| Shutter", "| Corner board", "| Deck board", "| Sill", "| Mullion", "| Sash", "| Brick skirt", "fascia",
            "Ceiling beam", "| Pilaster", "| Ground", "| Bush", "| Flowers", "| Fence |",
            "| Curtain")


def part_of(tag):
    """Everything placed from here on belongs to this half of the enclosure."""
    kit.use_tag(tag, "House shell" if tag == SHELL else "House lid")


def around(start, end, bottom, top, openings):
    """The rectangles that are left of a wall around its openings, as (from, to, bottom, top)."""
    openings = sorted((o for o in openings if o[2] < top and o[3] > bottom), key=lambda o: o[2])
    cuts = sorted({start, end, *(x for o in openings for x in o[:2] if start < x < end)})
    columns = []
    for a, b in zip(cuts, cuts[1:]):
        solid, floor = [], bottom
        for _, _, low, high in (o for o in openings if o[0] < b and o[1] > a):
            solid.append((floor, low))
            floor = max(floor, high)
        solid = [(low, high) for low, high in (*solid, (floor, top)) if high - low > 0.5]
        if columns and columns[-1][2] == solid:
            columns[-1][1] = b
        else:
            columns.append([a, b, solid])
    return [(a, b, low, high) for a, b, solid in columns for low, high in solid]


def board(label, axis, near, far, a, b, bottom, top, material, **kwargs):
    """A box from a to b along a wall that runs along `axis`, and from near to far across it."""
    plan = (a, b, *sorted((near, far))) if axis == "x" else (*sorted((near, far)), a, b)
    return span(label, *plan, bottom, top, material, **kwargs)


def wall(label, axis, near, far, start, end, bottom, top, material, openings=(), channels=DOWN):
    for a, b, low, high in around(start, end, bottom, top, openings):
        board(f"{label} | Wall", axis, near, far, a, b, low, high, material, collision="block", channels=channels)


def place(label, path, location, yaw=0.0, *, scale=(1.0, 1.0, 1.0), channels=DOWN, shadow=False):
    """One of our own models, as it was modelled."""
    actor = kit.box(label, location, (100, 100, 100), channels=channels, shadow=shadow, mesh=kit.load(path), rotation=ue.Rotator(yaw=yaw))
    actor.set_actor_scale3d(ue.Vector(*scale))
    return actor


def is_ready():
    return neighbourhood.is_ready() and all(kit.ASSETS.does_asset_exist(path) for path in (f"{yard.YARD}/SM_MainRoof", f"{CRAFTED}/SM_DrapeLong"))


def retire():
    """Takes out what this replaces, and the enclosure of the last run."""
    for tag in (SHELL, LID):
        part_of(tag)
        kit.clear_previous()
    for actor in kit.ACTORS.get_all_level_actors():
        if actor.get_actor_label() in RETIRED:
            kit.ACTORS.destroy_actor(actor)


# ---------------------------------------------------------------------------
# Walls
# ---------------------------------------------------------------------------

def cut(label, axis, opening):
    """Makes an opening in a wall that another script built as solid blocks. One that has it already stays as it is."""
    a, b, bottom, top = opening
    along = "xyz".index(axis)
    for actor in kit.ACTORS.get_all_level_actors():
        if actor.get_actor_label() != label or actor.get_editor_property("hidden"):
            continue
        block = Block.read(actor, actor.static_mesh_component, actor.get_actor_transform())
        if not (block.low[along] < b and block.high[along] > a and block.low[2] < top and block.high[2] > bottom):
            continue
        part = actor.static_mesh_component
        channels = [part.get_editor_property("lighting_channels").get_editor_property(f"channel{n}") for n in range(3)]
        near, far = (block.low[1 - along], block.high[1 - along])
        for piece in around(block.low[along], block.high[along], block.low[2], block.high[2], (opening,)):
            rest = board(label, axis, near, far, *piece, part.get_material(0), collision="block", channels=channels)
            rest.set_folder_path(actor.get_folder_path())
            rest.tags = actor.tags
        kit.ACTORS.destroy_actor(actor)


def build_walls(m):
    """The south side, and the upper half of the great room. Every wall is a solid block with a face on both sides."""
    face, back = SOUTH + kit.WALL_T, SOUTH
    openings = (DOORWAY, *SIDELIGHTS, *LOW_WINDOWS, *HIGH_WINDOWS)
    part_of(SHELL)
    wall("Great room | South plinth", "x", back, face, WEST, EAST, GROUND, PLINTH, m["WarmPlasterWall"], openings)
    board("Front door | Threshold", "x", back - 5, face + 5, DOORWAY[0] - 6, DOORWAY[1] + 6, GROUND, 0.6, m["Walnut"], collision="block", channels=DOWN)
    yard.collider("Front door", (1180.0, -1428.0, 198.0), (DOORWAY[1] - DOORWAY[0], 26.0, 396.0))

    part_of(LID)
    wall("Great room | South", "x", back, face, WEST, EAST, PLINTH - JOINT, LOW_WALL, m["WarmPlasterWall"], openings)
    wall("Great room | Upper south", "x", back, face, WEST, EAST, LOW_WALL - JOINT, TOP, m["PlainPlasterWall"], openings)
    # Boards hide where one plaster ends and the next begins: all around at the height of the gallery's floor, and up along its ends.
    low, high = LOW_CEILING - 46.0, kit.FLOOR + 6.0
    board("Great room | South fascia", "x", face, face + 8, -1940.0, 1950.0, low, high, m["Trim"], channels=DOWN)
    board("Great room | North fascia", "x", MIDDLE - 6, MIDDLE + 2, -1940.0, 1950.0, low, LOW_CEILING - 14, m["Trim"], channels=ALL)
    for side, x, near, far in (("west", WEST, -1940.0, -1932.0), ("east", EAST - kit.WALL_T, 1942.0, 1950.0)):
        wall(f"Great room | Upper {side}", "y", x, x + kit.WALL_T, SOUTH, MIDDLE + JOINT, LOW_WALL - JOINT, TOP, m["PlainPlasterWall"], SIDE_WINDOWS)
        board(f"Great room | Side fascia {side}", "y", near, far, face, MIDDLE - 6, low, high, m["Trim"], channels=DOWN)
        board(f"Great room | Pilaster", "y", near, far, MIDDLE - 20, MIDDLE + 20, high, CEILING - 60, m["Trim"], channels=ALL)


def build_windows(m):
    """The windows of the ground floor and of the great room: glass, bars, casings and sills."""
    panes = {"glass": m["WindowGlass"], "wood": m["TurnedWood"]}
    half = kit.WALL_T / 2
    great = [("South", "x", SOUTH + half, (*LOW_WINDOWS, *HIGH_WINDOWS)), ("West", "y", WEST + half, SIDE_WINDOWS), ("East", "y", EAST - half, SIDE_WINDOWS)]
    cut("West wall", "y", LIVING_WEST)
    cut("Kitchen | Back wall | Pier", "y", KITCHEN_EAST)
    low = [("Living room | West", "y", WEST + half, (LIVING_WEST,)), ("Kitchen | East", "y", EAST - half, (KITCHEN_EAST,))]
    for tag, sides in ((LID, [(f"Great room | {name}", *rest) for name, *rest in great]), (SHELL, low)):
        part_of(tag)
        for name, axis, fixed, openings in sides:
            for n, opening in enumerate(openings):
                label = f"{name} window {n + 1}"
                kit.casing(label, axis, fixed, *opening, m["Trim"], kit.WALL_T, DOWN, sill=True)
                kit.window(label, axis, fixed, *opening, panes, channels=DOWN)
    part_of(LID)
    for side, opening in zip(("left", "right"), SIDELIGHTS):
        kit.casing(f"Front door | Sidelight {side}", "x", SOUTH + half, *opening, m["Trim"], kit.WALL_T, DOWN, sill=True)
        kit.window(f"Front door | Sidelight {side}", "x", SOUTH + half, *opening, panes, channels=DOWN, mullions=0, sashes=2)


# The room lies this many degrees from +X, seen from the wall.
FACES_EAST, FACES_NORTH, FACES_WEST, FACES_SOUTH = 0.0, 90.0, 180.0, -90.0


def hang(room, facing, face, opening, long, cloth, m, channels):
    """A rod over a window and a pair of drapes tied back beside it. Nothing bumps into them, and they cast no shadow."""
    middle, stretch, top = (opening[0] + opening[1]) / 2, (opening[1] - opening[0]) / 400.0, opening[3] + 26
    c, s = round(math.cos(math.radians(facing))), round(math.sin(math.radians(facing)))

    def piece(name, model, aside, flip, material):
        # `aside` runs along the wall, to the left of whoever looks out of the window.
        at = (face + c * 34, middle + aside * c) if c else (middle - aside * s, face + s * 34)
        part = place(f"{room} | Curtain {name}", f"{CRAFTED}/{model}", (*at, top), facing + flip, scale=(1.0, stretch, 1.0), channels=channels)
        part.static_mesh_component.set_material(0, material)
        part.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)
        part.tags = [*part.tags, CURTAIN_TAG]

    piece("rod", "SM_CurtainRod", 0.0, 0.0, m["Brass"])
    for side in (-1, 1):
        piece("drape", "SM_DrapeLong" if long else "SM_DrapeShort", side * 245.0 * stretch, 0.0 if side < 0 else 180.0, cloth)


def hang_blind(room, facing, middle_of_wall, opening, m, channels):
    """A blind inside the frame of the window."""
    c, s = round(math.cos(math.radians(facing))), round(math.sin(math.radians(facing)))
    middle = (opening[0] + opening[1]) / 2
    at = (middle_of_wall + c * 32, middle) if c else (middle, middle_of_wall + s * 32)
    part = place(f"{room} | Curtain blind", f"{CRAFTED}/SM_VenetianBlind", (*at, opening[3] - 1), facing, scale=(1.0, (opening[1] - opening[0] - 28) / 364.0, 1.0), channels=channels)
    part.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)
    part.tags = [*part.tags, CURTAIN_TAG]


def build_curtains(m):
    """What hangs in the windows. The nook in the playroom has the curtains that kids hide behind, from build_second_floor.py."""
    cream, rose, sage, navy = (m[f"Curtain{name}"] for name in ("Cream", "Rose", "Sage", "Navy"))
    west, east, south, north = WEST + kit.WALL_T, EAST - kit.WALL_T, SOUTH + kit.WALL_T, NORTH - kit.WALL_T
    part_of(LID)
    for opening in LOW_WINDOWS:
        living = opening is not KITCHEN_WINDOW
        hang("Living room" if living else "Kitchen", FACES_NORTH, south, opening, living, rose if living else cream, m, DOWN)
    for facing, face, openings in ((FACES_NORTH, south, HIGH_WINDOWS), (FACES_EAST, west, SIDE_WINDOWS), (FACES_WEST, east, SIDE_WINDOWS)):
        for opening in openings:
            hang("Great room", facing, face, opening, False, cream, m, DOWN)
    part_of(SHELL)
    hang("Living room", FACES_EAST, west, LIVING_WEST, True, rose, m, DOWN)
    hang_blind("Kitchen", FACES_WEST, EAST - kit.WALL_T / 2, KITCHEN_EAST, m, DOWN)
    hang("Stair hall", FACES_EAST, kit.HALL_W + kit.WALL_T, LANDING_WINDOW, False, sage, m, HALL)
    hang("Playroom", FACES_EAST, west, NURSERY_WINDOWS[0], False, navy, m, UP)
    hang("Playroom", FACES_SOUTH, north, NORTH_WINDOWS[0], False, navy, m, UP)
    hang_blind("Upstairs Bathroom", FACES_SOUTH, NORTH - kit.WALL_T / 2, NORTH_WINDOWS[1], m, UP)
    hang("Master Suite", FACES_SOUTH, north, NORTH_WINDOWS[2], False, rose, m, UP)
    hang("Master Suite", FACES_WEST, east, BED_WINDOW, True, rose, m, UP)


# ---------------------------------------------------------------------------
# Ceilings
# ---------------------------------------------------------------------------

def build_ceilings(m):
    part_of(LID)
    for label, x0, x1, y0, y1, channels in (("Great room", WEST, EAST, SOUTH, MIDDLE + JOINT, DOWN), ("Upstairs", WEST, EAST, MIDDLE, NORTH, UP),
                                            ("Stair hall", kit.HALL_W, WEST + JOINT, kit.HALL_S, kit.HALL_N, HALL)):
        plaster = span(f"{label} | Ceiling", x0, x1, y0, y1, CEILING, CEILING + CEILING_THICK, m["CeilingPlaster"], collision="block", channels=channels)
        plaster.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)
    # The last beam lies where the gallery's own light begins.
    for y in (-860.0, -290.0, 280.0, 850.0, MIDDLE):
        span("Great room | Ceiling beam", -1940.0, 1950.0, y - 30, y + 30, CEILING - 60, CEILING + 2, m["TurnedWood"], channels=ALL if y == MIDDLE else DOWN)

    part_of(SHELL)
    # The stairwell cuts through the floor between the storeys. Boards cover the edges.
    for label, axis, near, far, a, b in (("Gallery edge", "y", WEST - 4, WEST, 1880.0, 2350.0), ("Landing edge", "x", 1880.0, 1884.0, kit.FOYER_W, WEST)):
        board(f"Stair hall | {label} fascia", axis, near, far, a, b, LOW_CEILING - 4, kit.FLOOR - 0.5, m["Trim"], channels=HALL, shadow=False)


# ---------------------------------------------------------------------------
# Outside
# ---------------------------------------------------------------------------

def dress_window(axis, face, out, depth, opening, m, shutters=False):
    """Boards around a window on the outside, and shutters on the street side."""
    a, b, bottom, top = opening
    front = face + out * (depth + 4)
    for name, x0, x1, z0, z1 in (("left", a - 14, a + 1, bottom - 12, top + 2), ("right", b - 1, b + 14, bottom - 12, top + 2),
                                 ("head", a - 20, b + 20, top + 2, top + 22), ("apron", a - 20, b + 20, bottom - 30, bottom - 12)):
        board(f"House siding | Casing {name}", axis, face, front, x0, x1, z0, z1, m["Trim"], channels=DOWN, shadow=False)
    for x in (a - 46, b + 46) if shutters else ():
        board("House siding | Shutter", axis, face, front + out, x - 30, x + 30, bottom - 8, top + 8, m["MintPaint"], channels=DOWN, shadow=False)


def build_siding(p, m):
    """Clapboard on every outside face, so that no wall of the house is a bare block."""
    street = (DOORWAY, *SIDELIGHTS, *LOW_WINDOWS, *HIGH_WINDOWS)

    def clad(tag, axis, face, out, depth, start, end, bottom, top, openings=()):
        part_of(tag)
        for a, b, low, high in around(start, end, bottom, top, openings):
            board("House siding | Boards", axis, face, face + out * depth, a, b, low, high, p["siding"], channels=DOWN)

    thick = 10.0
    clad(SHELL, "x", SOUTH, -1, 6, WEST - thick, EAST + 6, GROUND, PLINTH, street)
    clad(LID, "x", SOUTH, -1, 6, WEST - thick, EAST + 6, PLINTH, TOP, street)
    clad(SHELL, "y", WEST, -1, thick, SOUTH, MIDDLE, GROUND, LOW_WALL, (LIVING_WEST,))
    clad(LID, "y", WEST, -1, thick, SOUTH, MIDDLE, LOW_WALL, TOP, SIDE_WINDOWS)
    clad(SHELL, "y", WEST, -1, thick, kit.HALL_N, NORTH, GROUND, TOP, NURSERY_WINDOWS)
    clad(SHELL, "x", NORTH, 1, thick, WEST - thick, EAST + 6, GROUND, TOP, NORTH_WINDOWS)
    clad(SHELL, "y", EAST, 1, 6, SOUTH, yard.YARD_S, GROUND, LOW_WALL)
    clad(LID, "y", EAST, 1, 6, SOUTH, MIDDLE, LOW_WALL, TOP, SIDE_WINDOWS)
    # build_yard_and_basement.py stops where the walls did.
    clad(LID, "y", EAST, 1, 6, MIDDLE, NORTH, CEILING, TOP)
    clad(SHELL, "y", EAST, 1, 6, yard.GARAGE_N, NORTH, GROUND, kit.FLOOR)
    clad(SHELL, "x", kit.HALL_S, -1, 6, kit.HALL_W - 6, WEST, GROUND, TOP)
    clad(SHELL, "x", kit.HALL_N, 1, 6, kit.HALL_W - 6, WEST, GROUND, TOP)
    clad(SHELL, "y", kit.HALL_W, -1, 6, kit.HALL_S, kit.HALL_N, GROUND, TOP, (LANDING_WINDOW,))

    # A brick skirt keeps the boards out of the wet.
    for axis, face, out, depth, start, end, openings in (("x", SOUTH, -1, 6, WEST - thick, EAST + 6, (DOORWAY,)), ("y", WEST, -1, thick, SOUTH, kit.HALL_S, ()),
                                                        ("y", WEST, -1, thick, kit.HALL_N, NORTH, ()), ("x", NORTH, 1, thick, WEST - thick, EAST + 6, ())):
        for a, b, low, high in around(start, end, GROUND, 58.0, openings):
            board("House siding | Brick skirt", axis, face, face + out * (depth + 2), a, b, low, high, m["BrickSkirt"], channels=DOWN, shadow=False)

    for tag, x, y, depth, bottom, top in ((SHELL, WEST, SOUTH, thick, GROUND, PLINTH), (LID, WEST, SOUTH, thick, PLINTH, TOP), (SHELL, EAST, SOUTH, 6, GROUND, PLINTH),
                                          (LID, EAST, SOUTH, 6, PLINTH, TOP), (SHELL, WEST, NORTH, thick, GROUND, TOP), (SHELL, EAST, NORTH, thick, GROUND, TOP),
                                          (SHELL, kit.HALL_W, kit.HALL_S, 6, GROUND, TOP), (SHELL, kit.HALL_W, kit.HALL_N, 6, GROUND, TOP)):
        part_of(tag)
        east, north = x > 0, y > kit.HALL_S
        reach = depth + 3
        span("House siding | Corner board", *((x - 14, x + reach) if east else (x - reach, x + 14)), *((y - 14, y + reach) if north else (y - reach, y + 14)),
             bottom, top, m["Trim"], channels=DOWN, shadow=False)
    part_of(LID)
    for opening in (*LOW_WINDOWS, *HIGH_WINDOWS):
        dress_window("x", SOUTH, -1, 6, opening, m, shutters=True)
    for opening in SIDE_WINDOWS:
        dress_window("y", WEST, -1, thick, opening, m)
        dress_window("y", EAST, 1, 6, opening, m)
    part_of(SHELL)
    dress_window("y", WEST, -1, thick, LIVING_WEST, m, shutters=True)
    dress_window("y", EAST, 1, 6, KITCHEN_EAST, m)
    for opening in NURSERY_WINDOWS:
        dress_window("y", WEST, -1, thick, opening, m)
    for opening in NORTH_WINDOWS:
        dress_window("x", NORTH, 1, thick, opening, m)
    dress_window("y", kit.HALL_W, -1, 6, LANDING_WINDOW, m)


def build_roof():
    """The roofs only have to look like one: the ceilings below them are what is solid, and nobody bounces up to the eaves."""
    part_of(SHELL)
    yard.out_of_bounds("House roof", EAST, EAST + 100, SOUTH - 60, NORTH, CEILING - 50, yard.SKY).static_mesh_component.set_editor_property(
        "can_ever_affect_navigation", False)
    part_of(LID)
    # Each on a channel that no lamp below it uses, or they would shine through the ceiling at the eaves.
    parts = [yard.model("House roof | Main", "SM_MainRoof", ((WEST + EAST) / 2, (SOUTH + NORTH) / 2, CEILING), channels=HALL),
             yard.model("House roof | Stair hall", "SM_AnnexRoof", ((kit.HALL_W + WEST) / 2, (kit.HALL_S + kit.HALL_N) / 2, CEILING), channels=UP),
             yard.model("House roof | Porch", "SM_PorchRoof", (1180.0, SOUTH - 6, 0.0))]
    for part in parts:
        part.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)
        part.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)


def build_porch(p, m):
    """The doorstep of the front door. HouseIntroStage.cpp has Mom standing on it."""
    left, right = DOORWAY[:2]
    part_of(LID)
    outer = [SIDELIGHTS[0][0], SIDELIGHTS[1][1]]
    for name, x0, x1, z0, z1 in (("left", SIDELIGHTS[0][1] - 1, left + 1, 0, 395), ("right", right - 1, SIDELIGHTS[1][0] + 1, 0, 395),
                                 ("far left", outer[0] - 14, outer[0] + 1, 0, 395), ("far right", outer[1] - 1, outer[1] + 14, 0, 395),
                                 ("head", outer[0] - 22, outer[1] + 22, 395, 424)):
        board(f"Front door | Casing {name}", "x", SOUTH, SOUTH - 18, x0, x1, z0, z1, m["Trim"], channels=DOWN, shadow=False)
    for name, x0, x1, z0, z1 in (("left", left, left + 4, 0.6, 396), ("right", right - 4, right, 0.6, 396), ("top", left, right, 392, 396)):
        board(f"Front door | Jamb {name}", "x", SOUTH, SOUTH + 88, x0, x1, z0, z1, m["Trim"], channels=DOWN, shadow=False)
    place("Front porch | Ceiling light", f"{CRAFTED}/SM_PorchLantern", (1180.0, SOUTH - 160, 492.0))

    part_of(SHELL)
    outside = dict(channels=DOWN, shadow=False)
    span("Front porch | Footing", 915, 1445, -1986, SOUTH, GROUND, -4, p["cellar"], **outside)
    for n in range(9):
        span("Front porch | Deck board", 911.5 + 60 * n, 968.5 + 60 * n, -1990, SOUTH, -6, 0, p["deck"], **outside)
    span("Front porch | Doormat", 1065, 1295, -1660, -1550, 0, 1.6, m["RoseCloth"], **outside)


def build_front_yard(p):
    """The ground in front of the house and beside it. Nobody gets there."""
    part_of(SHELL)
    outside = dict(channels=DOWN, shadow=False)
    # build_yard_and_basement.py lays the ground on the other three sides.
    for x0, x1, y0, y1 in ((-90000, kit.HALL_W, SOUTH - 10, NORTH), (kit.HALL_W, WEST, SOUTH - 10, kit.HALL_S), (kit.HALL_W, WEST, kit.HALL_N, NORTH)):
        span("Front yard | Ground", x0, x1, y0, y1, -90, -6, p["meadow"], **outside)
    span("Front yard | Path", 1080, 1280, -5200, -1990, -6, -3.4, p["patio"], **outside)
    span("Front yard | Drive", 1280, 2200, -2460, -1994, -6, -3, p["patio"], **outside)
    span("Front yard | Parking space", 1452, 2200, -1994, -1750, -6, -3, p["patio"], **outside)
    span("Front yard | Drive to the street", 1800, 2200, -5200, -2460, -6, -3, p["patio"], **outside)
    # dress_imported_assets.py lays the lawn of the garden inside this fence.
    yard.plank_fence("Front yard | Fence", "y", SIDE_FENCE, 1, SOUTH, kit.HALL_S - 6, p["fence"], shadow=False)
    yard.plank_fence("Front yard | Fence", "x", SOUTH, 1, SIDE_FENCE, WEST - 10, p["fence"], shadow=False)
    for x, scale in ((-1870, 0.75), (-1100, 0.8), (-160, 0.85), (1900, 0.7)):
        yard.model("Front yard | Bush", "SM_Bush", (x, SOUTH - 110, -6), x * 0.3, scale=scale, shadow=False)
    for x in (-1560, -1340, -860, -640, 370, 590):
        yard.model("Front yard | Flowers", "SM_Flowers", (x, SOUTH - 70, -6), x * 0.7, scale=1.1, shadow=False)


# ---------------------------------------------------------------------------
# Light
# ---------------------------------------------------------------------------

# (label, model, x, y, ceiling, channels). A ceiling light only shows where the light comes from.
FIXTURES_BELOW = tuple((label, "SM_CeilingDome", x, y, LOW_CEILING, DOWN) for label, x, y in (
    ("Hallway | Ceiling light west", -1220.0, 1740.0), ("Hallway | Ceiling light", 100.0, 1740.0), ("Hallway | Ceiling light east", 1320.0, 1735.0),
    ("Bathroom | Ceiling light", 10.0, 3220.0)))
FIXTURES_ABOVE = (
    ("Living room | Ceiling light south", "SM_Chandelier", -970.0, -575.0, CEILING, DOWN),
    ("Living room | Ceiling light north", "SM_Chandelier", -970.0, 565.0, CEILING, DOWN),
    ("Kitchen | Ceiling light south", "SM_Chandelier", 950.0, -575.0, CEILING, DOWN),
    ("Kitchen | Ceiling light north", "SM_Chandelier", 950.0, 565.0, CEILING, DOWN),
    ("Front door | Ceiling light", "SM_FoyerLantern", 1180.0, -1080.0, CEILING, DOWN),
    ("Gallery | Ceiling light west", "SM_CeilingDome", -930.0, 1730.0, CEILING, UP),
    ("Gallery | Ceiling light", "SM_CeilingDome", 335.0, 1730.0, CEILING, UP),
    ("Gallery | Ceiling light east", "SM_CeilingDome", 1600.0, 1730.0, CEILING, UP),
    ("Playroom | Ceiling light", "SM_CeilingDome", -1250.0, 3220.0, CEILING, UP),
    ("Upstairs Bathroom | Ceiling light", "SM_CeilingDome", 40.0, 3300.0, CEILING, UP),
    ("Master Suite | Ceiling light", "SM_CeilingDome", 1320.0, 3220.0, CEILING, UP),
    ("Stair hall | Ceiling light", "SM_HallLantern", -2780.0, 1940.0, CEILING, HALL),
    ("Stair hall | Ceiling light over the foyer", "SM_FoyerLantern", -2190.0, 2170.0, CEILING, HALL),
)
# The garage's tubes and the basement's bulbs hang from their ceilings already.
OLD_CEILING_LIGHTS = re.compile(r"Tube light|Bulb light", re.I)
# (label, place, lumens, radius, temperature, channels). None of them casts a shadow. One light does for two chandeliers, nearer to
# the front wall: the other side has the older fills.
LIGHTS = (
    ("Living room | Chandelier light", (-970.0, -250.0, 860.0), 3200.0, 1900.0, 4300.0, DOWN),
    ("Kitchen | Chandelier light", (950.0, -250.0, 860.0), 3800.0, 1900.0, 4500.0, DOWN),
    ("Front door | Lantern light", (1180.0, -1080.0, 500.0), 900.0, 720.0, 3700.0, DOWN),
    ("Gallery | Dome light", (335.0, 1730.0, 1220.0), 1000.0, 760.0, 3900.0, UP),
)


def is_ceiling_light(actor):
    """The enclosure test looks for one of these in every room."""
    actor.tags = [*(tag for tag in actor.tags if str(tag) != "CeilingLight"), "CeilingLight"]


def build_lights(m):
    for tag, fixtures in ((LID, FIXTURES_ABOVE), (SHELL, FIXTURES_BELOW)):
        part_of(tag)
        for label, model, x, y, ceiling, channels in fixtures:
            is_ceiling_light(place(label, f"{CRAFTED}/{model}", (x, y, ceiling), channels=channels))
    # The lights stay on while the lid is off.
    for label, at, lumens, radius, kelvin, channels in LIGHTS:
        light = kit.point_light(label, at, lumens, radius, kelvin, channels, source_radius=42.0).get_component_by_class(ue.PointLightComponent)
        light.set_editor_property("max_draw_distance", 5600.0)
        light.set_editor_property("max_distance_fade_range", 1000.0)
    for actor in kit.ACTORS.get_all_level_actors():
        label = actor.get_actor_label()
        if label in ("Kids Ceiling Fan", "Master Ceiling Fan"):
            is_ceiling_light(actor)
            # Their glass bowls were never lit.
            part = actor.static_mesh_component
            for slot, name in enumerate(part.get_material_slot_names()):
                if str(name).startswith("lamp"):
                    part.set_material(slot, m["OpalGlass"])
        elif isinstance(actor, ue.Light) and OLD_CEILING_LIGHTS.search(label):
            is_ceiling_light(actor)


# ---------------------------------------------------------------------------
# Joints
# ---------------------------------------------------------------------------

class Block:
    """One upright box of the building, or None for a box that is turned."""

    @classmethod
    def read(cls, actor, part, transform):
        turn = transform.rotation.rotator()
        if part.static_mesh != kit.CUBE or not part.get_editor_property("visible") or max(abs(turn.yaw), abs(turn.pitch), abs(turn.roll)) > 0.01:
            return None
        return cls(actor, part, transform.translation, transform.scale3d)

    def __init__(self, actor, part, at, size):
        self.actor, self.material = actor, part.get_material(0)
        self.low = [c - s * 50.0 for c, s in zip((at.x, at.y, at.z), (size.x, size.y, size.z))]
        self.high = [c + s * 50.0 for c, s in zip((at.x, at.y, at.z), (size.x, size.y, size.z))]
        label, size = actor.get_actor_label(), sorted(h - l for l, h in zip(self.low, self.high))
        self.solid = part.get_collision_enabled() != ue.CollisionEnabled.NO_COLLISION
        self.is_wall = self.solid and size[0] >= 20.0 and WALLS.search(label) and not NO_WALLS.search(label)
        self.takes_walls = self.solid and size[0] >= 12.0 and size[1] >= 100.0
        self.stands = any(str(tag).startswith("Stands.") for tag in actor.tags)

    def holds(self, point):
        return all(low <= p <= high for low, p, high in zip(self.low, point, self.high))

    def stretch(self, axis, up):
        """Moves one face outwards by the width of a joint."""
        (self.high if up else self.low)[axis] += JOINT if up else -JOINT
        self.fit()

    def fit(self):
        self.actor.modify()
        self.actor.set_actor_location(ue.Vector(*((a + b) / 2 for a, b in zip(self.low, self.high))), False, True)
        self.actor.set_actor_scale3d(ue.Vector(*((b - a) / 100.0 for a, b in zip(self.low, self.high))))


def close_joints():
    """Walls that only touch a ceiling, a floor or another wall are pushed into it, so that no light finds a way between them."""
    blocks = []
    for actor in kit.ACTORS.get_all_level_actors():
        if actor.get_editor_property("hidden"):
            continue
        if isinstance(actor, ue.StaticMeshActor):
            blocks.append(Block.read(actor, actor.static_mesh_component, actor.get_actor_transform()))
        for many in actor.get_components_by_class(ue.InstancedStaticMeshComponent):
            blocks += (Block.read(actor, many, many.get_instance_transform(n, True)) for n in range(many.get_instance_count()))
    blocks = [b for b in blocks if b]
    grid = (0.02, 0.35, 0.65, 0.98)
    closed = 0
    for wall_ in (b for b in blocks if b.is_wall):
        near = [b for b in blocks if b is not wall_ and all(b.low[i] <= wall_.high[i] + 2 * JOINT and b.high[i] >= wall_.low[i] - 2 * JOINT for i in range(3))]
        for axis in range(3):
            for up in (False, True):
                face = (wall_.high if up else wall_.low)[axis]
                # Whatever stands on a floor keeps its feet where they are.
                if axis == 2 and not up and (wall_.stands or abs(face) < 1.0):
                    continue
                step = 1.0 if up else -1.0
                mates = [b for b in near if b.takes_walls and abs((b.low if up else b.high)[axis] - face) < 0.5]
                if not mates:
                    continue
                u, v = (i for i in range(3) if i != axis)

                def at(across, along, out):
                    point = [0.0, 0.0, 0.0]
                    point[axis], point[u], point[v] = face + step * out, across, along
                    return point

                us, vs = ([wall_.low[i] + t * (wall_.high[i] - wall_.low[i]) for t in grid] for i in (u, v))
                if not all(any(b.holds(at(a, b_, out)) for b in near if b.solid) for a in us for b_ in vs for out in (0.5, JOINT)):
                    continue
                # Where the wall would lie flush with a neighbour and be seen, both have to look the same.
                clash = False
                for i, others in ((u, vs), (v, us)):
                    for edge, side in ((wall_.low[i], -1.0), (wall_.high[i], 1.0)):
                        # Nobody sees what a wall stands on.
                        if i == 2 and side < 0:
                            continue
                        flush = [b for b in near if abs((b.high if side > 0 else b.low)[i] - edge) < 0.5 and b.material != wall_.material]
                        for other in others if flush else ():
                            for deep in (1.0, JOINT - 1.0):
                                inside, outside = (at(edge + d, other, deep) if i == u else at(other, edge + d, deep) for d in (-side, side))
                                clash |= any(b.holds(inside) for b in flush) and not any(b.holds(outside) for b in near)
                if clash:
                    ue.log(f"ENCLOSE left the joint of {wall_.actor.get_actor_label()} at {'xyz'[axis]} {face:.0f}")
                    continue
                wall_.stretch(axis, up)
                closed += 1
    return closed


# ---------------------------------------------------------------------------
# All of it
# ---------------------------------------------------------------------------

def move_spectators():
    """Whoever watches without a body sat outside the open front of the living room. Now they sit in a corner under its ceiling."""
    for actor in kit.ACTORS.get_all_level_actors():
        if isinstance(actor, ue.CameraActor) and actor.actor_has_tag("SpectatorCamera"):
            eye, target = (ue.Vector(*at) for at in SPECTATOR)
            actor.modify()
            actor.set_actor_location_and_rotation(eye, ue.MathLibrary.find_look_at_rotation(eye, target), False, True)


def verify():
    actors = kit.ACTORS.get_all_level_actors()
    labels = [a.get_actor_label() for a in actors]
    left = RETIRED.intersection(labels)
    missing = {"Great room | Ceiling", "Upstairs | Ceiling", "Stair hall | Ceiling", "House roof | Main"}.difference(labels)
    if left or missing:
        raise RuntimeError(f"The house is not closed: {sorted(left)} still there, {sorted(missing)} missing")
    return {tag: sum(1 for a in actors if a.actor_has_tag(tag)) for tag in (SHELL, LID)}


def close_house():
    """Works on the level that is open, and leaves saving it to the caller. Returns whether the models it needs are there."""
    if not is_ready():
        ue.log_warning("The house stays open: run create_yard_meshes.py and create_house_meshes.py, then enclose_house.py")
        return False
    m = house_materials.build_all()
    p = yard.build_palette()
    yard.paint_meshes(p)
    art.prepare_models(m)
    retire()
    build_walls(m)
    build_windows(m)
    build_curtains(m)
    build_ceilings(m)
    build_siding(p, m)
    build_roof()
    build_porch(p, m)
    build_front_yard(p)
    neighbourhood.build(m)
    build_lights(m)
    closed = close_joints()
    for tag in (SHELL, LID):
        part_of(tag)
        kit.instance_trim(REPEATED)
    move_spectators()
    by_label = {a.get_actor_label(): a for a in kit.ACTORS.get_all_level_actors()}
    # A house that has only just been laid out gets its light from refine_house_presentation.py.
    if "Cool daylight skylight" in by_label:
        presentation.stage_dusk(kit.ACTORS, by_label)
        presentation.tune_grade(kit.ACTORS, by_label)
    # The last one is the low ceiling that only the lobby and the cutscenes have.
    for label in ("Upper floor | Ceiling", "Garage | Ceiling", "Living room | ceiling finish"):
        if label in by_label:
            by_label[label].static_mesh_component.set_material(0, m["CeilingPlaster"])
    ue.log_warning(f"ENCLOSE placed {verify()}, closed {closed} joints")
    return True


def main():
    if not kit.LEVELS.load_level(kit.MAP):
        raise RuntimeError(f"Could not open {kit.MAP}")
    if not close_house():
        raise RuntimeError("Models are missing")
    kit.ACTORS.set_selected_level_actors([])
    if not kit.LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {kit.MAP}")


if __name__ == "__main__":
    main()
