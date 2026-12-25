"""Tags L_House walkable surfaces so footsteps know what they land on.

AHouseCharacter traces down at each footstep and reads one of these actor tags from what it hits:
    StepSurface.Wood, StepSurface.Tile, StepSurface.Stairs, StepSurface.Grass, StepSurface.Concrete
Rugs, mats and runners have no collision, so they are tagged StepSurface.Carpet and used as areas instead:
a foot inside a carpet actor's bounds plays the carpet step. A floor with a carpet from wall to wall has the same tag. The paddling pool is tagged StepSurface.Water the same way.

The rules use actor labels and material names. The script is idempotent, and build_second_floor.py runs it at the end.
Run on its own after any other map script:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/tag_step_surfaces.py
"""

import unreal as ue

PREFIX = "StepSurface."
SURFACE_FOLDER = "/Game/House/Imported/Materials"
CARPET_WORDS = ("rug", "runner", "mat", "carpet", "doormat")
# Solid, but as soft underfoot as a rug.
BED_WORDS = ("mattress", "duvet")
STAIR_WORDS = ("walk ramp",)
GRASS_WORDS = ("lawn",)
CONCRETE_WORDS = ("concrete",)
WATER_WORDS = ("pool | water",)
TILE_WORDS = ("tile", "ceramic", "bath", "kitchen")
WOOD_WORDS = ("oak", "board", "wood", "walnut", "floor", "landing")


def material_names(actor):
    names = []
    for component in actor.get_components_by_class(ue.StaticMeshComponent):
        for index in range(component.get_num_materials()):
            material = component.get_material(index)
            if material:
                names.append(material.get_name().lower())
    return names


def classify(actor):
    label = actor.get_actor_label().lower()
    if not isinstance(actor, ue.StaticMeshActor):
        return None
    component = actor.get_component_by_class(ue.StaticMeshComponent)
    if not component:
        return None
    origin, extent = actor.get_actor_bounds(False)
    collides = component.get_collision_enabled() != ue.CollisionEnabled.NO_COLLISION
    flat = extent.z <= 40.0 and extent.x >= 40.0 and extent.y >= 40.0
    if any(word in label for word in CONCRETE_WORDS) and collides:
        return "Concrete"
    if any(word in label for word in STAIR_WORDS):
        return "Stairs"
    if not flat:
        return None
    if not collides:
        if any(word in label for word in WATER_WORDS):
            return "Water"
        # Thin rugs, mats and runners lying on a floor.
        if any(word in label for word in CARPET_WORDS) and extent.z <= 6.0:
            return "Carpet"
        return None
    if "ceiling" in label:
        return None
    if any(word in label for word in BED_WORDS):
        return "Carpet"
    if any(word in label for word in GRASS_WORDS):
        return "Grass"
    materials = " ".join(material_names(actor))
    # Carpet from wall to wall.
    if "carpet" in materials:
        return "Carpet"
    if any(word in materials for word in ("tile", "ceramic")) or any(word in label for word in TILE_WORDS):
        return "Tile"
    if any(word in label for word in WOOD_WORDS) or any(word in materials for word in WOOD_WORDS):
        return "Wood"
    return None


def set_step_surfaces(actors):
    """Footsteps read the StepSurface tag first; the physical material says the same, for traces and for new floors."""
    physical = {name: ue.load_asset(f"{SURFACE_FOLDER}/PM_{name}") for name in ("Wood", "Carpet", "Tile", "Stairs", "Grass", "Water", "Concrete")}
    count = 0
    for actor in actors:
        for tag in actor.tags:
            surface = str(tag).removeprefix("StepSurface.")
            if surface in physical and surface != str(tag):
                actor.get_component_by_class(ue.StaticMeshComponent).set_phys_material_override(physical[surface])
                count += 1
    return count


def tag_step_surfaces(save=True):
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    counts = {}
    for actor in actors:
        surface = classify(actor)
        tags = [tag for tag in actor.tags if not str(tag).startswith(PREFIX)]
        if surface:
            tags.append(ue.Name(PREFIX + surface))
            counts[surface] = counts.get(surface, 0) + 1
        if [str(t) for t in tags] != [str(t) for t in actor.tags]:
            actor.modify()
            actor.tags = tags
    set_step_surfaces(actors)
    ue.log_warning(f"Step surfaces: {counts}")
    if save:
        ue.get_editor_subsystem(ue.LevelEditorSubsystem).save_current_level()
    return counts


if __name__ == "__main__":
    ue.get_editor_subsystem(ue.LevelEditorSubsystem).load_level("/Game/House/L_House")
    tag_step_surfaces()
