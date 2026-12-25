"""Makes the house's plants, lamps and loose chairs solid, so nobody can stand inside one.

Their own meshes have no collision, because leaves and chair legs would snag a sprint. Each one gets an invisible
column through its middle instead: wide enough that a kid's body stays outside the leaves, slim enough to brush past.
A tall cabinet with an open case, like the grandfather clock, gets a block as big as itself instead.
They stop players and slippers. The camera and sight lines pass, so Mom's view does not jump beside a plant and nothing
standing on the table goes out of reach behind a chair.

The script is idempotent: it deletes and rebuilds the actors tagged PropBlocker. Run it after any other map script:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/solidify_props.py
"""

import unreal as ue

TAG = "PropBlocker"
CYLINDER, CUBE = "/Engine/BasicShapes/Cylinder", "/Engine/BasicShapes/Cube"
# Actor labels, and how much of the prop's half width the column takes up.
PLANT, CHAIR, POLE = 0.5, 0.5, 0.35
# Filled out to its corners.
CABINET = None
PROPS = {
    "Cute Plant NW": PLANT, "Cute Plant NE": PLANT, "Cute Plant SE": PLANT, "Cute Plant Divider": PLANT,
    "Living | rubber plant": PLANT, "Living | media plant": PLANT, "Hallway Plant West": PLANT, "Hallway Plant East": PLANT,
    "Master Plant Corner": PLANT, "Gallery | Corner palm": PLANT, "Gallery | Fern": PLANT, "Stair hall | Landing plant": PLANT,
    "Master Suite | Fiddle fig": PLANT, "Balcony planter": PLANT, "Patio planter": PLANT,
    "Cute Dining Chair North": CHAIR, "Cute Dining Chair South": CHAIR, "Cute Gaming Chair": CHAIR,
    "Kids Study Chair": CHAIR, "Playroom study chair": CHAIR,
    "Art | Living floor lamp": POLE, "Kids guitar corner": CHAIR,
    "Living fiddle-leaf fig": PLANT, "Foyer coat rack": POLE,
    "Cute Grandfather Clock": CABINET,
}


def solidify_props(save=True):
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    level = actors.get_all_level_actors()
    for actor in level:
        if actor.actor_has_tag(TAG):
            actors.destroy_actor(actor)
    props = [a for a in actors.get_all_level_actors() if isinstance(a, ue.StaticMeshActor) and a.get_actor_label() in PROPS]
    absent = set(PROPS) - {a.get_actor_label() for a in props}
    if absent:
        raise RuntimeError(f"Not in the level: {sorted(absent)}")
    for prop in props:
        label = prop.get_actor_label()
        origin, extent = prop.get_actor_bounds(False)
        share = PROPS[label]
        half = extent
        if share is not CABINET:
            radius = max(12.0, share * min(extent.x, extent.y))
            half = ue.Vector(radius, radius, extent.z)
        column = actors.spawn_actor_from_class(ue.StaticMeshActor, origin)
        column.set_actor_label(f"{label} | collision")
        column.set_folder_path("House/Collision")
        column.tags = [ue.Name(TAG)]
        column.set_actor_scale3d(half / 50.0)
        component = column.static_mesh_component
        component.set_static_mesh(ue.load_asset(CUBE if share is CABINET else CYLINDER))
        component.set_mobility(ue.ComponentMobility.STATIC)
        component.set_collision_profile_name("Custom")
        component.set_collision_enabled(ue.CollisionEnabled.QUERY_AND_PHYSICS)
        component.set_collision_object_type(ue.CollisionChannel.ECC_WORLD_STATIC)
        component.set_collision_response_to_all_channels(ue.CollisionResponseType.ECR_BLOCK)
        component.set_collision_response_to_channel(ue.CollisionChannel.ECC_CAMERA, ue.CollisionResponseType.ECR_IGNORE)
        component.set_collision_response_to_channel(ue.CollisionChannel.ECC_VISIBILITY, ue.CollisionResponseType.ECR_IGNORE)
        component.set_editor_property("generate_overlap_events", False)
        component.set_cast_shadow(False)
        component.set_visibility(False)
        column.set_actor_hidden_in_game(True)
    ue.log_warning(f"Solid props: {len(props)}")
    if save and not ue.get_editor_subsystem(ue.LevelEditorSubsystem).save_current_level():
        raise RuntimeError("Could not save L_House")
    return len(props)


if __name__ == "__main__":
    ue.get_editor_subsystem(ue.LevelEditorSubsystem).load_level("/Game/House/L_House")
    solidify_props()
