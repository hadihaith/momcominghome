r"""Apply imported CC0 PBR materials, replace primitive blockout props, and dress /Game/House/L_House
with standardized assets from /Game/House/Imported/. Run upgrade_house_art.py afterwards.

Run via:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/dress_imported_assets.py -AllowCommandletRendering -unattended -nop4 -abslog="d:\hns\Saved\Logs\DressHouse.log"
"""

from __future__ import annotations

import math
from pathlib import Path
import sys
import unreal as ue

sys.path.insert(0, str(Path(__file__).resolve().parent))
from optimize_house_performance import split_trim
from tag_step_surfaces import tag_step_surfaces

MAP_PATH = "/Game/House/L_House"
DRESS_TAG = "ImportedHouseDress"
FOLDER_NAME = "Imported Dressing"

IMPORTED_MATS = "/Game/House/Imported/Materials"
IMPORTED_MESHES = "/Game/House/Imported/Meshes"

ASSETS = ue.EditorAssetLibrary
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
CUBE = ue.load_asset("/Engine/BasicShapes/Cube")


def find_all_meshes(subpath: str):
    """Locate all StaticMesh assets under /Game/House/Imported/Meshes/<subpath>."""
    base = f"{IMPORTED_MESHES}/{subpath}"
    if ASSETS.does_asset_exist(base):
        obj = ASSETS.load_asset(base)
        if isinstance(obj, ue.StaticMesh):
            return [obj]
    if ASSETS.does_directory_exist(base):
        meshes = []
        for p in sorted(ASSETS.list_assets(base, recursive=True)):
            obj = ASSETS.load_asset(p)
            if isinstance(obj, ue.StaticMesh):
                meshes.append(obj)
        if meshes:
            return meshes
    ue.log_warning(f"DressHouse: could not find imported StaticMesh at {base}")
    return []


def spawn_mesh_group(
    label: str,
    mesh_subpath: str,
    xy: tuple[float, float],
    floor_z: float,
    target_height: float,
    yaw: float = 0.0,
    *,
    collision: bool = False,
    collision_filter: str | None = None,
    max_draw_distance: float = 4500.0,
):
    """Spawn all sub-meshes of a multi-part glTF using one shared combined bounding box scale."""
    meshes = find_all_meshes(mesh_subpath)
    if not meshes:
        return []
    min_x = min(m.get_bounding_box().min.x for m in meshes)
    min_y = min(m.get_bounding_box().min.y for m in meshes)
    min_z = min(m.get_bounding_box().min.z for m in meshes)
    max_x = max(m.get_bounding_box().max.x for m in meshes)
    max_y = max(m.get_bounding_box().max.y for m in meshes)
    max_z = max(m.get_bounding_box().max.z for m in meshes)

    s = target_height / max(0.01, max_z - min_z)
    cx = 0.5 * (min_x + max_x) * s
    cy = 0.5 * (min_y + max_y) * s
    rad = math.radians(yaw)
    rcx = cx * math.cos(rad) - cy * math.sin(rad)
    rcy = cx * math.sin(rad) + cy * math.cos(rad)
    loc = ue.Vector(xy[0] - rcx, xy[1] - rcy, floor_z - min_z * s)
    rot = ue.Rotator(yaw=yaw)

    actors = []
    for mesh in meshes:
        mname = mesh.get_name().lower()
        use_col = (collision_filter in mname) if collision_filter else collision
        actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, loc, rot)
        if not actor:
            continue
        part_label = label if len(meshes) == 1 else f"{label} | {mesh.get_name()}"
        actor.set_actor_label(part_label)
        actor.set_folder_path(FOLDER_NAME)
        actor.set_editor_property("tags", [ue.Name(DRESS_TAG)])
        comp = actor.static_mesh_component
        comp.set_mobility(ue.ComponentMobility.STATIC)
        comp.set_static_mesh(mesh)
        actor.set_actor_scale3d(ue.Vector(s, s, s))
        comp.set_collision_profile_name("BlockAll" if use_col else "NoCollision")
        comp.set_collision_enabled(
            ue.CollisionEnabled.QUERY_AND_PHYSICS if use_col else ue.CollisionEnabled.NO_COLLISION
        )
        actor.set_actor_enable_collision(use_col)
        comp.set_editor_property("generate_overlap_events", False)
        if not use_col:
            comp.set_editor_property("ld_max_draw_distance", max_draw_distance)
            comp.set_editor_property("cast_shadow", target_height >= 35.0)
        actors.append(actor)
    return actors


def clear_previous_dressing():
    removed = 0
    for actor in list(ACTORS.get_all_level_actors()):
        if actor and actor.actor_has_tag(DRESS_TAG):
            ACTORS.destroy_actor(actor)
            removed += 1
    if removed:
        ue.log(f"DressHouse: cleared {removed} prior {DRESS_TAG} actors")


