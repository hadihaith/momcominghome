"""Build the fenced backyard, the attached garage, the balcony and the basement of /Game/House/L_House.

Everything placed is tagged `YardAndBasement` and is rebuilt from scratch on every run. Run it after
refine_house_presentation.py, build_second_floor.py, create_comedy_audio.py and create_yard_meshes.py, and before
place_mischief.py:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/build_yard_and_basement.py -AllowCommandletRendering

How it hangs together (east is +X, the kitchen's side of the house):
    kitchen  -> sliding back door -> yard -> bulkhead steps -> storage room -> laundry room -> creaky stairs -> garage -> hallway
    yard     -> trampoline -> balcony -> upstairs gallery, or trampoline -> treehouse -> ramp -> yard
    upstairs bathroom -> laundry chute (kids only) -> laundry room

Lighting: the yard and balcony share channel 0 with the ground floor and are lit by the sun that was already there. The
garage uses channel 2 and the basement channel 1, so their unshadowed bulbs cannot shine through a floor or a wall.
No light placed here casts shadows.
"""

from pathlib import Path
import math
import sys

import unreal as ue

if str(Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_second_floor as kit
from build_second_floor import box, cute, door_opening, furniture, kenney, span, wall, window_opening
import house_materials
from optimize_house_performance import split_trim
import refine_house_presentation as presentation

TAG = "YardAndBasement"
YARD = "/Game/House/Yard"
SPOTS = ue.HidingSpotArchetype

OUTDOORS = kit.CHANNELS_DOWN
GARAGE = kit.CHANNELS_HALL
BASEMENT = kit.CHANNELS_UP

# The house's east wall, and what hangs on it (outer faces).
WALL_E = 2050.0
YARD_E, YARD_S, YARD_N = 5400.0, -1480.0, 1430.0
FENCE_TOP = 420.0
SKY = 2000.0                         # Nobody leaves the yard below this.
GARAGE_E, GARAGE_N = 4450.0, 3750.0
BALCONY_N = 2100.0
BALCONY_GAP = (3900.0, 4400.0)       # Where the trampoline lets you in.
BACK_DOOR = (640.0, 1160.0)
HALL_DOOR = (1560.0, 1940.0)
SIDE_DOOR = (2500.0, 2880.0)
PATIO = (WALL_E, 2950.0, 380.0, YARD_N)

# The basement.
DEEP = -640.0
JOISTS = -95.0
STAIRS_X, STAIRS_Y = (2100.0, 3150.0), (3250.0, 3650.0)
BULKHEAD_X, BULKHEAD_Y = (3100.0, 3450.0), (380.0, YARD_N)
STEPS = 16
CUTTING = 50.0                       # Thickness of the bulkhead's side walls.

TRAMPOLINE = (4150.0, 860.0)
TREEHOUSE = (4560.0, 5060.0, 250.0, 800.0)
DECK = 420.0
POOL = (3300.0, -500.0)
CHUTE = (598.0, 2640.0, 745.0)
CHUTE_PILE = (950.0, 2640.0)
KITCHEN_WINDOW = (-656.0, -264.0, 296.0, 512.0)


# ---------------------------------------------------------------------------
# Materials and meshes
# ---------------------------------------------------------------------------

def plastic(name, color, glow=0.0):
    """A colour of the painted plastic that the mischief props are made of."""
    path = f"{kit.SURFACES}/{name}"
    instance = kit.ASSETS.load_asset(path) if kit.ASSETS.does_asset_exist(path) else None
    if not instance:
        instance = kit.TOOLS.create_asset(name, kit.SURFACES, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    edit = ue.MaterialEditingLibrary
    edit.set_material_instance_parent(instance, kit.load("/Game/House/Materials/M_Mischief"))
    edit.set_material_instance_vector_parameter_value(instance, "Color", ue.LinearColor(*color, 1.0))
    edit.set_material_instance_scalar_parameter_value(instance, "Glow", glow)
    edit.update_material_instance(instance)
    kit.ASSETS.save_loaded_asset(instance, only_if_is_dirty=False)
    return instance


def build_palette():
    p = kit.build_palette()
    p.update(presentation.outdoor_finishes(kit.ASSETS, kit.TOOLS))
    cloth = lambda name, tint, weave=0.4: kit.finish(name, "M_HouseTextile", tint, weave)
    paint = lambda name, tint: kit.finish(name, "M_HousePaint", tint)
    p.update({
        "fence": kit.finish("MI_FenceCedar", "M_HousePaint", (0.40, 0.235, 0.125)),
        "deck": kit.finish("MI_DeckBoards", "M_HouseBoards", (0.43, 0.29, 0.175), 1.0),
        "joist": kit.finish("MI_BasementJoist", "M_HouseBoards", (0.20, 0.135, 0.085), 1.0),
        "bark": kit.finish("MI_Bark", "M_HouseBoards", (0.17, 0.115, 0.075), 1.0),
        "peg": kit.finish("MI_Pegboard", "M_HousePaint", (0.50, 0.38, 0.24)),
        "cardboard": paint("MI_MovingCardboard", (0.46, 0.31, 0.17)),
        "brick": paint("MI_ChimneyBrick", (0.38, 0.155, 0.105)),
        "hedge_core": paint("MI_HedgeCore", (0.035, 0.085, 0.018)),
        "tree_core": paint("MI_TreeCore", (0.075, 0.140, 0.025)),
        "cloth_blue": cloth("MI_LaundryBlue", (0.13, 0.24, 0.48)),
        "cloth_pink": cloth("MI_LaundryPink", (0.62, 0.22, 0.28)),
        "cloth_white": cloth("MI_LaundryWhite", (0.72, 0.70, 0.64)),
        "cloth_mint": cloth("MI_LaundryMint", (0.26, 0.50, 0.40)),
        "cloth_mustard": cloth("MI_LaundryMustard", (0.62, 0.40, 0.08)),
        "awning": cloth("MI_CushionStripe", (0.60, 0.16, 0.12)),
        "white": plastic("MI_ToyWhite", (0.78, 0.76, 0.70)),
        "cream": plastic("MI_ToyCream", (0.70, 0.60, 0.42)),
        "red": plastic("MI_ToyRed", (0.56, 0.045, 0.03)),
        "yellow": plastic("MI_ToyYellow", (0.82, 0.48, 0.02)),
        "orange": plastic("MI_ToyOrange", (0.85, 0.22, 0.02)),
        "pink": plastic("MI_ToyPink", (0.80, 0.22, 0.34)),
        "green": plastic("MI_ToyGreen", (0.07, 0.30, 0.12)),
        "pool_blue": plastic("MI_PoolBlue", (0.05, 0.30, 0.62)),
        "water": plastic("MI_PoolWater", (0.08, 0.42, 0.62), 0.10),
        "steel": plastic("MI_BrushedSteel", (0.32, 0.33, 0.35)),
        "brass": plastic("MI_OldBrass", (0.48, 0.30, 0.09)),
        "boiler": plastic("MI_Boiler", (0.10, 0.135, 0.13)),
        "sausage": plastic("MI_Sausage", (0.36, 0.10, 0.04)),
        "cooler": plastic("MI_Cooler", (0.62, 0.06, 0.05)),
        "basket": plastic("MI_LaundryBasket", (0.30, 0.52, 0.66)),
        "basket_rim": plastic("MI_LaundryBasketRim", (0.60, 0.74, 0.80)),
        "van_paint": plastic("MI_VanPaint", (0.055, 0.235, 0.27)),
        "van_stripe": plastic("MI_VanStripe", (0.42, 0.22, 0.09)),
        "van_trim": plastic("MI_VanTrim", (0.10, 0.10, 0.11)),
        "surf": plastic("MI_Surfboard", (0.85, 0.50, 0.12)),
        "tyre": plastic("MI_Tyre", (0.018, 0.018, 0.02)),
        "glass_dark": plastic("MI_TintedGlass", (0.025, 0.040, 0.055)),
        "lamp": plastic("MI_Headlamp", (0.90, 0.86, 0.70), 0.15),
        "tail": plastic("MI_TailLamp", (0.55, 0.01, 0.01), 0.10),
        "bulb": house_materials.mains_light("MI_WarmBulb", kit.SURFACES, (1.0, 0.62, 0.22), 5.0),
        "tube": house_materials.mains_light("MI_TubeLight", kit.SURFACES, (0.90, 0.95, 1.0), 4.0),
        "ember": plastic("MI_Ember", (1.0, 0.20, 0.02), 4.0),
        "Suburb": house_materials.suburb(),
    })
    # Photographed ground and wood, where dress_imported_assets.py has been run.
    for key, name in (("lawn", "BackyardGrass"), ("meadow", "BackyardGrass"), ("patio", "PatioConcrete"), ("deck", "CedarDeck")):
        path = f"/Game/House/Imported/Materials/MI_PBR_{name}"
        if kit.ASSETS.does_asset_exist(path):
            p[key] = kit.load(path)
    return p


def paint_meshes(p):
    """Gives the models from create_yard_meshes.py their materials. Each slot is named after a finish."""
    for path in kit.ASSETS.list_assets(YARD, recursive=False):
        mesh = kit.load(path.split(".")[0])
        for index, slot in enumerate(mesh.static_materials):
            mesh.set_material(index, p[str(slot.material_slot_name)])
        kit.ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False)


def model(label, name, location, yaw=0.0, *, scale=1.0, channels=OUTDOORS, shadow=True, movable=False, cull=0.0, pitch=0.0, roll=0.0):
    """Places one of our own models. They have no collision of their own."""
    actor = box(label, location, (100, 100, 100), channels=channels, shadow=shadow, movable=movable, cull=cull,
                mesh=kit.load(f"{YARD}/{name}"), rotation=ue.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    actor.set_actor_scale3d(ue.Vector(*scale) if isinstance(scale, tuple) else ue.Vector(scale, scale, scale))
    return actor


def collider(label, center, size, *, yaw=0.0, mantle=False, roll=0.0):
    """An invisible solid, for things whose looks are too fiddly to walk into."""
    return box(f"{label} | Collider", center, size, None, collision="block", hidden=True, mantle=mantle, channels=kit.CHANNELS_ALL,
               rotation=ue.Rotator(yaw=yaw, roll=roll))


def out_of_bounds(label, x0, x1, y0, y1, z0, z1):
    """Stops players, slippers and thrown props, but not the camera."""
    return span(f"{label} | Boundary", x0, x1, y0, y1, z0, z1, None, collision="ramp", hidden=True, channels=kit.CHANNELS_ALL)


def spot(name, front, yaw, floor, archetype, *, leafy=False, dusty=False, width=82.0, voice=None):
    """A hiding spot whose opening is at `front` and faces `yaw`. The kid steps out 125 in front of it."""
    actor = kit.hiding_spot(name, (*front, floor + 91.0), yaw, (22.0, width, 76.0), (125.0, 0.0, -39.0), archetype, voice, dusty)
    actor.set_editor_property("leafy", leafy)
    return actor


def toward(origin, yaw, forward, right=0.0):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return origin[0] + forward * c - right * s, origin[1] + forward * s + right * c


def stairs(label, axis, width, foot, head, z0, z1, step, tread, channels, surface, steps=STEPS):
    """Solid steps under an invisible ramp over their nosings, so feet and cameras never catch on a riser."""
    run, rise = abs(head - foot) / steps, (z1 - z0) / steps
    ahead = 1 if head > foot else -1

    def piece(name, a, b, low, high, material, **kwargs):
        ends = (min(a, b), max(a, b))
        plan = (*ends, *width) if axis == "x" else (*width, *ends)
        return span(f"{label} | {name}", *plan, low, high, material, **kwargs)

    for k in range(1, steps + 1):
        a, b, top = foot + ahead * (k - 1) * run, foot + ahead * k * run, z0 + k * rise
        piece("Step", a, b, z0, top - 5, step, channels=channels)
        piece("Tread", a - ahead * 5, b, top - 5, top, tread, channels=channels)
    # From one tread before the first riser, through every nosing, to the last one; then flat.
    length, climb = steps * run, z1 - z0
    angle, thick = math.atan2(climb, length), 14.0
    u, z = foot + ahead * (length / 2 - run), (z0 + z1) / 2
    u += ahead * math.sin(angle) * thick / 2
    z -= math.cos(angle) * thick / 2
    middle = (width[0] + width[1]) / 2
    yaw = {("x", 1): 0.0, ("x", -1): 180.0, ("y", 1): 90.0, ("y", -1): -90.0}[axis, ahead]
    box(f"{label} | {surface}", (u, middle, z) if axis == "x" else (middle, u, z), (math.hypot(length, climb) + 4.0, width[1] - width[0], thick),
        None, collision="ramp", hidden=True, channels=kit.CHANNELS_ALL, rotation=ue.Rotator(pitch=math.degrees(angle), yaw=yaw))
    piece(f"{surface} top", head - ahead * (run + 4), head, z1 - thick, z1, None, collision="ramp", hidden=True, channels=kit.CHANNELS_ALL)


# ---------------------------------------------------------------------------
# Opening up the house
# ---------------------------------------------------------------------------

def replace_wall(actors, old_label, *args, **kwargs):
    """Hides a solid wall from an earlier script and puts one with openings in its place."""
    old = actors.get(old_label)
    if not old or old.actor_has_tag(kit.TAG):
        raise RuntimeError(f"Yard: '{old_label}' is missing")
    old.modify()
    old.set_actor_hidden_in_game(True)
    old.set_is_temporarily_hidden_in_editor(True)
    old.set_actor_enable_collision(False)
    old.static_mesh_component.set_collision_profile_name("NoCollision")
    old.static_mesh_component.set_cast_shadow(False)
    wall(*args, old.static_mesh_component.get_material(0), **kwargs)


def open_house(p):
    # The painted-backdrop garden outside the kitchen window makes way for the real one.
    for actor in kit.ACTORS.get_all_level_actors():
        if actor.get_actor_label().startswith(("Imp East ", "Imp Backyard East ")):
            kit.ACTORS.destroy_actor(actor)
    actors = {a.get_actor_label(): a for a in kit.ACTORS.get_all_level_actors()}
    back = door_opening(*BACK_DOOR, 0.0)
    replace_wall(actors, "East wall", "Kitchen | Back wall", "y", 2000.0, -1480.0, 1480.0,
                 openings=[back], z0=0.0, z1=625.0, trim=p["trim"], channels=OUTDOORS)
    replace_wall(actors, "North Wing | East Wall", "Hallway | Garage wall", "y", 2000.0, 1480.0, 4480.0,
                 openings=[door_opening(*HALL_DOOR, 0.0)], z0=0.0, z1=650.0, trim=p["trim"], channels=OUTDOORS)

    # The hallway's furniture makes room for the garage door.
    for label, xy, yaw in (("Hallway Lounge Chair", (1205.0, 1610.0), 0.0), ("Hallway Plant East", (1045.0, 1585.0), None)):
        actor = actors[label]
        actor.modify()
        if yaw is not None:
            actor.set_actor_rotation(ue.Rotator(yaw=yaw), False)
        center, _ = actor.get_actor_bounds(False)
        actor.set_actor_location(actor.get_actor_location() + ue.Vector(xy[0] - center.x, xy[1] - center.y, 0.0), False, True)

    # Clapboard over everything that faces the yard and the balcony.
    skin = dict(thick=6.0, channels=OUTDOORS)
    kitchen_window = KITCHEN_WINDOW
    wall("House siding | Kitchen", "y", WALL_E + 3, YARD_S, YARD_N, p["siding"], [back, kitchen_window], z0=0.0, z1=625.0, **skin)
    wall("House siding | Upstairs", "y", WALL_E + 3, kit.UP_S, kit.UP_N, p["siding"],
         [door_opening(*HALL_DOOR), window_opening(3000.0, 3450.0)], z0=kit.FLOOR, z1=kit.WALL_TOP, **skin)
    wall("Garage lining | Hall side", "y", WALL_E + 3, 1530.0, GARAGE_N - 100, p["drywall"], [door_opening(*HALL_DOOR, 0.0)],
         z0=0.0, z1=650.0, thick=6.0, channels=GARAGE)

    # enclose_house.py puts the window in.
    y0, y1, z0, z1 = kitchen_window
    x = WALL_E + 2
    span("Kitchen window outside | Flower box", x + 6, x + 48, y0, y1, z0 - 58, z0 - 18, p["deck"], channels=OUTDOORS)
    for y in (-590.0, -460.0, -330.0):
        model("Kitchen window outside | Flowers", "SM_Flowers", (x + 27, y, z0 - 24), 90.0, scale=0.8, shadow=False, cull=4500.0)

    # A strip of roof along the top, and a gutter.
    box("Kitchen eave | Shingles", (WALL_E + 62, (YARD_S + YARD_N) / 2, 662), (190, YARD_N - YARD_S, 14), p["shingle"], channels=OUTDOORS,
        rotation=ue.Rotator(pitch=-32.0))
    span("Kitchen eave | Gutter", WALL_E + 132, WALL_E + 154, YARD_S, YARD_N, 592, 612, p["trim"], channels=OUTDOORS)
    span("Kitchen eave | Soffit", WALL_E, WALL_E + 140, YARD_S, YARD_N, 600, 606, p["trim"], channels=OUTDOORS, shadow=False)


def sliding_door(p):
    """Glass on the hinge-free side; the open half is wide enough for Mom with her arms full. Both halves stand behind each other
    there, so only one of them has a pane: two would be drawn on top of one another."""
    y0, y1 = BACK_DOOR
    open_to = y0 + 330.0
    for label, x, a, b in (("Fixed", 2012.0, open_to - 12, y1 - 14), ("Slid open", 1988.0, open_to, y1 - 14)):
        if label == "Fixed":
            kit.pane(f"Back door | {label} glass", x - 3, x + 3, a + 4, b - 4, 14, 412, p["glass"], OUTDOORS)
        for c, d, e, f in ((a, a + 12, 0, 430), (b - 12, b, 0, 430), (a, b, 0, 14), (a, b, 412, 430)):
            span(f"Back door | {label} frame", x - 8, x + 8, c, d, e, f, p["trim"], channels=OUTDOORS, shadow=False)
    span("Back door | Handle", 1974, 1980, open_to + 4, open_to + 10, 150, 215, p["ink"], channels=OUTDOORS, shadow=False)
    span("Back door | Threshold", 1946, 2054, y0, y1, 0, 2.5, p["steel"], channels=OUTDOORS, shadow=False)
    furniture("Back door | Doormat", [f"{kit.KENNEY}/rugDoormat/StaticMeshes/rugDoormat"], (2160.0, 800.0), 3.0, 0.0, floor=0.0,
              size=(230.0, 120.0, 3.0), channels=OUTDOORS, shadow=False)


# ---------------------------------------------------------------------------
# Backyard
# ---------------------------------------------------------------------------

def build_ground(p):
    grass = dict(collision="block", channels=OUTDOORS, shadow=False)
    x0, x1, y0, y1 = PATIO
    cut0, cut1 = BULKHEAD_X[0] - CUTTING, BULKHEAD_X[1] + CUTTING
    for a, b, c, d in ((WALL_E, YARD_E + 60, YARD_S - 60, y0), (x1, cut0, y0, y1), (cut1, YARD_E + 60, y0, y1), (GARAGE_E, YARD_E + 60, y1, y1 + 60)):
        span("Backyard | Lawn", a, b, c, d, -70, 0, p["lawn"], **grass)
    span("Patio concrete | Slab", x0, x1, y0, y1, -70, 0, p["patio"], **grass)
    for x in (2350.0, 2650.0):
        span("Patio joint", x - 2, x + 2, y0, y1, 0, 0.6, p["cellar"], channels=OUTDOORS, shadow=False, cull=3000.0)
    for y in (730.0, 1080.0):
        span("Patio joint", x0, x1, y - 2, y + 2, 0, 0.6, p["cellar"], channels=OUTDOORS, shadow=False, cull=3000.0)
    # Beyond the fence: grass to the horizon, with holes where the basement is.
    for a, b, c, d in ((YARD_E + 60, 90000, -90000, 90000), (-90000, YARD_E + 60, -90000, YARD_S - 60), (-90000, YARD_E + 60, kit.UP_N, 90000),
                       (GARAGE_E, YARD_E + 60, YARD_N + 60, kit.UP_N), (WALL_E, GARAGE_E, GARAGE_N, kit.UP_N)):
        span("Beyond the fence | Ground", a, b, c, d, -90, -6, p["meadow"], channels=OUTDOORS, shadow=False)
    span("Beyond the fence | Driveway", GARAGE_E, 8600, 1800, 3000, -6, -3, p["patio"], channels=OUTDOORS, shadow=False)


def fence_part(label, axis, line, inward, u0, u1, d0, d1, z0, z1, material, **kwargs):
    """A box from u0 to u1 along a fence, and from d0 to d1 in from its line."""
    near, far = sorted((line + inward * d0, line + inward * d1))
    plan = (near, far, u0, u1) if axis == "y" else (u0, u1, near, far)
    return span(label, *plan, z0, z1, material, channels=OUTDOORS, **kwargs)


def plank_fence(label, axis, line, inward, a, b, material, *, shadow=True):
    """Planks from a to b on the inside of the line, with the rails and posts in front of them."""
    count = round((b - a) / 31.0)
    for n in range(count):
        u = a + (b - a) * n / count
        lift = ((n * 37) % 11 - 5) * 1.1
        fence_part(f"{label} | Plank", axis, line, inward, u + 1, u + (b - a) / count - 1, 0, 6, 0, FENCE_TOP + lift, material, shadow=shadow)
    for z in (70.0, 350.0):
        fence_part(f"{label} | Rail", axis, line, inward, a, b, 6, 12, z, z + 18, material, shadow=False)
    posts = max(2, round((b - a) / 470.0))
    for n in range(posts + 1):
        u = a + (b - a) * n / posts
        fence_part(f"{label} | Post", axis, line, inward, u - 10, u + 10, 0, 18, 0, FENCE_TOP + 22, material, shadow=False)


def build_fence(p):
    for axis, line, a, b in (("y", YARD_E, YARD_S, YARD_N), ("x", YARD_S, WALL_E, YARD_E), ("x", YARD_N, GARAGE_E, YARD_E)):
        inward = -1 if line > 0 else 1
        plank_fence("Fence", axis, line, inward, a, b, p["fence"])
        # The solid part starts at the face of the planks.
        fence_part("Fence | Solid", axis, line, inward, a - 40, b + 40, 2, -60, -70, FENCE_TOP, None, collision="block", hidden=True)
        fence_part("Fence | Boundary", axis, line, inward, a - 40, b + 40, 2, -60, FENCE_TOP, SKY, None, collision="ramp", hidden=True)
    for label, x0, x1, y0, y1 in (("Backyard | House side", 1990, WALL_E, YARD_S - 60, YARD_N), ("Backyard | Over the garage", GARAGE_E, GARAGE_E + 60, YARD_N, GARAGE_N)):
        out_of_bounds(label, x0, x1, y0, y1, 626 if x0 < WALL_E else 700, SKY)


def build_lid():
    """A bouncy slipper would leave the yard over the top. The rooms get their ceilings from enclose_house.py."""
    lid = out_of_bounds("Backyard | Lid", WALL_E, YARD_E, YARD_S, YARD_N, SKY, SKY + 50)
    lid.static_mesh_component.set_editor_property("can_ever_affect_navigation", False)


def build_patio(p):
    x0, x1, y0, y1 = PATIO
    top = 470.0
    for x, y in ((2480.0, 420.0), (2905.0, 420.0), (2905.0, 1385.0)):
        span("Pergola | Upright", x - 12, x + 12, y - 12, y + 12, 0, top, p["deck"], collision="block", channels=OUTDOORS)
    for y in (420.0, 1385.0):
        span("Pergola | Beam", x0, x1, y - 9, y + 9, top, top + 26, p["deck"], channels=OUTDOORS)
    count = 22
    for n in range(count):
        x = x0 + 30 + (x1 - x0 - 60) * n / (count - 1)
        span("Pergola | Slat", x - 9, x + 9, 390, y1 - 4, top + 26, top + 44, p["deck"], channels=OUTDOORS)
    out_of_bounds("Pergola roof", x0, x1, 390, y1, top + 20, top + 44)
    for y in (640.0, 1180.0):
        model("Pergola | Party lights", "SM_BulbString", (2490.0, y, top - 4), 0.0, scale=(1.08, 1, 1), shadow=False)

    # Clear of the straight run from the lawn to the back door.
    table = (2720.0, 920.0)
    cute("Patio table", "Furniture/SM_Kitchen_Table_09", table, 128.0, 90.0, floor=0.0, size=(270.0, 150.0, 128.0), collision="block", mantle=True,
         channels=OUTDOORS)
    for n, (dx, dy, yaw) in enumerate(((-70, -118, 90), (70, -118, 90), (-70, 118, -90), (94, 128, -70))):
        cute(f"Patio chair {n + 1}", "Furniture/SM_Chair_17", (table[0] + dx, table[1] + dy), 92.0, yaw, floor=0.0, collision="block", channels=OUTDOORS)
    model("Patio grill", "SM_Grill", (2345.0, 1330.0, 0.0), 270.0)
    collider("Patio grill", (2358.0, 1324.0, 74.0), (190.0, 150.0, 148.0), mantle=True)
    for x, y, sub, h in ((2110.0, 1370.0, "SM_Plants_05", 190.0), (2890.0, 480.0, "SM_Plants_19", 150.0)):
        cute("Patio planter", f"Plants/{sub}", (x, y), h, 30.0, floor=0.0, channels=OUTDOORS)


def build_bulkhead(p):
    """Concrete steps from the lawn down to the storage room."""
    (x0, x1), (y0, y1) = BULKHEAD_X, BULKHEAD_Y
    stairs("Bulkhead", "y", BULKHEAD_X, y1, y0, DEEP, 0.0, p["cellar"], p["patio"], OUTDOORS, "concrete ramp")
    for a, b in ((x0 - CUTTING, x0), (x1, x1 + CUTTING)):
        span("Bulkhead | Side wall", a, b, y0, y1, DEEP, 100.0, p["block"], collision="block", mantle=True, channels=OUTDOORS)
        span("Bulkhead | Coping", a - 6, b + 6, y0 - 6, y1, 100.0, 108.0, p["patio"], channels=OUTDOORS)


def build_trampoline():
    x, y = TRAMPOLINE
    actor = kit.ACTORS.spawn_actor_from_class(ue.HouseTrampoline, ue.Vector(x, y, 0.0), ue.Rotator())
    kit.tag_actor(actor, "Trampoline")
    targets = ((sum(BALCONY_GAP) / 2, 1580.0, kit.FLOOR), (4740.0, 640.0, DECK))
    actor.set_editor_property("landings", [ue.Vector(a - x, b - y, c) for a, b, c in targets])


def build_treehouse(p):
    x0, x1, y0, y1 = TREEHOUSE
    out = dict(channels=OUTDOORS)
    trunk = (5130.0, 610.0)
    model("Treehouse | Old tree", "SM_Tree", (*trunk, 0.0), 20.0, scale=(1.24, 1.24, 1.38))
    box("Treehouse | Trunk | Collider", (*trunk, SKY / 2), (112, 112, SKY), None, collision="block", hidden=True, mesh=kit.CYLINDER, channels=kit.CHANNELS_ALL)
    span("Treehouse | Wood deck", x0, x1, y0, y1, DECK - 22, DECK, p["deck"], collision="block", **out)
    for x in (x0 + 14, x1 - 14):
        for y in (y0 + 14, y1 - 14):
            span("Treehouse | Leg", x - 13, x + 13, y - 13, y + 13, 0, DECK - 22, p["fence"], collision="block", **out)
    for x in (x0 + 10, x1 - 10):
        span("Treehouse | Beam", x - 9, x + 9, y0, y1, DECK - 44, DECK - 22, p["fence"], **out)

    def rail(u0, u1, v0, v1):
        span("Treehouse | Railing | Collider", u0, u1, v0, v1, DECK, DECK + 96, None, collision="block", hidden=True, mantle=True, channels=kit.CHANNELS_ALL)
        along_x = u1 - u0 > v1 - v0
        span("Treehouse | Railing", u0, u1, v0, v1, DECK + 86, DECK + 98, p["fence"], **out)
        count = max(2, round((u1 - u0 if along_x else v1 - v0) / 46.0))
        for n in range(count + 1):
            t = n / count
            x, y = (u0 + 5 + (u1 - u0 - 10) * t, (v0 + v1) / 2) if along_x else ((u0 + u1) / 2, v0 + 5 + (v1 - v0 - 10) * t)
            span("Treehouse | Baluster", x - 5, x + 5, y - 5, y + 5, DECK, DECK + 86, p["fence"], **out)

    rail(x0, x0 + 12, y0, 470.0)
    rail(x0, x1, y1 - 12, y1)
    rail(x1 - 12, x1, 520.0, y1 - 12)

    # The hut stands in the corner away from the trampoline.
    hx0, hx1, hy0, hy1 = 4815.0, 5056.0, 254.0, 512.0
    for a, b, c, d, z0, z1 in ((hx1 - 8, hx1, hy0, hy1, 0, 226), (hx0, hx1, hy0, hy0 + 8, 0, 226), (hx0, hx1, hy1 - 8, hy1, 0, 226),
                               (hx0, hx0 + 8, hy0, 312, 0, 226), (hx0, hx0 + 8, 454, hy1, 0, 226), (hx0, hx0 + 8, 312, 454, 188, 226)):
        span("Treehouse hut | Wall", a, b, c, d, DECK + z0, DECK + z1, p["fence"], **out)
    span("Treehouse hut | Dark", hx0 + 14, hx0 + 18, 312, 454, DECK, DECK + 188, p["ink"], channels=OUTDOORS, shadow=False)
    for y, width in ((342.0, 62.0), (424.0, 62.0)):
        box("Treehouse hut | Curtain", (hx0 + 4, y, DECK + 100), (6, width, 170), p["cloth_mustard"], movable=True, **out)
    for side in (-1, 1):
        box("Treehouse hut | Roof", ((hx0 + hx1) / 2 - 6, (hy0 + hy1) / 2 + side * 70, DECK + 262), (284, 168, 9), p["shingle"],
            rotation=ue.Rotator(roll=side * 28.0), **out)
    collider("Treehouse hut", ((hx0 + hx1) / 2, (hy0 + hy1) / 2, DECK + 113), (hx1 - hx0, hy1 - hy0, 226))
    collider("Treehouse hut roof", ((hx0 + hx1) / 2, (hy0 + hy1) / 2, DECK + 262), (hx1 - hx0, 130, 72))
    spot("Treehouse hideout", (hx0 - 18, 383.0), 180.0, DECK, SPOTS.SLIDING_CURTAIN)

    # A plank ramp up from the lawn.
    width, foot = (4575.0, 4790.0), -500.0
    angle = math.atan2(DECK, y0 - foot)
    length = math.hypot(DECK, y0 - foot)
    normal = 8.0
    center = (sum(width) / 2, (foot + y0) / 2 + math.sin(angle) * normal, DECK / 2 - math.cos(angle) * normal)
    box("Treehouse | Walk ramp", center, (length + 8, width[1] - width[0], normal * 2), p["deck"], collision="ramp", channels=OUTDOORS,
        rotation=ue.Rotator(pitch=math.degrees(angle), yaw=90.0))
    for n in range(1, 18):
        t = n / 18
        box("Treehouse | Slat", (center[0], foot + (y0 - foot) * t, DECK * t + 1), (12, width[1] - width[0] - 12, 5), p["fence"],
            rotation=ue.Rotator(pitch=math.degrees(angle), yaw=90.0), cull=5000.0, **out)
    span("Treehouse | Ramp leg", width[0] + 4, width[0] + 22, -120, -102, 0, 205, p["fence"], **out)
    span("Treehouse | Ramp leg", width[1] - 22, width[1] - 4, -120, -102, 0, 205, p["fence"], **out)

    # A cardboard telescope, for keeping an eye on the back door.
    lookout = (4590.0, 420.0)
    box("Treehouse | Telescope", (*lookout, DECK + 138), (16, 16, 92), p["red"], mesh=kit.CYLINDER, rotation=ue.Rotator(pitch=-72.0, yaw=205.0), **out)
    span("Treehouse | Telescope stand", lookout[0] - 4, lookout[0] + 4, lookout[1] - 4, lookout[1] + 4, DECK, DECK + 132, p["steel"], **out)


def leafy_spot(name, mesh, at, yaw, depth, width, height, scale=1.0):
    """A bush to dive into. It can move, so the hiding spot shakes it when the kid inside sneezes or shuffles."""
    model(f"{name} | Leaves", mesh, (*at, 0.0), yaw + 90.0 if mesh == "SM_Hedge" else yaw, scale=scale, movable=True)
    collider(name, (*at, height / 2), (depth, width, height), yaw=yaw)
    spot(name, toward(at, yaw, depth / 2 + 24), yaw, 0.0, SPOTS.SLIDING_CURTAIN, leafy=True)


def build_garden(p):
    # Hedges along the fence, with three that are hollow.
    for x in (2290.0, 3290.0, 3730.0, 4170.0):
        model("Garden | Hedge", "SM_Hedge", (x, -1385.0, 0.0), 0.0)
        collider("Garden | Hedge", (x, -1385.0, 95.0), (400.0, 150.0, 190.0))
    for y in (-620.0, 1010.0):
        model("Garden | Hedge", "SM_Hedge", (5305.0, y, 0.0), 90.0)
        collider("Garden | Hedge", (5305.0, y, 95.0), (150.0, 400.0, 190.0))
    leafy_spot("Garden hedge", "SM_Hedge", (2790.0, -1375.0), 90.0, 160.0, 400.0, 195.0)
    leafy_spot("Rustling bush", "SM_Bush", (5255.0, -170.0), 180.0, 210.0, 220.0, 185.0, 1.05)
    leafy_spot("Round topiary", "SM_Bush", (3960.0, -330.0), 180.0, 220.0, 220.0, 205.0, 1.12)
    for x, y, yaw in ((2125.0, -900.0, 90.0), (2125.0, -120.0, 90.0), (2125.0, 190.0, 90.0), (3560.0, 560.0, 80.0), (3560.0, 960.0, 95.0),
                      (4990.0, -60.0, 10.0), (3060.0, -1290.0, 0.0), (4440.0, -1300.0, 20.0)):
        model("Garden | Flowers", "SM_Flowers", (x, y, 0.0), yaw, shadow=False, cull=4500.0)

    # Doghouse. The dog is imaginary; the kid inside is not.
    home, face = (4930.0, -1160.0), 152.0
    model("Doghouse | House", "SM_Doghouse", (*home, 0.0), face)
    collider("Doghouse", (*home, 74.0), (200.0, 190.0, 148.0), yaw=face)
    collider("Doghouse roof", (*home, 186.0), (236.0, 96.0, 92.0), yaw=face)
    spot("Doghouse", toward(home, face, 124.0), face, 0.0, SPOTS.UNDER_COVER, dusty=True, width=70.0)
    bowl = toward(home, face, 190.0, -120.0)
    box("Doghouse | Bowl", (*bowl, 7.0), (48, 48, 14), p["pool_blue"], mesh=kit.CYLINDER, channels=OUTDOORS)

    # Paddling pool: low enough to wade into.
    x, y = POOL
    model("Kiddie pool | Rings", "SM_KiddiePool", (x, y, 0.0), shadow=True)
    span("Kiddie pool | Water", x - 245, x + 245, y - 245, y + 245, 17, 20, p["water"], mesh=kit.CYLINDER, channels=OUTDOORS, shadow=False)
    for n in range(16):
        a = 360.0 * n / 16
        cx, cy = toward((x, y), a, 258.0)
        box("Kiddie pool | Rim collider", (cx, cy, 19.0), (30.0, 106.0, 38.0), None, collision="ramp", hidden=True, channels=kit.CHANNELS_ALL,
            rotation=ue.Rotator(yaw=a))


# ---------------------------------------------------------------------------
# Garage and balcony
# ---------------------------------------------------------------------------

def build_garage(p):
    indoors = dict(channels=GARAGE)
    (sx0, sx1), (sy0, sy1) = STAIRS_X, STAIRS_Y
    for a, b, c, d in ((WALL_E, GARAGE_E, YARD_N, sy0), (WALL_E, sx0, sy0, GARAGE_N), (sx1, GARAGE_E, sy0, GARAGE_N), (sx0, sx1, sy1, GARAGE_N)):
        span("Garage concrete | Floor", a, b, c, d, -70, 0, p["garage"], collision="block", **indoors)
    wall("Garage | South wall", "x", 1480.0, WALL_E, GARAGE_E, p["drywall"], [door_opening(*SIDE_DOOR, 0.0)], z0=0.0, z1=650.0, trim=p["trim"],
         **indoors)
    wall("Garage | East wall", "y", 4400.0, 1530.0, GARAGE_N, p["drywall"], z0=0.0, z1=650.0, **indoors)
    wall("Garage | North wall", "x", 3700.0, WALL_E, 4350.0, p["drywall"], z0=0.0, z1=650.0, **indoors)
    span("Garage | Ceiling", WALL_E, GARAGE_E, YARD_N, GARAGE_N, 650, 675, p["drywall"], collision="block", **indoors)
    wall("Garage siding | South", "x", YARD_N - 3, WALL_E, GARAGE_E, p["siding"], [door_opening(*SIDE_DOOR, 0.0)], z0=0.0, z1=kit.FLOOR, thick=6.0,
         channels=OUTDOORS)
    span("Garage siding | East", GARAGE_E, GARAGE_E + 6, YARD_N, GARAGE_N, 0, kit.FLOOR, p["siding"], channels=OUTDOORS)

    # The big door is down, inside and out.
    for x, channels in ((4344.0, GARAGE), (GARAGE_E + 8, OUTDOORS)):
        for row in range(5):
            for column in range(4):
                y, z = 1906.0 + column * 247.0, 6.0 + row * 85.0
                span("Garage door | Panel", x - 3, x + 3, y, y + 241, z, z + 80, p["white"], channels=channels, shadow=False)
        span("Garage door | Backing", x - 1, x + 1, 1890, 2900, 0, 438, p["steel"], channels=channels, shadow=False)
    for y in (1886.0, 2904.0):
        span("Garage door | Track", 4326, 4350, y - 6, y + 6, 0, 470, p["steel"], **indoors)
    span("Garage door | Opener", 4020, 4140, 2360, 2440, 560, 610, p["steel"], **indoors)
    span("Garage door | Opener arm", 4140, 4345, 2394, 2406, 585, 597, p["steel"], **indoors)

    # The minivan: hop on the bonnet, then the roof, run round it or crouch behind a wheel.
    van = (3320.0, 2390.0)
    model("Minivan | Body", "SM_Minivan", (*van, 0.0), 0.0, channels=GARAGE)
    collider("Minivan body", (van[0], van[1], 57.0), (904.0, 356.0, 114.0), mantle=True)
    collider("Minivan cabin", (van[0] - 138.0, van[1], 189.0), (600.0, 316.0, 154.0), mantle=True)
    spot("Minivan trunk", (van[0] - 478.0, van[1]), 180.0, 0.0, SPOTS.HINGED_DOOR)

    moving_boxes("Moving boxes", (4190.0, 1690.0), 180.0, 0.0, GARAGE)
    model("Garage workbench", "SM_Workbench", (3660.0, 3598.0, 0.0), 0.0, channels=GARAGE)
    collider("Garage workbench", (3660.0, 3600.0, 62.0), (330.0, 96.0, 124.0), mantle=True)
    for x in (3985.0, 4232.0):
        model("Garage shelves", "SM_GarageShelf", (x, 3612.0, 0.0), 0.0, channels=GARAGE)
        collider("Garage shelves", (x, 3612.0, 155.0), (244.0, 74.0, 310.0))
    for label, mesh, x, scale in (("Garage bike", "SM_BikeMom", 3190.0, 1.15), ("Garage kid's bike", "SM_BikeKid", 3540.0, 1.15)):
        model(label, mesh, (x, 1578.0, 0.0), 0.0, scale=scale, channels=GARAGE, roll=-9.0)
        collider(label, (x, 1566.0, 60.0), (300.0 if x < 3400 else 190.0, 60.0, 120.0))
    kenney("Garage bin", "trashcan", ["trashcan"], (4270.0, 2990.0), 130.0, 180.0, floor=0.0, collision="block", channels=GARAGE)
    span("Garage oil stain", 3120, 3330, 2320, 2470, 0, 0.6, p["ink"], mesh=kit.CYLINDER, shadow=False, **indoors)

    # Round the stairwell: a railing low enough to vault.
    for label, a, b, c, d in (("long", sx0 - 12, sx1, sy0 - 16, sy0 - 4), ("end", sx0 - 12, sx0, sy0 - 4, sy1)):
        span(f"Garage stair rail {label} | Collider", a, b, c, d, 0, 106, None, collision="block", hidden=True, mantle=True, channels=kit.CHANNELS_ALL)
        span(f"Garage stair rail {label}", a, b, c, d, 94, 108, p["lightoak"], **indoors)
        count = round(max(b - a, d - c) / 40.0)
        for n in range(count + 1):
            t = n / count
            x, y = (a + 6 + (b - a - 12) * t, (c + d) / 2) if b - a > d - c else ((a + b) / 2, c + 6 + (d - c - 12) * t)
            span("Garage stair rail | Baluster", x - 4, x + 4, y - 4, y + 4, 0, 94, p["trim"], **indoors)

    for y, lumens in ((1980.0, 2600.0), (3000.0, 2600.0)):
        span("Garage tube light | Tray", 3010, 3610, y - 22, y + 22, 636, 650, p["white"], shadow=False, **indoors)
        span("Garage tube light | Glow", 3020, 3600, y - 9, y + 9, 626, 636, p["tube"], shadow=False, **indoors)
        bulb(f"Garage | Tube light {y:.0f}", (3250.0, y, 500.0), lumens, 1700.0, 4700.0, GARAGE)


def moving_boxes(name, at, yaw, floor, channels):
    """A fort of cardboard with a gap at the front. The loose ones shake with whoever is inside."""
    for n, (forward, right, size, height, turn, lift, kind) in enumerate((
            (0, -62, 132, 128, 4, 0, "Closed"), (6, 74, 122, 112, -7, 0, "Open"), (-12, -48, 112, 92, 13, 128, "Closed"), (-18, 70, 92, 80, -18, 112, "Closed"))):
        kenney(f"{name} | Box {n + 1}", f"cardboardBox{kind}", [f"cardboardBox{kind}"], toward(at, yaw, forward, right), height, yaw + turn,
               floor=floor + lift, size=(size, size, height), movable=True, channels=channels)
    collider(name, (*at, floor + 105.0), (134.0, 270.0, 210.0), yaw=yaw)
    spot(name, toward(at, yaw, 90.0), yaw, floor, SPOTS.LIFT_LID, dusty=True)


def build_balcony(p):
    out = dict(channels=OUTDOORS)
    deck, rail = kit.FLOOR, kit.FLOOR + 112.0
    span("Balcony | Wood deck", WALL_E, GARAGE_E, YARD_N, BALCONY_N, 675, deck, p["deck"], collision="block", **out)
    span("Garage roof | Shingles", WALL_E, GARAGE_E, BALCONY_N, GARAGE_N, 675, deck, p["shingle"], collision="block", **out)
    span("Balcony | Fascia", WALL_E, GARAGE_E + 8, YARD_N - 10, YARD_N - 4, 660, deck + 4, p["trim"], **out)
    gap0, gap1 = BALCONY_GAP
    for a, b, c, d in ((WALL_E, gap0, YARD_N + 4, YARD_N + 16), (gap1, GARAGE_E, YARD_N + 4, YARD_N + 16),
                       (GARAGE_E - 16, GARAGE_E - 4, YARD_N + 4, BALCONY_N), (WALL_E, GARAGE_E, BALCONY_N - 16, BALCONY_N - 4)):
        along_x = b - a > d - c
        span("Balcony | Handrail", a, b, c, d, rail - 12, rail, p["trim"], **out)
        count = max(1, round((b - a if along_x else d - c) / 44.0))
        for n in range(count + 1):
            t = n / count
            x, y = (a + 6 + (b - a - 12) * t, (c + d) / 2) if along_x else ((a + b) / 2, c + 6 + (d - c - 12) * t)
            span("Balcony | Baluster", x - 4, x + 4, y - 4, y + 4, deck, rail - 12, p["trim"], **out)
        # Only the gap above the trampoline leads down.
        out_of_bounds("Balcony | Railing", a, b, c, d, deck, SKY)
    for x in (gap0, gap1):
        span("Balcony | Gap flag", x - 7, x + 7, YARD_N + 3, YARD_N + 17, deck, rail + 46, p["yellow"], **out)

    cute("Balcony bench", "Furniture/SM_Couch_08", (2900.0, 2010.0), 130.0, -90.0, floor=deck, collision="block", mantle=True, channels=OUTDOORS)
    cute("Balcony coffee table", "Furniture/SM_Coffee_Table_03", (2900.0, 1830.0), 58.0, 0.0, floor=deck, collision="block", mantle=True, channels=OUTDOORS)
    for x, y, sub, h in ((2500.0, 2035.0, "SM_Plants_15", 190.0), (3330.0, 2035.0, "SM_Plants_05", 180.0), (4370.0, 2020.0, "SM_Plants_19", 170.0)):
        cute("Balcony planter", f"Plants/{sub}", (x, y), h, 60.0, floor=deck, channels=OUTDOORS)
    for x in (2160.0, 2960.0, 3760.0):
        span("Balcony | Light pole", x - 5, x + 5, BALCONY_N - 14, BALCONY_N - 6, deck, deck + 330, p["deck"], **out)
    for x in (2560.0, 3360.0):
        model("Balcony | Party lights", "SM_BulbString", (x, BALCONY_N - 10, deck + 326), 0.0, shadow=False)


# ---------------------------------------------------------------------------
# Basement
# ---------------------------------------------------------------------------

def bulb(label, location, lumens, radius, kelvin, channels):
    light = kit.point_light(label, location, lumens, radius, kelvin, channels, source_radius=12.0)
    light.get_component_by_class(ue.PointLightComponent).set_editor_property("max_draw_distance", 3400.0)
    return light


def build_basement(p):
    down = dict(channels=BASEMENT)
    ceiling = -70.0
    (sx0, sx1), (sy0, sy1) = STAIRS_X, STAIRS_Y
    solid = dict(z0=DEEP, z1=ceiling, **down)
    door = lambda a, b: (a, b, DEEP, DEEP + kit.DOOR_H)
    span("Basement concrete | Floor", 600, 3750, YARD_N, GARAGE_N, DEEP - 60, DEEP, p["cellar"], collision="block", **down)
    for a, b, c, d in ((700, 2000, 2100, 3650), (2100, 3650, 1530, 3150)):
        span("Basement | Ceiling", a, b, c, d, JOISTS, ceiling, p["joist"], collision="block", **down)
        for n in range(1, round((b - a) / 110.0)):
            x = a + 110.0 * n
            span("Basement | Joist", x - 7, x + 7, c, d, JOISTS - 26, JOISTS, p["joist"], shadow=False, **down)
    block = p["block"]
    wall("Laundry room | West wall", "y", 650.0, 2000.0, GARAGE_N, block, **solid)
    wall("Laundry room | South wall", "x", 2050.0, 700.0, 2000.0, block, **solid)
    wall("Basement | North wall", "x", 3700.0, 700.0, 3750.0, block, **solid)
    wall("Basement | Partition", "y", 2050.0, YARD_N, 3650.0, block,
         [door(2200.0, 2580.0), (2850.0, 3050.0, DEEP, DEEP + 152.0), door(sy0, sy1)], trim=p["joist"], **solid)
    wall("Storage room | South wall", "x", 1480.0, 2100.0, 3750.0, block, [door(*BULKHEAD_X)], trim=p["joist"], **solid)
    wall("Storage room | East wall", "y", 3700.0, 1530.0, 3650.0, block, **solid)
    wall("Storage room | Stair wall", "x", 3200.0, 2100.0, 3650.0, block, **solid)
    # Earth behind the top of the stairs, so the stairwell has an end.
    span("Basement | Stairwell end", sx1, sx1 + 60, sy0, sy1, DEEP, ceiling, block, collision="block", **down)
    for y in (sy0 - 3, sy1 + 3):
        span("Basement | Stairwell lining", sx0, sx1, y - 3, y + 3, ceiling, 0, p["garage"], **down)
    stairs("Basement stairs", "x", STAIRS_Y, sx0, sx1, DEEP, 0.0, p["joist"], p["deck"], BASEMENT, "Walk ramp")

    build_laundry_room(p)
    build_storage_room(p)


def build_laundry_room(p):
    down = dict(channels=BASEMENT)
    # The chute comes out of the wall above a heap of washing.
    x, y = 704.0, CHUTE[1]
    for a, b, c, d in ((y - 74, y - 60, -420, -260), (y + 60, y + 74, -420, -260), (y - 74, y + 74, -274, -260), (y - 74, y + 74, -420, -406)):
        span("Laundry chute | Mouth", x - 6, x + 26, a, b, c, d, p["steel"], shadow=False, **down)
    span("Laundry chute | Dark", x - 5, x - 2, y - 60, y + 60, -406, -274, p["ink"], shadow=False, **down)
    box("Laundry chute | Lip", (x + 66, y, -436), (120, 122, 6), p["steel"], rotation=ue.Rotator(pitch=-28.0), **down)
    model("Laundry chute | Washing pile", "SM_LaundryPile", (*CHUTE_PILE, DEEP), 30.0, scale=(1.05, 1.05, 1.0), channels=BASEMENT)
    chute = kit.ACTORS.spawn_actor_from_class(ue.HouseLaundryChute, ue.Vector(*CHUTE), ue.Rotator(yaw=180.0))
    kit.tag_actor(chute, "Laundry chute")
    way = ((562, y, 775), (640, y, 745), (655, y, 600), (655, y, -290), (720, y, -345), (820, y, -420), (*CHUTE_PILE, DEEP + 106))
    chute.set_editor_property("slide", [ue.Vector(CHUTE[0] - a, CHUTE[1] - b, c - CHUTE[2]) for a, b, c in way])

    # The washing machine itself is placed by place_mischief.py: it is one of the noisy appliances.
    collider("Basement washer", (1100.0, 3585.0, DEEP + 82.0), (128.0, 120.0, 164.0), mantle=True)
    span("Tumble dryer | Body", 1180, 1304, 3530, 3646, DEEP + 4, DEEP + 164, p["white"], collision="block", mantle=True, **down)
    span("Tumble dryer | Dials", 1184, 1300, 3526, 3530, DEEP + 132, DEEP + 160, p["steel"], shadow=False, **down)
    for part, width, depth, key in (("Door", 96, 0, "steel"), ("Porthole", 74, 2, "ink")):
        box(f"Tumble dryer | {part}", (1242, 3527 - depth, DEEP + 72), (width, width, 6), p[key], mesh=kit.CYLINDER, rotation=ue.Rotator(roll=90.0), **down)
    span("Laundry | Shelf", 1030, 1330, 3590, 3650, DEEP + 286, DEEP + 294, p["deck"], **down)
    for n, (dx, w, h, key) in enumerate(((20, 34, 52, "orange"), (62, 30, 44, "pool_blue"), (104, 40, 40, "white"), (170, 34, 56, "green"), (222, 46, 34, "pink"))):
        span("Laundry | Soap", 1030 + dx, 1030 + dx + w, 3604, 3636, DEEP + 294, DEEP + 294 + h, p[key], shadow=False, **down)

    basket = (1560.0, 3555.0)
    model("Laundry basket | Basket", "SM_LaundryBasket", (*basket, DEEP), 90.0, scale=1.05, channels=BASEMENT, movable=True)
    collider("Laundry basket", (*basket, DEEP + 56.0), (226.0, 164.0, 112.0), mantle=True)
    spot("Laundry basket", (basket[0], basket[1] - 106.0), -90.0, DEEP, SPOTS.LIFT_LID, width=76.0)

    boiler = (830.0, 2330.0)
    model("Boiler", "SM_Furnace", (*boiler, DEEP), 0.0, scale=(0.82, 0.82, 1.02), channels=BASEMENT)
    box("Boiler | Collider", (*boiler, DEEP + 160), (164, 164, 320), None, collision="block", hidden=True, mesh=kit.CYLINDER, channels=kit.CHANNELS_ALL)

    for y in (2900.0, 3180.0):
        model("Laundry | Clothes line", "SM_ClothesLine", (1400.0, y, -150.0), 0.0, scale=(1.5, 1.0, 1.12), channels=BASEMENT, shadow=False)
    round_rug("Laundry | Old rug", (1380.0, 3000.0), (560.0, 380.0), p["playrug"])
    cute("Laundry | Ironing chair", "Furniture/SM_Chair_17", (1880.0, 2180.0), 92.0, 120.0, floor=DEEP, collision="block", channels=BASEMENT)

    for x, y, lumens in ((1120.0, 3120.0, 820.0), (1650.0, 2560.0, 700.0)):
        pendant(p, "Laundry room", x, y, lumens)
    bulb("Laundry room | Boiler glow", (960.0, 2330.0, DEEP + 90), 420.0, 420.0, 1900.0, BASEMENT)


def round_rug(label, at, size, material):
    span(label, at[0] - size[0] / 2, at[0] + size[0] / 2, at[1] - size[1] / 2, at[1] + size[1] / 2, DEEP, DEEP + 2.5, material, mesh=kit.CYLINDER,
         channels=BASEMENT, shadow=False)


def pendant(p, room, x, y, lumens):
    """A bare bulb on a wire."""
    z = JOISTS - 150.0
    span(f"{room} | Wire", x - 1.5, x + 1.5, y - 1.5, y + 1.5, z, JOISTS, p["ink"], channels=BASEMENT, shadow=False)
    box(f"{room} | Bulb", (x, y, z - 10), (20, 20, 26), p["bulb"], mesh=kit.SPHERE, channels=BASEMENT, shadow=False)
    return bulb(f"{room} | Bulb light {x:.0f}", (x, y, z - 34), lumens, 1050.0, 2550.0, BASEMENT)


def stair_lamp(p):
    """A bulb under a tin shade, on the wall beside the creaky stairs, two metres over the step below it."""
    x, z, wall = 2592.0, -110.0, STAIRS_Y[1]
    for part, half, y0, y1, z0, z1, mesh in (("Plate", 10, wall - 4, wall, 0, 34, kit.CUBE), ("Arm", 2.5, wall - 28, wall - 3, 20, 25, kit.CUBE),
                                             ("Shade", 17, wall - 45, wall - 11, 12, 21, kit.CYLINDER)):
        span(f"Creaky stairs | Lamp {part.lower()}", x - half, x + half, y0, y1, z + z0, z + z1, p["ink"], mesh=mesh, channels=BASEMENT, shadow=False)
    box("Creaky stairs | Bulb", (x, wall - 28, z), (20, 20, 26), p["bulb"], mesh=kit.SPHERE, channels=BASEMENT, shadow=False)
    return bulb("Creaky stairs | Bulb light", (x, wall - 70, z - 12), 420.0, 1050.0, 2550.0, BASEMENT)


def build_storage_room(p):
    breaker = kit.ACTORS.spawn_actor_from_class(ue.HouseBreakerBox, ue.Vector(2102.0, 2715.0, DEEP + 190.0), ue.Rotator())
    kit.tag_actor(breaker, "House breaker box")
    span("Breaker box | Conduit", 2100, 2110, 2707, 2723, DEEP + 250, JOISTS, p["steel"], channels=BASEMENT, shadow=False)

    moving_boxes("Forgotten boxes", (2360.0, 1625.0), 90.0, DEEP, BASEMENT)
    for y in (1980.0, 2240.0):
        model("Storage shelves", "SM_GarageShelf", (3612.0, y, DEEP), -90.0, channels=BASEMENT)
        collider("Storage shelves", (3612.0, y, DEEP + 155.0), (74.0, 244.0, 310.0))
    model("Water heater", "SM_WaterHeater", (3560.0, 3060.0, DEEP), 180.0, channels=BASEMENT)
    box("Water heater | Collider", (3560.0, 3060.0, DEEP + 120), (114, 114, 240), None, collision="block", hidden=True, mesh=kit.CYLINDER, channels=kit.CHANNELS_ALL)

    # A crawlspace under the stairs you can hear people coming down.
    x, y = 2860.0, 3148.0
    span("Crawlspace | Dark", x - 62, x + 62, y - 2, y, DEEP, DEEP + 150, p["ink"], channels=BASEMENT, shadow=False)
    for a, b, c, d in ((x - 76, x - 62, 0, 164), (x + 62, x + 76, 0, 164), (x - 62, x + 62, 150, 164)):
        span("Crawlspace | Casing", a, b, y - 10, y + 2, DEEP + c, DEEP + d, p["joist"], channels=BASEMENT, shadow=False)
    box("Crawlspace | Door", (x, y - 6, DEEP + 76), (122, 6, 146), p["deck"], movable=True, channels=BASEMENT)
    spot("Under the creaky stairs", (x, y - 26), -90.0, DEEP, SPOTS.HINGED_DOOR, dusty=True)

    island = (2880.0, 2380.0)
    cute("Storage | Old sofa", "Furniture/SM_Couch_11", island, 140.0, 90.0, floor=DEEP, collision="block", mantle=True, channels=BASEMENT)
    cute("Storage | Exercise bike nobody uses", "Decorations/SM_ExerciseBike_01", (2560.0, 2960.0), 200.0, 200.0, floor=DEEP, collision="block", channels=BASEMENT)
    kenney("Storage | Broken lamp", "lampRoundFloor", ["lampRoundFloor"], (3180.0, 2390.0), 190.0, 0.0, floor=DEEP, collision="block", channels=BASEMENT)
    round_rug("Storage | Rolled-out rug", (2880.0, 2200.0), (480.0, 340.0), p["plush"])
    for x, y, lumens in ((2560.0, 2420.0, 800.0), (3280.0, 2020.0, 700.0)):
        pendant(p, "Storage room", x, y, lumens)
    stair_lamp(p)


# ---------------------------------------------------------------------------
# Throwables
# ---------------------------------------------------------------------------

def build_props(p):
    ducky = kit.load(f"{YARD}/SM_RubberDuck")
    kit.ensure_collision(ducky)
    kit.yeet_prop("the rubber duck", ducky, (POOL[0] + 60, POOL[1] - 90), (64.0, 42.0, 48.0), floor=18.0, yaw=200.0)
    kit.yeet_prop("the football", kit.SPHERE, (3650.0, -900.0), (52.0, 52.0, 52.0), p["orange"], floor=0.0)
    kit.yeet_prop("the watering can", kit.CYLINDER, (3640.0, 330.0), (34.0, 34.0, 44.0), p["green"], floor=0.0)
    kit.yeet_prop("the ketchup bottle", kit.CYLINDER, (2670.0, 900.0), (15.0, 15.0, 34.0), p["red"], floor=128.0)
    kit.yeet_prop("the paint tin", kit.CYLINDER, (3560.0, 3580.0), (28.0, 28.0, 32.0), p["pool_blue"], floor=124.0)
    kit.yeet_prop("the car wax", kit.CYLINDER, (4080.0, 2930.0), (26.0, 26.0, 30.0), p["yellow"], floor=0.0)
    kit.yeet_prop("the soap powder", kit.CUBE, (1240.0, 3585.0), (34.0, 24.0, 46.0), p["orange"], floor=DEEP + 164.0)
    kit.yeet_prop("the box of baubles", kit.CUBE, (2620.0, 1640.0), (56.0, 50.0, 42.0), p["cardboard"], floor=DEEP)


# ---------------------------------------------------------------------------

def verify():
    actors = [a for a in kit.ACTORS.get_all_level_actors()]
    ours = [a for a in actors if a.actor_has_tag(TAG)]
    count = lambda cls: sum(isinstance(a, cls) for a in ours)
    names = [str(a.get_editor_property("spot_name")) for a in actors if isinstance(a, ue.HouseSpot)]
    twice = {n for n in names if names.count(n) > 1}
    if twice:
        raise RuntimeError(f"Duplicate hiding spot names: {sorted(twice)}")
    if count(ue.HouseSpot) != 10 or count(ue.HouseProp) != 8:
        raise RuntimeError(f"Expected 10 spots and 8 props, got {count(ue.HouseSpot)} and {count(ue.HouseProp)}")
    for actor in ours:
        for light in actor.get_components_by_class(ue.LightComponent):
            if light.get_editor_property("cast_shadows"):
                raise RuntimeError(f"{actor.get_actor_label()} casts shadows")
    ue.log_warning(f"YARD: {len(ours)} actors, {count(ue.HouseSpot)} hiding spots, {count(ue.HouseProp)} props, {count(ue.PointLight)} lights")


def main():
    if not kit.LEVELS.load_level(kit.MAP):
        raise RuntimeError(f"Could not open {kit.MAP}")
    split_trim(kit.ACTORS)
    kit.use_tag(TAG, "Yard, Garage and Basement")
    kit.clear_previous()
    p = build_palette()
    paint_meshes(p)
    open_house(p)
    sliding_door(p)
    build_ground(p)
    build_fence(p)
    build_lid()
    build_patio(p)
    build_bulkhead(p)
    build_trampoline()
    build_treehouse(p)
    build_garden(p)
    build_garage(p)
    build_balcony(p)
    build_basement(p)
    build_props(p)
    kit.instance_trim((*kit.TRIM_LABELS, "| Plank", "| Rail", "| Post", "| Slat", "| Panel", "| Joist", "slat", "Patio joint", "| Soap", "| Handrail", "| Mouth"))
    actors = kit.ACTORS
    by_label = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
    presentation.tune_zone_moods(actors, by_label)
    from tag_step_surfaces import tag_step_surfaces
    tag_step_surfaces(save=False)
    verify()
    kit.ACTORS.set_selected_level_actors([])
    if not kit.LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {kit.MAP}")


if __name__ == "__main__":
    main()
