"""Seals the floors, sets the furniture down and tidies the walls of L_House.

What it leaves behind is checked by the automation test MomsSlipper.Map.FloorGroundingAndLabelAudit:
  * a hidden strip under every seam between two floors, and a hidden slab under the ground floor, the yard and the basement;
  * every prop flush on the floor, rug, shelf or table under it, tagged "Stands.<name>" so the test can weigh it again;
  * pictures, fans, the television and the cooker hood against the wall or ceiling they hang from;
  * no text floating anywhere.

Run it after the scripts that place things, and before solidify_props.py and build_navigation.py. It is safe to run again:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/settle_house.py -unattended -nullrhi
It needs the full editor, because it traces for walls.
"""

import os
import re
import sys

import unreal as ue

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import house_grounding as ground

MAP = "/Game/House/L_House"
CUBE = "/Engine/BasicShapes/Cube"
SAFETY, SEAM, FURNITURE, STANDS = "SafetySlab", "FloorSeam", "SettledFurniture", "Stands."
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)

# (x0, x1, y0, y1, top) of the catch-all slabs, 50 cm thick, and the ways down to the basement that stay open.
SLABS = ((-3400, 5500, -1600, 4600, -70), (500, 3850, 1330, 3850, -700), (3000, 3550, 330, 1330, -700))
OPENINGS = ((2100, 3150, 3250, 3650), (3050, 3500, 380, 1430))
SLAB_DEPTH = 50.0
SEAM_OVERLAP, SEAM_REACH, SEAM_TOP, SEAM_DEPTH = 25.0, 45.0, -0.5, 20.0
FLOORS = re.compile(r"\| (Floor|floor|Slab|Lawn|Wood deck|Top landing|Mid landing)$")

# Things that stood in mid-air, inside each other or in a doorway: where their middle goes, before they are set down.
PLACED = {
    "Cute Grandfather Clock": (-592, None), "Living Speaker Right": (-674, None), "Living | media plant": (-478, 1340),
    "Kitchen Stove": (1825, -160), "Kitchen Range Hood": (None, -160),
    "Kids Book Stack": (-770, 2600), "Kids toy-bin surprise": (-1722, 3400),
    "Imp Bath Duck F1": (-10, 4080), "Imp Bath Duck F2": (-90, 4240),
    "Bathroom Toothbrush": (470, 2874), "Upstairs toothbrush": (505, 2968),
    "Mom's bedside novel": (962, 4281), "the alarm clock": (1679, 4296), "Imp Master Alarm Clock": (1770, 4150),
    # It hung in front of the window over the bed.
    "Master Suite | Framed art": (1668, None),
    "Imp Foyer Box A": (-2117, 2284), "Imp Foyer Box B": (-2117, 2284),
    "Stair hall | Lower family photo 1": (None, 2340), "Stair hall | Lower family photo 2": (None, 2340),
    "Stair hall | Upper family photo 1": (None, 1540), "Stair hall | Upper family photo 2": (None, 1540),
    "Stair hall | Upper family photo 3": (None, 1540),
}
# What hangs, and the way to its wall.
WEST, EAST, SOUTH, NORTH, UP = (-1, 0, 0), (1, 0, 0), (0, -1, 0), (0, 1, 0), (0, 0, 1)
HUNG = {
    "Cute Painting Kitchen": NORTH, "Cute Painting Living Left": NORTH, "Cute Painting Living Right": NORTH,
    "Hallway Art Left": NORTH, "Hallway Art Center": NORTH, "Hallway Art Right": NORTH, "Master Wall Art": NORTH,
    "Gallery art | Family portrait": NORTH, "Gallery art | Beach holiday": NORTH, "Gallery art | Baby's first steps": NORTH,
    "Stair hall | Lower family photo 1": NORTH, "Stair hall | Lower family photo 2": NORTH,
    "Stair hall | Upper family photo 1": SOUTH, "Stair hall | Upper family photo 2": SOUTH, "Stair hall | Upper family photo 3": SOUTH,
    "Master Suite | Framed art": NORTH, "Living media | television screen": NORTH, "Kitchen Range Hood": EAST,
    "Bathroom Mirror": EAST, "Upstairs vanity light": EAST, "Towel rack": WEST, "Kids Ceiling Fan": UP, "Master Ceiling Fan": UP,
}
# These keep their place on the television, or shine from it.
WITH_TELEVISION = ("Living media | standby indicator", "Television backwash", "Living TV bounce", "Noisy TV")
FOLLOWS = {"Living media | television screen": WITH_TELEVISION}
# It glowed in the gap between the screen and the stand.
STANDBY_HEIGHT = 159.0
HALL_SHELF = ("Imp Hall Shelf", (-1740, 1983, 278), (420, 34, 6))
ON_HALL_SHELF = {"Imp Hall Frame 1": (-1910, None), "Imp Hall Frame 2": (-1815, None), "Imp Hall Alarm Clock": (-1725, None),
                 "Imp Hall Books": (-1600, 180.0)}


def world():
    return ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()


