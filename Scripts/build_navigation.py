"""Bakes the bots' navmeshes and shortcuts into /Game/House/L_House.

One navmesh for kids and one for Mom, sized in Config/DefaultEngine.ini, over every floor, the stairs, the yard, the garage and
the basement, plus an AHouseShortcuts actor with the ways over the furniture, down the laundry chute and off the trampoline.
First it lays sills in the doorways through the old outer walls, where the floors on either side stop 40 cm short of each other.
Everything is rebuilt from scratch on every run. Run it last, after anything that moves furniture. It traces the level, which a
commandlet cannot, so it needs the full editor:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/build_navigation.py -unattended -nosplash -nullrhi
"""
import unreal as ue

MAP = "/Game/House/L_House"
# The house, the yard and the basement, from build_second_floor.py and build_yard_and_basement.py.
LOWEST, HIGHEST = ue.Vector(-3400.0, -1600.0, -760.0), ue.Vector(5500.0, 4600.0, 1300.0)

SILL_TAG = "HouseSill"
# (label, west, east, south, north). Each runs a little way under the floor on both sides, just below it.
SILLS = (("Stair hall | Sill", -2070.0, -1970.0, 1500.0, 2000.0), ("Garage door | Sill", 1970.0, 2080.0, 1550.0, 1950.0),
         ("Back door | Sill", 1920.0, 2080.0, 630.0, 1170.0))
SILL_TOP, SILL_DEPTH = -0.4, 20.0


def lay_sills():
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    everything = actors.get_all_level_actors()
    for actor in everything:
        if actor.actor_has_tag(SILL_TAG):
            actors.destroy_actor(actor)
    floor = next(a for a in everything if a and a.get_actor_label() == "Hallway | Floor").static_mesh_component
    for label, west, east, south, north in SILLS:
        sill = actors.spawn_actor_from_class(ue.StaticMeshActor, ue.Vector((west + east) / 2, (south + north) / 2, SILL_TOP - SILL_DEPTH / 2))
        sill.set_actor_label(label)
        sill.set_folder_path("Navigation")
        sill.set_editor_property("tags", [SILL_TAG])
        sill.set_actor_scale3d(ue.Vector((east - west) / 100, (north - south) / 100, SILL_DEPTH / 100))
        part = sill.static_mesh_component
        part.set_static_mesh(ue.load_asset("/Engine/BasicShapes/Cube"))
        part.set_material(0, floor.get_material(0))
        part.set_collision_profile_name("BlockAll")
        part.set_cast_shadow(False)
        part.set_editor_property("lighting_channels", floor.get_editor_property("lighting_channels"))


def main():
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    if not levels.load_level(MAP):
        raise RuntimeError(f"Could not open {MAP}")
    lay_sills()
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    if not ue.HouseEditorTools.build_house_navigation(world, LOWEST, HIGHEST):
        raise RuntimeError("The navmesh could not be built")
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log_warning("NAV: saved")


try:
    main()
finally:
    ue.SystemLibrary.quit_editor()
