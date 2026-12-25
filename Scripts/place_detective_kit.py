"""Place what Mom's detective kit needs in /Game/House/L_House: wall switches, latch doors and spills.

A switch works the lamps of the room it faces (HouseRooms::FindIndex). A latch door lives in the wall beside its doorway. What is spilled
on the floor sticks to small feet. Lamps that no switch may turn off, such as the daylight in the windows, get the tag AlwaysLit.
Everything placed is tagged `DetectiveKit` and is rebuilt from scratch on every run. Run it after enclose_house.py and
create_detective_materials.py:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/place_detective_kit.py -AllowCommandletRendering

MomsSlipper.Detective.NannyCamFootprintsAndSwitches checks that every switch is on a wall and turns off at least one lamp.
"""
import unreal as ue

MAP = "/Game/House/L_House"
TAG, ALWAYS_LIT = "DetectiveKit", "AlwaysLit"
FOLDER = "Detective Kit"
FINISHES = "/Game/House/Materials/Finishes"
UP, BASEMENT = 700.0, -640.0
SWITCH_HEIGHT = 205.0
NORTH, SOUTH, EAST, WEST = 90.0, -90.0, 0.0, 180.0

LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)

# room, x and y on the face of the wall, which way it faces, floor
SWITCHES = (
    ("Living room", -485.0, 1430.0, SOUTH, 0.0), ("Kitchen", 755.0, 1430.0, SOUTH, 0.0), ("Hallway", 35.0, 1530.0, NORTH, 0.0),
    ("Kids bedroom", -1515.0, 2100.0, NORTH, 0.0), ("Bathroom", 305.0, 2100.0, NORTH, 0.0), ("Mom's bedroom", 1565.0, 2100.0, NORTH, 0.0),
    ("Stairs", -2040.0, 2030.0, WEST, 0.0), ("Gallery", -1940.0, 1930.0, EAST, UP), ("Playroom", -1515.0, 2100.0, NORTH, UP),
    ("Upstairs bathroom", 305.0, 2100.0, NORTH, UP), ("Master suite", 1565.0, 2100.0, NORTH, UP), ("Garage", 2056.0, 1995.0, EAST, 0.0),
    ("Laundry room", 2000.0, 2635.0, WEST, BASEMENT), ("Basement", 2100.0, 2635.0, EAST, BASEMENT),
)

# name, the middle of the doorway on the floor, yaw (the leaf comes from its left, the latch is on its right), clear width, track, glazed
LATCH_DOORS = (
    ("Back door", (2000.0, 812.0, 0.0), 0.0, 316.0, -12.0, True),
    ("Garage side door", (2690.0, 1480.0, 0.0), -90.0, 352.0, 0.0, False),
    ("Kitchen hall door", (500.0, 1480.0, 0.0), 90.0, 372.0, 0.0, False),
)

# kind, name, middle, half length and width, yaw
SPILLS = (
    ("FLOUR", "Kitchen flour", (750.0, 390.0, 0.0), (125.0, 90.0), 20.0),
    ("WATER", "Bathroom wet mat", (50.0, 3360.0, 0.0), (165.0, 115.0), 5.0),
    ("WATER", "Upstairs wet mat", (-40.0, 3980.0, UP), (150.0, 100.0), -6.0),
    ("MUD", "Garden mud", (2790.0, -1120.0, 0.0), (185.0, 120.0), 8.0),
    ("PAINT", "Garage paint", (2520.0, 1950.0, 0.0), (120.0, 85.0), 65.0),
)

# The painted plates that the switches take the place of, and the lamps that are not lamps.
OLD_PLATES = ("Living hall switch", "Kitchen hall switch", "Kids room switch", "Master room switch")
NOT_LAMPS = ("Living window wash", "Television backwash", "Living TV bounce", "Boiler glow")


def place(cls, label, location, rotation):
    actor = ACTORS.spawn_actor_from_class(cls, ue.Vector(*location), rotation)
    if not actor:
        raise RuntimeError(f"Could not place {label}")
    actor.set_actor_label(label)
    actor.set_folder_path(FOLDER)
    actor.tags = [ue.Name(TAG)]
    return actor


def main():
    if not LEVELS.load_level(MAP):
        raise RuntimeError(f"Could not load {MAP}")
    removed, daylight = 0, set()
    for actor in ACTORS.get_all_level_actors():
        label = actor.get_actor_label()
        if actor.actor_has_tag(TAG):
            ACTORS.destroy_actor(actor)
        elif label.split(" | ")[0] in OLD_PLATES:
            ACTORS.destroy_actor(actor)
            removed += 1
        elif isinstance(actor, ue.Light):
            name = next((name for name in NOT_LAMPS if name.lower() in label.lower()), None)
            if name:
                daylight.add(name)
                if not actor.actor_has_tag(ALWAYS_LIT):
                    actor.tags = [*actor.tags, ue.Name(ALWAYS_LIT)]
    if len(daylight) != len(NOT_LAMPS):
        raise RuntimeError(f"Missing lights: {sorted(set(NOT_LAMPS) - daylight)}")

    for room, x, y, yaw, floor in SWITCHES:
        place(ue.HouseLightSwitch, f"Light switch | {room}", (x, y, floor + SWITCH_HEIGHT), ue.Rotator(yaw=yaw))
    wood, trim, line = (ue.load_asset(f"{FINISHES}/MI_{name}") for name in ("TrimPaint", "Trim", "Oak"))
    glass = ue.load_asset("/Game/House/Materials/M_HouseWindowGlass")
    for name, location, yaw, width, track, glazed in LATCH_DOORS:
        door = place(ue.HouseLatchDoor, f"Latch door | {name}", location, ue.Rotator(yaw=yaw))
        door.set_editor_property("width", width)
        door.set_editor_property("track", track)
        door.set_editor_property("wood", trim if glazed else wood)
        door.set_editor_property("glass", glass if glazed else None)
        door.set_editor_property("inlay", line)
    down = ue.Vector(0, 0, -1)
    for kind, name, location, reach, yaw in SPILLS:
        along = ue.MathLibrary.get_forward_vector(ue.Rotator(yaw=yaw))
        spill = place(ue.HouseSpill, f"Spill | {name}", location, ue.MathLibrary.make_rot_from_xy(down, along))
        spill.set_editor_property("reach", ue.Vector2D(*reach))
        spill.set_editor_property("kind", getattr(ue.HouseSpillKind, kind))

    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log_warning(f"DETECTIVE KIT: {len(SWITCHES)} switches, {len(LATCH_DOORS)} latch doors, {len(SPILLS)} spills, {removed} old plates gone, "
                   f"{len(daylight)} lights kept out of the switches")


if __name__ == "__main__":
    main()
