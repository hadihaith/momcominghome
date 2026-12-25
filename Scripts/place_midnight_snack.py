"""Place what Midnight Snack Run needs in /Game/House/L_House: seven beds, the places where snacks turn up, and larders to raid.

There is a bed for every kid of a full lobby: two twin beds and two sleeping bags in the playroom, one half of the big bed and two
more sleeping bags in the master suite. A larder borrows doors that hang in the kitchen already, together with whatever is stuck to
them, and swings them on their own hinges. Snacks appear on target points tagged `MidnightSnack`; one that lies inside a larder is
reached through its door. Mom starts on the player start tagged `MomAsleep`.
Everything placed is tagged `Bedtime` and is rebuilt from scratch on every run. Run it after place_detective_kit.py and
create_bedtime_meshes.py, and build_navigation.py after it. It copies furniture, which needs the full editor:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/place_midnight_snack.py -nullrhi

MomsSlipper.Modes.MidnightSnackBluffAndWin checks that every kid of a round wakes up in one of these beds, and that Mom can get at each of them.
"""
from pathlib import Path
import sys

import unreal as ue

sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate_house import spawn_height
import house_materials

MAP = "/Game/House/L_House"
TAG, FOLDER = "Bedtime", "Midnight Snack"
FINISHES = "/Game/House/Materials/Finishes"
CRAFTED = "/Game/House/Furniture/Crafted"
UP = 700.0
LANDING = {"playroom": (-1250.0, 2100.0, UP + 110), "suite": (1300.0, 2100.0, UP + 110)}

LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)

# The twin bed that is in the playroom already, and where its twin goes. A mattress is lower than the boards at its ends.
TWIN, SECOND_TWIN = "Playroom twin bed", ue.Vector(0, 402, 0)
TWIN_WEST, TWIN_EAST, TWIN_SOUTH, TWIN_NORTH, TWIN_TOP = -1929.0, -1691.0, 2323.0, 2477.0, 68.0
# The pillow is where the sleepers' heads go.
TEDDY = ("Playroom bed teddy", ue.Vector(-960, 4300, UP + 112), -80.0)

# name, room, the middle of the sleeper on the mattress, yaw (towards the feet), way out from there, size of the covers, cloth, fold
BEDS = (
    ("Window twin bed", "playroom", (-1815.0, 2399.0, 775.0), 0.0, (0, 130, -45), (1.0, 0.86), "BlueCloth", "CreamCloth"),
    ("Dinosaur twin bed", "playroom", (-1815.0, 2801.0, 775.0), 0.0, (0, -130, -45), (1.0, 0.86), "MintCloth", "CreamCloth"),
    ("Sleepover bag", "playroom", (-845.0, 2965.0, 713.0), -90.0, (0, -130, 20), (1.0, 0.98), "MustardCloth", "CreamCloth"),
    ("Best friend's bag", "playroom", (-690.0, 2965.0, 713.0), -90.0, (178, 0, 20), (1.0, 0.98), "RoseCloth", "CreamCloth"),
    # Only the window side of the big bed: Mom does not fit between the other one and her wardrobe.
    ("Mom's big bed", "suite", (1444.0, 4205.0, 891.0), -90.0, (0, 165, -160), (2.3, 1.9), "BlueCloth", "CreamCloth"),
    ("Moonlit sleeping bag", "suite", (1800.0, 3310.0, 713.0), -90.0, (0, -130, 20), (1.0, 0.98), "MintCloth", "CreamCloth"),
    ("Stargazer's bag", "suite", (1560.0, 3310.0, 713.0), -90.0, (0, -130, 20), (1.0, 0.98), "BlushCloth", "CreamCloth"),
)
BAGS = ("Sleepover bag", "Best friend's bag", "Moonlit sleeping bag", "Stargazer's bag")

# name, hinge, what hangs on it, the space behind from the hinge, where a hand goes in, how far it swings, light, lumens
LARDERS = (
    ("Fridge", (1398.0, 1077.0, 125.0), ("Cute Fridge | Part 2", "Hung | Fridge drawing of home", "Hung | Fridge drawing of us"),
     ((24, 0, -96), (180, 85, 88)), (84, -90, 10), -105.0, (0.72, 0.88, 1.0), 1500.0),
    ("Freezer", (1399.0, 1077.0, 269.0), ("Cute Fridge | Part 1", "Hung | Fridge magnets"),
     ((24, 0, -30), (180, 85, 44)), (84, -90, -75), -100.0, (0.60, 0.82, 1.0), 700.0),
    ("Pantry", (1328.0, 259.0, 74.0), ("Cute Kitchen Counter Right | Part 1",),
     ((2, 0, -48), (186, 158, 48)), (94, -85, 0), -100.0, (1.0, 0.72, 0.40), 450.0),
)

SNACKS = (
    ("Fridge shelf", (1500.0, 1112.0, 164.0)), ("Freezer", (1500.0, 1112.0, 239.0)), ("Pantry", (1424.0, 330.0, 27.0)),
    ("Counter end", (1120.0, 246.0, 150.0)), ("Counter middle", (1368.0, 256.0, 150.0)), ("By the sink", (1794.0, -348.0, 150.0)),
    ("Table window side", (1567.0, -672.0, 128.0)), ("Table high chair side", (1329.0, -680.0, 128.0)),
)
# On the rug behind the sofa table, facing the kitchen.
MOM = (-500.0, 60.0)


def place(cls, label, location, yaw=0.0):
    actor = ACTORS.spawn_actor_from_class(cls, ue.Vector(*location), ue.Rotator(yaw=yaw))
    if not actor:
        raise RuntimeError(f"Could not place {label}")
    actor.set_actor_label(label)
    actor.set_folder_path(FOLDER)
    actor.tags = [ue.Name(TAG)]
    return actor


