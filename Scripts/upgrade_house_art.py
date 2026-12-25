"""One art pass over everything that the earlier map scripts placed in /Game/House/L_House. furnish_rooms.py comes after it.

1. Builds the shared materials and palette (house_materials.py) and puts every wall, floor, rug and piece of furniture on them.
2. Swaps bare boxes, cylinders and balls for the models from create_house_meshes.py.
3. Gives floors the physical material of their footstep surface, and plants the lawn.
4. Checks the result, and stops with an error if anything has no material, no flag for how it is drawn, or no collision.

What players touch does not change: a swapped box stays where it was as an invisible collider, so heights, ledges, hiding
spots and routes are the tested ones. Only throwables change shape. Safe to run again. To swap something else, add a line to
SWAPS or THROWABLES. Run it after place_mischief.py, or whenever another map script or dress_imported_assets.py has run:

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_house_meshes.py
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/upgrade_house_art.py -AllowCommandletRendering
"""

from pathlib import Path
import random
import sys

import unreal as ue

sys.path.insert(0, str(Path(__file__).resolve().parent))
import house_materials
import refine_house_presentation as presentation
from tag_step_surfaces import set_step_surfaces

MAP = "/Game/House/L_House"
CRAFTED = "/Game/House/Furniture/Crafted"
IMPORTED_MESHES = "/Game/House/Imported/Meshes"
TAG = "HouseArt"
ASSETS = ue.EditorAssetLibrary
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
NATIVE = ue.HouseEditorTools

# label: (model, place, yaw, the boxes it covers)
SWAPS = {
    "Ottoman": ("SM_Ottoman", (-1660, 230, 0), 0, ("Ottoman",)),
    "Washing machine": ("SM_FrontLoader", (1000, 1199, 0), 0, ("Washing machine", "Washing machine | porthole")),
    "Front door": ("SM_FrontDoor", (1180, -1426, 0), 0, ("Front door", "Door knob")),
    "Cereal box": ("SM_CerealBox", (1300, 378, 150), 0, ("Cereal box", "Cereal box | stripe")),
    "Counter step low": ("SM_CrateLow", (1040, -230, 0), 0, ("Counter step | low",)),
    "Counter step mid": ("SM_CrateTall", (1050, -35, 0), 0, ("Counter step | mid",)),
    "Living floor lamp": ("SM_FloorLamp", (-196, 660, 0), 0, ("Living lamp | floor base", "Living lamp | floor stem", "Living lamp | floor shade")),
    "Living table lamp": ("SM_TableLamp", (-1153, 1353, 99), 0, ("Living lamp | table base", "Living lamp | table shade")),
    "Playroom toy chest": ("SM_ToyChest", (-1040, 4295, 700), 0, ("Playroom toy chest | Body", "Playroom toy chest | Lid")),
    "Playroom beanbag": ("SM_Beanbag", (-1320, 3900, 700), 30, ("Playroom beanbag",)),
}

# Throwables by name: (model, collision). They keep the size they had.
THROWABLES = {
    "the squishy plushie": ("SM_Plushie", "hull"), "the giant toy block": ("SM_ToyBlock", "box"), "the soccer ball": ("SM_Football", "sphere"),
    "the rubber ducky": ("/Game/House/Yard/SM_RubberDuck", None), "the shampoo bottle": ("SM_Shampoo", "hull"), "the throw pillow": ("SM_Pillow", "box"),
    "the alarm clock": ("SM_AlarmClock", "box"), "Mom's coffee mug": ("SM_Mug", "hull"),
}

# Things from furnish_rooms.py that are in the way, or that kids can throw.
SOLID = {
    "SM_ConsoleTable": "box", "SM_UmbrellaStand": "box", "SM_CounterRun": "box", "SM_CounterLedge": "box", "SM_HighChair": "box", "SM_OpenToyChest": "hull",
    "SM_StepStool": "hull", "SM_FoldedLaundry": "box", "SM_Wellies": "box", "SM_Kettle": "hull", "SM_GamesPad": "box",
}