def upgrade_materials(level_actors):
    remap = {
        "MI_HoneyOak": "MI_PBR_LivingOakWood",
        "MI_LightOak": "MI_PBR_KidsOakWood",
        "MI_WalnutBoards": "MI_PBR_MasterWalnutWood",
        "MI_LivingWovenRug": "MI_PBR_LivingWovenRug",
        "MI_KitchenWovenMat": "MI_PBR_KitchenWovenMat",
        "MI_PlayroomRug": "MI_PBR_PlayroomRug",
        "MI_PlushRug": "MI_PBR_PlayroomRug",
        "MI_HallRunner": "MI_PBR_LivingWovenRug",
        "MI_KitchenCeramic": "MI_PBR_KitchenCeramicTile",
        "MI_BathCeramic": "MI_PBR_BathCeramicTile",
        "MI_BathWallTile": "MI_PBR_BathCeramicTile",
        "MI_WarmPlaster": "MI_PBR_WarmPlasterWall",
        "MI_SageWallpaper": "MI_PBR_SageHallWall",
        "MI_BlueWallpaper": "MI_PBR_BlueKidsWall",
        "MI_RoseWallpaper": "MI_PBR_RoseMasterWall",
        "M_Wood": "MI_PBR_LivingOakWood",
    }
    loaded_mats = {}
    for k, v in remap.items():
        path = f"{IMPORTED_MATS}/{v}"
        if ASSETS.does_asset_exist(path):
            loaded_mats[k] = ASSETS.load_asset(path)
    stair_mat = ASSETS.load_asset(f"{IMPORTED_MATS}/MI_PBR_StairWoodPlanks")

    swapped = 0
    for actor in level_actors:
        if not isinstance(actor, ue.StaticMeshActor) or actor.actor_has_tag(DRESS_TAG):
            continue
        label = actor.get_actor_label()
        ll = label.lower()
        comp = actor.static_mesh_component
        if not comp:
            continue
        if ("walk ramp" in ll or "stair tread" in ll or "stair step" in ll) and stair_mat:
            comp.modify()
            comp.set_material(0, stair_mat)
            swapped += 1
            continue
        cur = comp.get_material(0)
        if not cur:
            continue
        cname = cur.get_name()
        if cname == "M_Wood" and not (ll.endswith("| floor") or "landing" in ll):
            continue
        target = loaded_mats.get(cname)
        if target:
            comp.modify()
            comp.set_material(0, target)
            swapped += 1

    ue.log(f"DressHouse: upgraded {swapped} floor/rug/wall/stair surfaces to PBR materials")


def clear_glass():
    """Poly Haven's glass is see-through only in the picture's alpha, which the import drops: that leaves black plates."""
    glass = ASSETS.load_asset("/Game/House/Materials/M_HouseWindowGlass")
    for name in ("alarm_clock_01", "standing_picture_frame_01", "standing_picture_frame_02"):
        for mesh in find_all_meshes(f"PolyHaven/{name}"):
            panes = [i for i, slot in enumerate(mesh.static_materials) if "glass" in str(slot.material_slot_name).lower()]
            if not panes:
                continue
            mesh.modify()
            settings = mesh.get_editor_property("nanite_settings")
            settings.set_editor_property("enabled", False)
            mesh.set_editor_property("nanite_settings", settings)
            for pane in panes:
                mesh.set_material(pane, glass)
            ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False)


def surface_top(by_label, label: str, fallback_xy: tuple[float, float], fallback_z: float):
    actor = by_label.get(label)
    if not actor:
        return fallback_xy[0], fallback_xy[1], fallback_z
    origin, extent = actor.get_actor_bounds(False)
    return origin.x, origin.y, origin.z + extent.z


def spawn_prop(
    label: str,
    mesh_subpath: str,
    xy: tuple[float, float],
    floor_z: float,
    target_height: float,
    yaw: float = 0.0,
    *,
    collision: bool = False,
    collision_filter: str | None = None,
    max_draw_distance: float = 4500.0,
):
    return spawn_mesh_group(
        label,
        mesh_subpath,
        xy,
        floor_z,
        target_height,
        yaw,
        collision=collision,
        collision_filter=collision_filter,
        max_draw_distance=max_draw_distance,
    )


