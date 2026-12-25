"""Sets the house's props down on whatever is under them. Shared by the map scripts.

Pivots say nothing about where a mesh ends, and a bounding box counts air under a tilted one. HouseEditorTools.measure_stands
reads the triangles that are drawn: every foot of a prop against every floor, rug, shelf and table top below it.
"""

import re

import unreal as ue

# Actors that belong together share the first part of their label: "Kitchen Stove" and "Kitchen Stove | Part 1".
SAME_THING = {"Living sofa": "Cute Couch", "Living armchair": "Cute Armchair", "Living coffee table": "Cute Coffee Table"}
# These first parts name a place instead. Everything in one is a thing of its own.
PLACES = {
    "Art", "Back door", "Backyard", "Balcony", "Basement", "Beyond the fence", "Bulkhead", "Forgotten boxes", "Front porch", "Front yard",
    "Gallery", "Gallery art", "Hung", "Garage", "Garage door", "Garage shelves", "Garden", "Great room", "Hallway", "House roof", "House siding",
    "Kids Bedroom", "Kitchen", "Laundry", "Laundry room",
    "Living", "Living gallery", "Living media", "Living room", "Master Bedroom", "Master Suite", "Moving boxes", "Patio concrete",
    "Pergola", "Playroom", "Stair hall", "Storage", "Storage room", "Storage shelves", "Treehouse", "Treehouse hut", "Upstairs",
    "Upstairs Bathroom",
}
# What stands on something in those places.
FURNITURE = re.compile(r"sofa|fig|fern|palm|plant|beanbag|cereal|ottoman|block \d|box|soap|rug|mat$|chair|crate|vase|book|basket|boxes", re.I)
# What hangs, is planted, or is part of the building.
FIXED = re.compile(r"sill|sash|frame |poster|mixer|faucet|drape|curtain|fascia|handrail|laundry chute|wall vent|\bdoor\b|hedge|topiary|"
                   r"bush|shrub|imp backyard|treehouse|time-out|playpen$|floor$|boards$|flower box|art \||sconce|painting|hallway art|wall art|"
                   r"ceiling fan|mirror|vanity light|towel rack|range hood|valance|breaker box|creaky stairs|kitchen eave|window|banister|"
                   r"tube light|baseboard|skirting|garage (lining|roof|siding|stair)|crawlspace|concrete$|wall$|partition|lintel|imp hall|^kids-bath$|^bath-master$", re.I)
FARTHEST = 13.0
FLUSH = 0.05


def group_of(actor):
    """The name of the thing an actor is part of, or None when it does not stand on anything."""
    if not isinstance(actor, (ue.StaticMeshActor, ue.HouseProp)):
        return None
    label = actor.get_actor_label()
    if isinstance(actor, ue.HouseProp):
        return label
    first, _, rest = label.partition(" | ")
    if first in PLACES:
        # "Art | Cereal box" stands, "Art | Kitchen window" does not.
        if first == "Art":
            return label if re.search(r"beanbag|cereal|ottoman", rest, re.I) else None
        return f"{label} {actor.get_name()}" if FURNITURE.search(rest) and not FIXED.search(rest) else None
    first = SAME_THING.get(first, first)
    return None if FIXED.search(first) or first.endswith("collision") else first


def gather(actors):
    groups = {}
    for actor in actors:
        name = None if actor.actor_has_tag("PropBlocker") else group_of(actor)
        if name:
            groups.setdefault(name, []).append(actor)
    # A thing that is hidden altogether is a collision shape, or retired.
    return {name: parts for name, parts in groups.items() if any(not a.get_editor_property("hidden") for a in parts)}


def measure(groups):
    """{name: (air under it in cm, what it stands on)}. The air is negative when it is sunk in."""
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    result = ue.HouseEditorTools.measure_stands(world, [a for parts in groups.values() for a in parts], [len(p) for p in groups.values()])
    gaps, _, on, _ = result[-4:]
    # Nothing of it is drawn when there is no air under it and nothing either.
    return {name: (gap, support) for name, gap, support in zip(groups, gaps, on) if support or gap}


def shift(parts, x=0.0, y=0.0, z=0.0):
    for actor in parts:
        actor.modify()
        actor.set_actor_location(actor.get_actor_location() + ue.Vector(x, y, z), False, True)


def settle(actors, dropped=()):
    """Moves everything that floats or is sunk in, however far for the names in dropped. Returns what still does not stand."""
    groups = gather(actors)
    moved = {}
    # Raising a table leaves its lamp sunk in, so the next round raises the lamp.
    for _ in range(6):
        stands = measure(groups)
        off = {name: gap for name, (gap, on) in stands.items() if on and abs(gap) > FLUSH and (abs(gap) <= FARTHEST or name in dropped)}
        for name, gap in off.items():
            shift(groups[name], z=-gap)
            moved[name] = moved.get(name, 0.0) - gap
        if not off:
            break
    for name, distance in sorted(moved.items(), key=lambda item: item[1]):
        ue.log_warning(f"GROUND {distance:+.2f} {name}")
    stands = measure(groups)
    return {name: groups[name] for name in stands}, {name: gap for name, (gap, on) in stands.items() if not on or abs(gap) > 0.5}