# Single surfaces that want something other than what house_materials.PLAIN says.
BY_LABEL = {
    "Hallway | Runner Rug": "HallRunner", "Master Bedroom | Rug": "MasterRug", "Master Suite | Plush rug": "MasterRug",
    "Kids Bedroom | Play Rug": "KidsPlayRug", "Playpen | woven play mat": "KidsPlayRug", "Laundry hamper | Lid": "Oak",
    "Wall vent | shelf": "TurnedWood", "Wall vent | grill": "Steel", "Wall vent | slat": "DarkSteel",
    "Cute Couch": "CuteCloth", "Master Love Seat": "CuteCloth",
}


def load(path):
    thing = ASSETS.load_asset(path if path.startswith("/") else f"{CRAFTED}/{path}")
    if not thing:
        raise RuntimeError(f"Missing {path}: run create_house_meshes.py")
    return thing


def label_of(actor):
    return actor.get_actor_label()


def prepare_models(materials):
    """Paints our own models, and gives every swapped-in mesh its collision and detail levels."""
    shapes = {**{name: shape for name, shape in THROWABLES.values() if shape}, **SOLID}
    for path in ASSETS.list_assets(CRAFTED, recursive=False):
        mesh = load(path.split(".")[0])
        slots = [str(slot.material_slot_name) for slot in mesh.static_materials]
        if "WindowGlass" in slots:
            # Nanite cannot draw anything that you can see through.
            nanite = mesh.get_editor_property("nanite_settings")
            nanite.set_editor_property("enabled", False)
            mesh.set_editor_property("nanite_settings", nanite)
        for index, slot in enumerate(slots):
            mesh.set_material(index, materials[slot])
        if not NATIVE.standardize_static_mesh(mesh, shapes.get(mesh.get_name(), "none"), 1200):
            raise RuntimeError(f"Could not prepare {mesh.get_name()}")
        house_materials.save(mesh)
    imported = 0
    for path in ASSETS.list_assets(IMPORTED_MESHES, recursive=True):
        mesh = ASSETS.load_asset(path) if "/StaticMeshes/" in path or "/PolyHaven/" in path else None
        if isinstance(mesh, ue.StaticMesh) and NATIVE.count_simple_collision(mesh) == 0:
            NATIVE.standardize_static_mesh(mesh, "hull", 2500)
            house_materials.save(mesh)
            imported += 1
    ue.log(f"House art: prepared the crafted models and {imported} imported ones")


def clear():
    for actor in ACTORS.get_all_level_actors():
        if actor.actor_has_tag(TAG):
            ACTORS.destroy_actor(actor)


def place(label, mesh, location, yaw, channels):
    actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, ue.Vector(*location), ue.Rotator(yaw=yaw))
    actor.set_actor_label(f"Art | {label}")
    actor.set_folder_path("House Art")
    actor.tags = [ue.Name(TAG)]
    component = actor.static_mesh_component
    component.set_mobility(ue.ComponentMobility.STATIC)
    component.set_static_mesh(mesh)
    component.set_collision_profile_name("NoCollision")
    component.set_editor_property("generate_overlap_events", False)
    component.set_editor_property("lighting_channels", channels)
    actor.set_actor_enable_collision(False)
    return actor


def swap_boxes(by_label):
    """The box stays as the collider; the model is what you see."""
    for label, (model, location, yaw, covers) in SWAPS.items():
        boxes = [actor for name in covers for actor in by_label.get(name, ()) if isinstance(actor, ue.StaticMeshActor)]
        if len(boxes) < len(covers):
            raise RuntimeError(f"{label}: only {[label_of(b) for b in boxes]} of {covers} are in the level")
        for box in boxes:
            box.static_mesh_component.modify()
            box.static_mesh_component.set_visibility(False)
        place(label, load(model), location, yaw, boxes[0].static_mesh_component.get_editor_property("lighting_channels"))