def spawn_box(label: str, pos: tuple[float, float, float], size: tuple[float, float, float], mat, yaw: float = 0.0):
    actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, ue.Vector(*pos), ue.Rotator(yaw=yaw))
    if not actor:
        return None
    actor.set_actor_label(label)
    actor.set_folder_path(FOLDER_NAME)
    actor.set_editor_property("tags", [ue.Name(DRESS_TAG)])
    comp = actor.static_mesh_component
    comp.set_mobility(ue.ComponentMobility.STATIC)
    comp.set_static_mesh(CUBE)
    comp.set_collision_profile_name("NoCollision")
    comp.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
    actor.set_actor_enable_collision(False)
    actor.set_actor_scale3d(ue.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if mat:
        comp.set_material(0, mat)
    return actor


def main():
    if not LEVELS.load_level(MAP_PATH):
        raise RuntimeError(f"Could not open {MAP_PATH}")

    split_trim(ACTORS)
    clear_previous_dressing()
    level_actors = ACTORS.get_all_level_actors()
    by_label = {a.get_actor_label(): a for a in level_actors if a}

    upgrade_materials(level_actors)
    clear_glass()

    # Hide primitive Playpen wood blocks replaced by LEGO-style bricks
    for block_name in ("Playpen | wood block 1", "Playpen | wood block 2", "Playpen | wood block 3"):
        b = by_label.get(block_name)
        if b:
            b.modify()
            b.set_actor_hidden_in_game(True)
            b.set_actor_enable_collision(False)

    grass_mat = ASSETS.load_asset(f"{IMPORTED_MATS}/MI_PBR_BackyardGrass")
    concrete_mat = ASSETS.load_asset(f"{IMPORTED_MATS}/MI_PBR_PatioConcrete")

    placed = []
    groups = 0

    def add(res):
        nonlocal groups
        if isinstance(res, list):
            if res:
                groups += 1
                placed.extend(res)
        elif res:
            groups += 1
            placed.append(res)

    # 1. Playpen toys & LEGO bricks (NoCollision so detained babies never snag)
    # Note: Kenney/cube-pets imported as rigged SkeletalMeshes and are kept ready for future pet Blueprints.
    add(spawn_prop("Imp Playpen Duck", "PolyHaven/rubber_duck_toy", (-1845, 575), 3.2, 26.0, 38.0))
    add(spawn_prop("Imp Playpen Brick 2x4", "Kenney/brick/bevel-hq-brick-2x4", (-1780, 540), 3.2, 14.0, 15.0))
    add(spawn_prop("Imp Playpen Brick 2x2", "Kenney/brick/bevel-hq-brick-2x2", (-1745, 558), 3.2, 14.0, -32.0))
    add(spawn_prop("Imp Playpen Brick 1x4", "Kenney/brick/bevel-hq-brick-1x4", (-1758, 520), 3.2, 14.0, 72.0))
    add(spawn_prop("Imp Playpen Brick Slope", "Kenney/brick/bevel-hq-brick-slope-2x2", (-1725, 545), 3.2, 16.0, 110.0))

    # 2. Living Room (framed in Home Screen Lobby Camera)
    sx, sy, sz = surface_top(by_label, "Living sofa | seat collision", (-870, 513), 74.0)
    add(spawn_prop("Imp Sofa Pillows W", "PolyHaven/throw_pillows_01", (sx - 142, sy - 7), sz, 44.0, 170.0))
    add(spawn_prop("Imp Sofa Pillows E", "PolyHaven/throw_pillows_01", (sx + 140, sy - 4), sz, 42.0, -162.0))

    cx, cy, cz = surface_top(by_label, "Living coffee table | top", (-880, 185), 72.0)
    add(spawn_prop("Imp Coffee Books", "PolyHaven/book_encyclopedia_set_01", (cx - 102, cy - 8), cz, 26.0, 14.0))
    add(spawn_prop("Imp Coffee Mug", "Kenney/food/cup-coffee", (cx + 115, cy + 14), cz, 14.0, -40.0))
    add(spawn_prop("Imp Living Corner Plant", "PolyHaven/potted_plant_01", (-1815, -1120), 0.0, 165.0, 35.0, collision_filter="pot"))

    # 3. Hallway Picture Shelf (settle_house.py builds the shelf itself)
    hx, hy, hz = -1740, 1983, 281.0
    add(spawn_prop("Imp Hall Frame 1", "PolyHaven/standing_picture_frame_01", (hx - 170, hy), hz, 34.0, -90.0))
    add(spawn_prop("Imp Hall Frame 2", "PolyHaven/standing_picture_frame_02", (hx - 75, hy), hz, 30.0, -90.0))
    add(spawn_prop("Imp Hall Alarm Clock", "PolyHaven/alarm_clock_01", (hx + 15, hy), hz, 22.0, -90.0))
    add(spawn_prop("Imp Hall Books", "PolyHaven/book_encyclopedia_set_01", (hx + 140, hy), hz, 32.0, 90.0))

    # 4. Kitchen & Dining Table
    dx, dy, dz = surface_top(by_label, "Cute Dining Table", (1680, -680), 210.0)
    add(spawn_prop("Imp Dining Birthday Cake", "Kenney/food/cake-birthday", (dx, dy), dz, 24.0, 15.0))
    add(spawn_prop("Imp Dining Cereal", "Kenney/food/bowl-cereal", (dx - 52, dy - 42), dz, 14.0, 0.0))
    add(spawn_prop("Imp Dining Cookie", "Kenney/food/cookie-chocolate", (dx + 46, dy - 46), dz, 4.5, 25.0))
    add(spawn_prop("Imp Dining Cupcake", "Kenney/food/cupcake", (dx - 44, dy + 44), dz, 15.0, -20.0))
    add(spawn_prop("Imp Dining Donut", "Kenney/food/donut-sprinkles", (dx + 42, dy + 48), dz, 6.5, 50.0))
    add(spawn_prop("Imp Dining Apple", "Kenney/food/apple", (dx + 68, dy - 5), dz, 12.0, 0.0))
    add(spawn_prop("Imp Dining Mug", "Kenney/food/cup-coffee", (dx - 68, dy + 6), dz, 13.0, 120.0))

    kx, ky, kz = surface_top(by_label, "Cute Kitchen Counter Left", (1090, 360), 445.0)
    add(spawn_prop("Imp Kitchen Enamel Pot", "PolyHaven/pot_enamel_01", (kx - 55, ky - 22), kz, 28.0, 20.0))
    add(spawn_prop("Imp Kitchen Brass Pan", "PolyHaven/brass_pan_01", (kx + 65, ky - 18), kz, 12.0, -45.0))

    # 5. Bathroom Rubber Duckies (1st & 2nd Floor visual gags)
    add(spawn_prop("Imp Bath Duck F1", "PolyHaven/rubber_duck_toy", (-10, 4080), 0.0, 24.0, -135.0))
    add(spawn_prop("Imp Bath Duck F2", "PolyHaven/rubber_duck_toy", (-90, 4240), 700.0, 24.0, -120.0))

    # 6. Kids Bedroom (F1) & Playroom (F2) Football & LEGOs
    add(spawn_prop("Imp Kids Football", "PolyHaven/football", (-960, 3260), 0.0, 30.0, 22.0))
    add(spawn_prop("Imp Playroom Brick A", "Kenney/brick/bevel-hq-brick-2x4", (-1420, 3150), 700.0, 14.0, 25.0))
    add(spawn_prop("Imp Playroom Brick B", "Kenney/brick/bevel-hq-brick-2x2", (-1385, 3175), 700.0, 14.0, -18.0))
    add(spawn_prop("Imp Playroom Duck", "PolyHaven/rubber_duck_toy", (-710, 2630), 828.0, 22.0, -140.0))

    # 7. Master Bedroom & Stair Foyer Storage
    add(spawn_prop("Imp Master Plant", "PolyHaven/potted_plant_02", (1830, 3340), 0.0, 115.0, 130.0, collision_filter="pot"))
    add(spawn_prop("Imp Master Alarm Clock", "PolyHaven/alarm_clock_01", (1770, 4150), 96.0, 20.0, -90.0))
    add(spawn_prop("Imp Master Frame", "PolyHaven/standing_picture_frame_01", (1865, 2620), 820.0, 32.0, 180.0))
    add(spawn_prop("Imp Foyer Box A", "PolyHaven/cardboard_box_01", (-2117, 2284), 0.0, 74.0, 12.0, collision=True))
    add(spawn_prop("Imp Foyer Box B", "PolyHaven/cardboard_box_01", (-2117, 2284), 74.0, 56.0, -24.0, collision=False))

    # 8. Garden on the west side. enclose_house.py fences it in. The east side is the real yard from build_yard_and_basement.py.
    add(spawn_box("Imp Backyard West Lawn", (-2690, -53, -10), (1280, 2954, 20), grass_mat))
    add(spawn_box("Imp Backyard West Patio", (-2150, -520, -4), (360, 900, 16), concrete_mat))
    add(spawn_prop("Imp West Bench", "PolyHaven/painted_wooden_bench", (-2460, -540), 0.0, 108.0, 90.0))
    add(spawn_prop("Imp West Shrub A", "PolyHaven/shrub_01", (-2600, -250), 0.0, 115.0, 45.0))
    add(spawn_prop("Imp West Flower R", "Kenney/nature/flower_redA", (-2320, -340), 0.0, 48.0, 10.0))
    add(spawn_prop("Imp West Flower Y", "Kenney/nature/flower_yellowA", (-2345, -720), 0.0, 48.0, 80.0))

    # Refresh StepSurface.* tags after PBR material swap
    counts = tag_step_surfaces(save=False)

    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP_PATH}")

    ue.log(f"DressHouse: saved L_House with {groups} imported prop groups ({len(placed)} actors), step_surfaces={counts}")


if __name__ == "__main__":
    main()