def box(label, low, high, tag, material=None, blocking=True):
    """A box between two corners. Without a material nobody sees it."""
    low, high = ue.Vector(*low), ue.Vector(*high)
    actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, (low + high) * 0.5)
    actor.set_actor_label(label)
    actor.set_folder_path("House/Settled")
    actor.tags = [ue.Name(tag)]
    actor.set_actor_scale3d((high - low) / 100.0)
    part = actor.static_mesh_component
    part.set_static_mesh(ue.load_asset(CUBE))
    part.set_mobility(ue.ComponentMobility.STATIC)
    part.set_collision_profile_name("BlockAll" if blocking else "NoCollision")
    part.set_editor_property("generate_overlap_events", False)
    if material:
        part.set_material(0, material)
    else:
        part.set_cast_shadow(False)
        part.set_visibility(False)
        part.set_editor_property("can_ever_affect_navigation", False)
        actor.set_actor_hidden_in_game(True)
    return actor


def without(area, holes):
    """The rectangle cut into rectangles around the holes."""
    pieces = [area]
    for hx0, hx1, hy0, hy1 in holes:
        rest = []
        for x0, x1, y0, y1 in pieces:
            if hx0 >= x1 or hx1 <= x0 or hy0 >= y1 or hy1 <= y0:
                rest.append((x0, x1, y0, y1))
                continue
            cx0, cx1 = max(x0, hx0), min(x1, hx1)
            rest += [(x0, cx0, y0, y1), (cx1, x1, y0, y1), (cx0, cx1, y0, max(y0, hy0)), (cx0, cx1, min(y1, hy1), y1)]
        pieces = [p for p in rest if p[1] - p[0] > 1 and p[3] - p[2] > 1]
    return pieces


def lay_safety_slabs():
    count = 0
    for x0, x1, y0, y1, top in SLABS:
        for piece in without((x0, x1, y0, y1), OPENINGS if top > -100 else ()):
            count += 1
            box(f"Safety slab {count}", (piece[0], piece[2], top - SLAB_DEPTH), (piece[1], piece[3], top), SAFETY)
    return count


def seal_seams(actors):
    """A strip under every place where one floor ends and the next begins, reaching 25 cm under both."""
    floors = []
    for actor in actors:
        if isinstance(actor, ue.StaticMeshActor) and FLOORS.search(actor.get_actor_label()):
            if actor.static_mesh_component.get_collision_enabled() == ue.CollisionEnabled.NO_COLLISION:
                raise RuntimeError(f"{actor.get_actor_label()} is not solid")
            middle, half = actor.get_actor_bounds(False)
            floors.append((middle.x - half.x, middle.x + half.x, middle.y - half.y, middle.y + half.y, middle.z + half.z, actor.get_actor_label()))
    count = 0
    for index, a in enumerate(floors):
        for b in floors[index + 1:]:
            if abs(a[4] - b[4]) > 1.5:
                continue
            for near, far in (((0, 1), (2, 3)), ((2, 3), (0, 1))):
                first, second = sorted((a, b), key=lambda floor: floor[near[0]] + floor[near[1]])
                gap = second[near[0]] - first[near[1]]
                start, end = max(a[far[0]], b[far[0]]), min(a[far[1]], b[far[1]])
                if not -2.0 * SEAM_OVERLAP < gap <= SEAM_REACH or end - start < 60.0:
                    continue
                low = min(first[near[1]], second[near[0]]) - SEAM_OVERLAP
                high = max(first[near[1]], second[near[0]]) + SEAM_OVERLAP
                top = min(a[4], b[4]) + SEAM_TOP
                spans = (low, high, start, end) if near == (0, 1) else (start, end, low, high)
                count += 1
                box(f"Floor seam {count}", (spans[0], spans[2], top - SEAM_DEPTH), (spans[1], spans[3], top), SEAM)
                ue.log_warning(f"SEAM {first[5]} / {second[5]} gap {gap:.0f} x {spans[0]:.0f}..{spans[1]:.0f} y {spans[2]:.0f}..{spans[3]:.0f} top {top:.1f}")
    return count


def extent_of(parts):
    seen = [a.get_actor_bounds(False) for a in parts if not a.get_editor_property("hidden")]
    low = ue.Vector(*(min(getattr(c, k) - getattr(e, k) for c, e in seen) for k in "xyz"))
    high = ue.Vector(*(max(getattr(c, k) + getattr(e, k) for c, e in seen) for k in "xyz"))
    return low, high


def parts_named(actors, name):
    whole = [a for a in actors if a.get_actor_label() == name or a.get_actor_label().startswith(name + " | ")]
    if not whole:
        raise RuntimeError(f"Not in the level: {name}")
    return whole


def move_to(parts, x, y):
    low, high = extent_of(parts)
    ground.shift(parts, 0.0 if x is None else x - (low.x + high.x) / 2, 0.0 if y is None else y - (low.y + high.y) / 2)