def swap_throwables(actors):
    found = set()
    for actor in actors:
        name = str(actor.get_editor_property("prop_name")) if isinstance(actor, ue.HouseProp) else ""
        if name not in THROWABLES:
            continue
        found.add(name)
        component, mesh = actor.get_editor_property("mesh"), load(THROWABLES[name][0])
        old = component.static_mesh
        if old == mesh:
            continue
        before, after, scale = old.get_bounding_box(), mesh.get_bounding_box(), actor.get_actor_scale3d()
        bottom = actor.get_actor_location().z + before.min.z * scale.z
        size = [(getattr(before.max, k) - getattr(before.min, k)) * getattr(scale, k) / max(0.01, getattr(after.max, k) - getattr(after.min, k)) for k in "xyz"]
        # One scale for all sides keeps a teddy a teddy.
        fit = min(size)
        actor.modify()
        component.set_static_mesh(mesh)
        component.set_editor_property("override_materials", [])
        actor.set_actor_scale3d(ue.Vector(fit, fit, fit))
        location = actor.get_actor_location()
        actor.set_actor_location(ue.Vector(location.x, location.y, bottom - after.min.z * fit), False, True)
    if found != set(THROWABLES):
        raise RuntimeError(f"Throwables missing from the level: {sorted(set(THROWABLES) - found)}")


def unify_materials(actors, materials):
    """Sends every surface to the shared palette, by the name of the material it has now."""
    swaps = {**{old: materials[new] for old, new in house_materials.PLAIN.items()}, "M_Color": materials["Cute"], "M_HouseUpholstery": materials["CuteCloth"]}
    changed = 0
    for actor in actors:
        wanted = BY_LABEL.get(label_of(actor))
        for component in actor.get_components_by_class(ue.StaticMeshComponent):
            if not component.static_mesh:
                continue
            for index in range(component.get_num_materials()):
                current = component.get_material(index)
                if not current:
                    continue
                name, path = current.get_name(), current.get_path_name()
                if wanted:
                    new = materials[wanted]
                elif path.startswith("/Game/KenneyFurniture/"):
                    new = materials.get(house_materials.KENNEY_SLOTS.get(name))
                else:
                    new = swaps.get(name)
                if new and new != current:
                    component.modify()
                    component.set_material(index, new)
                    changed += 1
    ue.log(f"House art: {changed} surfaces moved to the shared palette")


def soften_mom():
    """Her blouse is silk, not vinyl."""
    blouse = ue.load_asset("/Game/House/Characters/Mom/Mom/Materials/Silk_blouse")
    ue.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(blouse, "RoughnessFactor", 0.60)
    ue.MaterialEditingLibrary.update_material_instance(blouse)
    house_materials.save(blouse)