def copy(source, label, offset):
    twin = ACTORS.duplicate_actor(source, None, offset)
    twin.set_actor_label(label)
    twin.set_folder_path(FOLDER)
    twin.tags = [*[tag for tag in source.tags if tag != TAG], ue.Name(TAG)]
    return twin


def span(actor, low, high):
    """A box of 100 cm that a room was built with, from corner to corner."""
    actor.set_actor_location(ue.Vector(*[(a + b) / 2 for a, b in zip(low, high)]), False, False)
    actor.set_actor_scale3d(ue.Vector(*[(b - a) / 100 for a, b in zip(low, high)]))


def twin_beds(named):
    """A sleeper lies between the boards, so what stops a kid has to follow the mattress. Then the same bed once more."""
    collider = named["Playroom bed | Collider"]
    mattress = (TWIN_WEST, TWIN_SOUTH, UP), (TWIN_EAST, TWIN_NORTH, UP + TWIN_TOP)
    span(collider, *mattress)
    head = copy(collider, "Playroom bed | Headboard collider", ue.Vector())
    span(head, (TWIN_WEST, TWIN_SOUTH, UP), (TWIN_WEST + 22, TWIN_NORTH, UP + 122))
    foot = copy(collider, "Playroom bed | Footboard collider", ue.Vector())
    span(foot, (TWIN_EAST - 14, TWIN_SOUTH, UP), (TWIN_EAST, TWIN_NORTH, UP + 96))
    for source, label in ((named[TWIN], "Playroom second twin bed"), (collider, "Playroom second bed | Collider"),
                          (head, "Playroom second bed | Headboard collider"), (foot, "Playroom second bed | Footboard collider")):
        copy(source, label, SECOND_TWIN)
    label, seat, yaw = TEDDY
    named[label].set_actor_location_and_rotation(seat, ue.Rotator(yaw=yaw), False, False)


def dress_models():
    """The bedclothes come in with empty slots, each named after its finish, and with every face shaded flat."""
    meshes = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
    for name in ("SM_BedCover", "SM_BedLump", "SM_BedHem", "SM_SleepingBag"):
        mesh = ue.load_asset(f"{CRAFTED}/{name}")
        for index, slot in enumerate(mesh.static_materials):
            mesh.set_material(index, ue.load_asset(f"{FINISHES}/MI_{slot.material_slot_name}"))
        build = meshes.get_lod_build_settings(mesh, 0)
        build.recompute_normals = False
        meshes.set_lod_build_settings(mesh, 0, build)
        house_materials.save(mesh)


def beds():
    cloth = {name: ue.load_asset(f"{FINISHES}/MI_{name}") for name in {finish for bed in BEDS for finish in bed[6:]}}
    for name, room, location, yaw, way_out, size, cover, fold in BEDS:
        if name in BAGS:
            bag = place(ue.StaticMeshActor, f"Bedtime | {name}", (*location[:2], UP), yaw)
            part = bag.static_mesh_component
            part.set_static_mesh(ue.load_asset(f"{CRAFTED}/SM_SleepingBag"))
            part.set_collision_profile_name("NoCollision")
            part.set_editor_property("can_ever_affect_navigation", False)
            slot = [str(each) for each in part.get_material_slot_names()].index("BlueCloth")
            part.set_material(slot, cloth[cover])
        bed = place(ue.HouseBed, f"Bed | {name}", location, yaw)
        bed.set_editor_property("spot_name", name)
        bed.set_editor_property("exit_offset", ue.Vector(*way_out))
        bed.set_editor_property("cover_size", ue.Vector2D(*size))
        door = ue.MathLibrary.inverse_transform_location(bed.get_actor_transform(), ue.Vector(*LANDING[room]))
        bed.set_editor_property("door", door)
        for index, finish in enumerate((cover, fold)):
            bed.get_editor_property("cover").set_material(index, cloth[finish])


def larders(named):
    for name, hinge, leaves, (low, high), front, angle, light, lumens in LARDERS:
        larder = place(ue.HouseLarder, f"Larder | {name}", hinge)
        pieces = [named[leaf] for leaf in leaves]
        for piece in pieces:
            piece.static_mesh_component.set_mobility(ue.ComponentMobility.MOVABLE)
            if not piece.actor_has_tag("LarderLeaf"):
                piece.tags = [*piece.tags, ue.Name("LarderLeaf")]
        larder.set_editor_property("leaf", pieces)
        larder.set_editor_property("inside", ue.Box(min=ue.Vector(*low), max=ue.Vector(*high)))
        larder.set_editor_property("front", ue.Vector(*front))
        larder.set_editor_property("wide_angle", angle)
        larder.set_editor_property("light_color", ue.LinearColor(*light))
        larder.set_editor_property("brightness", lumens)


def main():
    if not LEVELS.load_level(MAP):
        raise RuntimeError(f"Could not load {MAP}")
    for actor in ACTORS.get_all_level_actors():
        if actor.actor_has_tag(TAG):
            ACTORS.destroy_actor(actor)
    named = {actor.get_actor_label(): actor for actor in ACTORS.get_all_level_actors()}
    dress_models()
    twin_beds(named)
    beds()
    larders(named)
    for name, location in SNACKS:
        place(ue.TargetPoint, f"MidnightSnack | {name}", location).tags = [ue.Name(TAG), ue.Name("MidnightSnack")]
    mom = place(ue.PlayerStart, "Mom dozes off", (*MOM, spawn_height("HouseSeeker")))
    mom.set_editor_property("player_start_tag", "MomAsleep")

    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log_warning(f"MIDNIGHT SNACK: {len(BEDS)} beds, {len(LARDERS)} larders, {len(SNACKS)} places for snacks")


if __name__ == "__main__":
    main()