def hang(actors, name, way):
    """Pushes something against the wall it hangs on."""
    parts = parts_named(actors, name)
    low, high = extent_of(parts)
    middle, half = (low + high) * 0.5, (high - low) * 0.5
    way = ue.Vector(*way)
    depth = abs(way.x) * half.x + abs(way.y) * half.y + abs(way.z) * half.z
    # From its corners inwards, so that a trim beside it does not count as the wall.
    side = ue.Vector(0, 0, 1) if way.z == 0 else ue.Vector(1, 0, 0)
    walls = []
    for reach in (-0.6, 0.0, 0.6):
        start = middle + side * (half.z if way.z == 0 else half.x) * reach
        hit = ue.SystemLibrary.line_trace_single(world(), start, start + way * (depth + 90.0), ue.TraceTypeQuery.ECC_VISIBILITY, False,
                                                 parts, ue.DrawDebugTrace.NONE, True)
        if hit:
            walls.append(hit.to_tuple()[3])
    if not walls:
        raise RuntimeError(f"No wall behind {name}")
    distance = max(walls) - depth - 0.2
    if abs(distance) > 0.3:
        ground.shift(parts, *(getattr(way, k) * distance for k in "xyz"))
        ue.log_warning(f"HUNG {distance:+.1f} {name}")
    return way * distance


def build_supports(actors):
    """The kitchen's wall vent, the lamp valance over the counter and the hall's knick-knacks had nothing holding them up."""
    wood = next(a for a in actors if a.get_actor_label() == "Wall vent | shelf").static_mesh_component.get_material(0)
    low, high = extent_of([a for a in actors if a.get_actor_label() == "Wall vent | shelf"])
    for x in (low.x + 8, high.x - 8):
        for y in (low.y + 8, high.y - 8):
            box("Vent shelf leg", (x - 6, y - 6, 0), (x + 6, y + 6, low.z), FURNITURE, wood)
    counter = extent_of([a for a in actors if a.get_actor_label() == "Cute Kitchen Counter Right"])[1].z
    low, high = extent_of([a for a in actors if a.get_actor_label() == "Counter lamp valance"])
    middle = (low.y + high.y) / 2
    box("Valance post", (low.x + 4, middle - 5, counter - 1), (low.x + 14, middle + 5, low.z), FURNITURE, wood, blocking=False)

    label, at, size = HALL_SHELF
    for actor in actors:
        if actor.get_actor_label() == label:
            ACTORS.destroy_actor(actor)
    half = [s / 2 for s in size]
    shelf = box(label, [a - h for a, h in zip(at, half)], [a + h for a, h in zip(at, half)], "ImportedHouseDress", wood, blocking=False)
    top = at[2] + half[2]
    for name, (x, yaw) in ON_HALL_SHELF.items():
        parts = parts_named(actors, name)
        if yaw is not None:
            for part in parts:
                part.modify()
                part.set_actor_rotation(ue.Rotator(yaw=yaw), True)
        move_to(parts, x, at[1])
        ground.shift(parts, z=top - extent_of(parts)[0].z)
    return shelf


def main():
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    if not levels.load_level(MAP):
        raise RuntimeError(f"Could not open {MAP}")
    for actor in ACTORS.get_all_level_actors():
        text = isinstance(actor, ue.TextRenderActor)
        if text or actor.get_actor_label() == "Time-out shelf" or any(actor.actor_has_tag(tag) for tag in (SAFETY, SEAM, FURNITURE)):
            if text:
                ue.log_warning(f"TEXT {actor.get_actor_label()}")
            ACTORS.destroy_actor(actor)
    actors = ACTORS.get_all_level_actors()
    # Nothing can be traced until each mesh's physics has been asked for.
    meshes = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
    for mesh in {c.static_mesh for a in actors for c in a.get_components_by_class(ue.StaticMeshComponent) if c.static_mesh}:
        meshes.get_simple_collision_count(mesh)

    build_supports(actors)
    seams = seal_seams(actors)
    slabs = lay_safety_slabs()
    for name, (x, y) in PLACED.items():
        move_to(parts_named(actors, name), x, y)
    for name, way in HUNG.items():
        moved = hang(actors, name, way)
        if name in FOLLOWS and abs(moved.y) > 0.3:
            ground.shift([a for a in actors if a.get_actor_label() in FOLLOWS[name]], y=moved.y)
    for part in parts_named(actors, "Living media | standby indicator"):
        ground.shift([part], z=STANDBY_HEIGHT - part.get_actor_location().z)

    groups, off = ground.settle(ACTORS.get_all_level_actors(), {ground.group_of(a) for name in PLACED for a in parts_named(actors, name)})
    for name, gap in off.items():
        ue.log_warning(f"OFF {gap:+.2f} {name}")
    for name, parts in groups.items():
        for part in parts:
            tags = [t for t in part.tags if not str(t).startswith(STANDS)]
            part.tags = tags if name in off else [*tags, ue.Name(STANDS + name)]
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log_warning(f"SETTLE slabs={slabs} seams={seams} groups={len(groups)} off={len(off)}")


if __name__ == "__main__":
    try:
        main()
    finally:
        ue.SystemLibrary.quit_editor()