def plant_lawn(actors):
    """Tufts of grass in one instanced mesh that fades out with distance. They stay off anything that stands on the lawn."""
    lawn = [a.get_actor_bounds(False) for a in actors if label_of(a) == "Backyard | Lawn"]
    taken = []
    for actor in actors:
        if not actor.actor_has_tag("YardAndBasement") or "Lawn" in label_of(actor):
            continue
        center, half = actor.get_actor_bounds(False)
        solid = any(word in label_of(actor) for word in ("concrete", "Coping", "Stepping"))
        if center.z - half.z < 12 and center.z + half.z > 1 and (solid or max(half.x, half.y) < 480):
            taken.append((center.x, center.y, half.x + 8, half.y + 8))
    rng, spots = random.Random(31), []
    for center, half in lawn:
        for _ in range(int(half.x * half.y * 4 / 3400)):
            x, y = rng.uniform(center.x - half.x + 30, center.x + half.x - 30), rng.uniform(center.y - half.y + 30, center.y + half.y - 30)
            if not (2060 < x < 5390 and -1470 < y < 1420) or any(abs(x - cx) < hx and abs(y - cy) < hy for cx, cy, hx, hy in taken):
                continue
            size = rng.uniform(0.8, 1.35)
            spots.append(ue.Transform(ue.Vector(x, y, center.z + half.z), ue.Rotator(yaw=rng.uniform(0, 360)), ue.Vector(size, size, size * rng.uniform(0.8, 1.2))))
    holder = ACTORS.spawn_actor_from_class(ue.Actor, ue.Vector(), ue.Rotator())
    holder.set_actor_label("Art | Lawn tufts")
    holder.set_folder_path("House Art")
    holder.tags = [ue.Name(TAG)]
    subobjects, library = ue.get_engine_subsystem(ue.SubobjectDataSubsystem), ue.SubobjectDataBlueprintFunctionLibrary
    root = subobjects.k2_gather_subobject_data_for_instance(holder)[0]
    handle, _ = subobjects.add_new_subobject(ue.AddNewSubobjectParams(parent_handle=root, new_class=ue.HierarchicalInstancedStaticMeshComponent))
    tufts = library.get_associated_object(library.get_data(handle))
    tufts.set_static_mesh(load("SM_GrassTuft"))
    tufts.set_collision_profile_name("NoCollision")
    tufts.set_cast_shadow(False)
    for key, value in (("generate_overlap_events", False), ("affect_distance_field_lighting", False), ("affect_dynamic_indirect_lighting", False),
                       ("instance_start_cull_distance", 1500), ("instance_end_cull_distance", 2600)):
        tufts.set_editor_property(key, value)
    tufts.add_instances(spots, False, True)
    for part in (holder.root_component, tufts):
        part.set_mobility(ue.ComponentMobility.STATIC)
    return len(spots)


def check(actors):
    """Anything here would show up as a grey surface, a hole or something kids can walk through."""
    library, problems = ue.MaterialEditingLibrary, []
    for actor in actors:
        for component in actor.get_components_by_class(ue.StaticMeshComponent):
            mesh = component.static_mesh
            if not mesh or actor.get_editor_property("hidden") or not component.get_editor_property("visible"):
                continue
            usages = []
            if isinstance(component, ue.InstancedStaticMeshComponent):
                usages.append(ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
            if component.mobility == ue.ComponentMobility.STATIC:
                usages.append(ue.MaterialUsage.MATUSAGE_STATIC_LIGHTING)
            if mesh.get_editor_property("nanite_settings").get_editor_property("enabled"):
                usages.append(ue.MaterialUsage.MATUSAGE_NANITE)
            for index in range(component.get_num_materials()):
                material = component.get_material(index)
                if not material:
                    problems.append(f"{label_of(actor)}: slot {index} has no material")
                elif not material.get_path_name().startswith("/Engine/"):
                    problems += [f"{label_of(actor)}: {material.get_name()} lacks {usage}" for usage in usages if not library.has_material_usage(material, usage)]
        if isinstance(actor, ue.HouseProp) and NATIVE.count_simple_collision(actor.get_editor_property("mesh").static_mesh) == 0:
            problems.append(f"{label_of(actor)}: nothing to grab, no simple collision")
    if problems:
        raise RuntimeError(f"House art: {len(problems)} problems: " + "; ".join(problems[:25]))


def main():
    if not LEVELS.load_level(MAP):
        raise RuntimeError(f"Could not open {MAP}")
    materials = house_materials.build_all()
    prepare_models(materials)
    clear()
    actors = ACTORS.get_all_level_actors()
    by_label = {}
    for actor in actors:
        by_label.setdefault(label_of(actor), []).append(actor)
    presentation.tune_grade(ACTORS, {label: found[0] for label, found in by_label.items()})
    soften_mom()
    unify_materials(actors, materials)
    swap_boxes(by_label)
    swap_throwables(actors)
    floors = set_step_surfaces(actors)
    tufts = plant_lawn(actors)
    check(ACTORS.get_all_level_actors())
    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log_warning(f"HOUSE ART: {len(SWAPS)} objects and {len(THROWABLES)} throwables swapped, {floors} floors with a physical material, {tufts} tufts of grass")


if __name__ == "__main__":
    main()
