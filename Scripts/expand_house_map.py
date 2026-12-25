"""Expand /Game/House/L_House into a 6-room suburban house (Living Room, Kitchen, Hallway, Kids Bedroom, Bathroom, Master Bedroom)."""

import math
from pathlib import Path
import sys
import unreal as ue


MAP_PATH = "/Game/House/L_House"
EXPANSION_TAG = "HouseExpansion"
PACK_FRONT_YAW = 90.0

CUTE_MESH_BASE = "/Game/Cute_Furniture_Free/Static_Meshes"
CUTE_ACTOR_BASE = "/Game/Cute_Furniture_Free/Actors"
KENNEY_BASE = "/Game/KenneyFurniture"
MAT_BASE = "/Game/House/Materials"

ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
CUBE = ue.load_asset("/Engine/BasicShapes/Cube")


def load_asset(path: str):
    obj = ASSETS.load_asset(path)
    if not obj:
        ue.log_warning(f"MomsComingHome: missing asset {path}")
    return obj


def ensure_simple_collision(mesh) -> bool:
    if not mesh:
        return False
    try:
        subsystem = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
        if subsystem and subsystem.get_simple_collision_count(mesh) > 0:
            return True
    except Exception:
        pass
    try:
        bs = mesh.get_editor_property("body_setup")
        if bs:
            agg = bs.get_editor_property("agg_geom")
            total = (
                len(agg.get_editor_property("box_elems"))
                + len(agg.get_editor_property("sphere_elems"))
                + len(agg.get_editor_property("capsule_elems"))
                + len(agg.get_editor_property("convex_elems"))
            )
            if total > 0:
                return True
    except Exception:
        pass

    try:
        bs = mesh.get_editor_property("body_setup")
        if not bs:
            bs = ue.BodySetup(outer=mesh)
            mesh.set_editor_property("body_setup", bs)
        bounds = mesh.get_bounding_box()
        center = ue.Vector(
            0.5 * (bounds.min.x + bounds.max.x),
            0.5 * (bounds.min.y + bounds.max.y),
            0.5 * (bounds.min.z + bounds.max.z),
        )
        box = ue.KBoxElem()
        box.set_editor_property("center", center)
        box.set_editor_property("x", max(1.0, bounds.max.x - bounds.min.x))
        box.set_editor_property("y", max(1.0, bounds.max.y - bounds.min.y))
        box.set_editor_property("z", max(1.0, bounds.max.z - bounds.min.z))
        agg = bs.get_editor_property("agg_geom")
        elems = list(agg.get_editor_property("box_elems"))
        elems.append(box)
        agg.set_editor_property("box_elems", elems)
        bs.set_editor_property("agg_geom", agg)
        bs.set_editor_property("collision_trace_flag", ue.CollisionTraceFlag.CTF_USE_DEFAULT)
        mesh.set_editor_property("body_setup", bs)
        ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False)
        return True
    except Exception as exc:
        ue.log_warning(f"MomsComingHome: KBoxElem failed for {mesh.get_name()}: {exc}")
        return False


def get_or_create_material(name: str, color: tuple[float, float, float], roughness: float = 0.82):
    path = f"{MAT_BASE}/M_{name}"
    if ASSETS.does_asset_exist(path):
        mat = ASSETS.load_asset(path)
        if mat:
            return mat

    mat = TOOLS.create_asset(f"M_{name}", MAT_BASE, ue.Material, ue.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(f"Could not create material {path}")
    edit = ue.MaterialEditingLibrary
    base_color = edit.create_material_expression(mat, ue.MaterialExpressionConstant3Vector, -310, 0)
    base_color.set_editor_property("constant", ue.LinearColor(color[0], color[1], color[2], 1.0))
    edit.connect_material_property(base_color, "", ue.MaterialProperty.MP_BASE_COLOR)
    rough = edit.create_material_expression(mat, ue.MaterialExpressionConstant, -310, 170)
    rough.set_editor_property("r", roughness)
    edit.connect_material_property(rough, "", ue.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(mat)
    ASSETS.save_loaded_asset(mat, only_if_is_dirty=False)
    return mat


def build_palette() -> dict[str, object]:
    specs = {
        "Wood": ((0.25, 0.139, 0.075), 0.82),
        "Tile": ((0.56, 0.60, 0.60), 0.82),
        "Rug": ((0.43, 0.092, 0.12), 0.82),
        "Ink": ((0.090, 0.105, 0.18), 0.82),
        "Mint": ((0.15, 0.36, 0.33), 0.82),
        "Yellow": ((0.69, 0.38, 0.088), 0.82),
        "Wall": ((0.42, 0.43, 0.46), 0.82),
        "BathTile": ((0.62, 0.80, 0.84), 0.45),
        "KidsFloor": ((0.48, 0.34, 0.20), 0.75),
        "MasterFloor": ((0.22, 0.14, 0.10), 0.72),
        "HallWall": ((0.58, 0.54, 0.48), 0.85),
        "BathWall": ((0.68, 0.78, 0.78), 0.78),
        "KidsWall": ((0.50, 0.62, 0.76), 0.85),
        "MasterWall": ((0.56, 0.48, 0.54), 0.85),
        "Trim": ((0.86, 0.84, 0.80), 0.68),
    }
    return {k: get_or_create_material(k, col, rough) for k, (col, rough) in specs.items()}


def clear_previous_expansion():
    removed = 0
    for actor in list(ACTORS.get_all_level_actors()):
        if actor and actor.actor_has_tag(EXPANSION_TAG):
            ACTORS.destroy_actor(actor)
            removed += 1
    if removed:
        ue.log(f"MomsComingHome: cleared {removed} prior {EXPANSION_TAG} actors")


def configure_mesh_collision(actor, comp, collision: bool, movable: bool = False):
    comp.set_editor_property(
        "mobility",
        ue.ComponentMobility.MOVABLE if movable else ue.ComponentMobility.STATIC,
    )
    actor.set_actor_enable_collision(collision)
    comp.set_collision_profile_name("BlockAll" if collision else "NoCollision")
    comp.set_collision_enabled(
        ue.CollisionEnabled.QUERY_AND_PHYSICS if collision else ue.CollisionEnabled.NO_COLLISION
    )


def spawn_box(
    label: str,
    center: tuple[float, float, float],
    size: tuple[float, float, float],
    mat,
    *,
    collision: bool = True,
    hidden_in_game: bool = False,
    mantle: bool = False,
    movable: bool = False,
):
    actor = ACTORS.spawn_actor_from_class(
        ue.StaticMeshActor,
        ue.Vector(center[0], center[1], center[2]),
        ue.Rotator(0.0, 0.0, 0.0),
    )
    if not actor:
        raise RuntimeError(f"Could not spawn box {label}")
    actor.set_actor_label(label)
    tags = [EXPANSION_TAG]
    if mantle:
        tags.append("MantleSurface")
    actor.set_editor_property("tags", tags)
    comp = actor.static_mesh_component
    comp.set_static_mesh(CUBE)
    if mat:
        comp.set_material(0, mat)
    configure_mesh_collision(actor, comp, collision, movable=movable)
    actor.set_actor_scale3d(ue.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if hidden_in_game:
        actor.set_actor_hidden_in_game(True)
    return actor


def spawn_wall_span(
    prefix: str,
    x0: float,
    x1: float,
    y0: float,
    y1: float,
    z0: float,
    z1: float,
    mat,
):
    cx = 0.5 * (x0 + x1)
    cy = 0.5 * (y0 + y1)
    cz = 0.5 * (z0 + z1)
    sx = abs(x1 - x0)
    sy = abs(y1 - y0)
    sz = abs(z1 - z0)
    return spawn_box(prefix, (cx, cy, cz), (sx, sy, sz), mat, collision=True)


def spawn_door_frame_x(prefix: str, door_x0: float, door_x1: float, wall_y: float, trim_mat, wall_mat, wall_h: float = 650.0, door_h: float = 430.0, thick: float = 100.0):
    # Top lintel above doorway
    spawn_wall_span(f"{prefix} | Lintel", door_x0, door_x1, wall_y - 0.5 * thick, wall_y + 0.5 * thick, door_h, wall_h, wall_mat)
    # Trim jambs & header. The header covers the lintel's own underside, or the two would flicker.
    trim_t, jamb = thick + 16.0, door_h - 1.0
    spawn_box(f"{prefix} | Trim Left", (door_x0 + 8.0, wall_y, 0.5 * jamb), (16.0, trim_t, jamb), trim_mat, collision=False)
    spawn_box(f"{prefix} | Trim Right", (door_x1 - 8.0, wall_y, 0.5 * jamb), (16.0, trim_t, jamb), trim_mat, collision=False)
    spawn_box(f"{prefix} | Trim Top", (0.5 * (door_x0 + door_x1), wall_y, door_h + 9.5), ((door_x1 - door_x0) + 16.0, trim_t, 21.0), trim_mat, collision=False)


def spawn_door_frame_y(prefix: str, wall_x: float, door_y0: float, door_y1: float, trim_mat, wall_mat, wall_h: float = 650.0, door_h: float = 430.0, thick: float = 100.0):
    spawn_wall_span(f"{prefix} | Lintel", wall_x - 0.5 * thick, wall_x + 0.5 * thick, door_y0, door_y1, door_h, wall_h, wall_mat)
    trim_t, jamb = thick + 16.0, door_h - 1.0
    spawn_box(f"{prefix} | Trim South", (wall_x, door_y0 + 8.0, 0.5 * jamb), (trim_t, 16.0, jamb), trim_mat, collision=False)
    spawn_box(f"{prefix} | Trim North", (wall_x, door_y1 - 8.0, 0.5 * jamb), (trim_t, 16.0, jamb), trim_mat, collision=False)
    spawn_box(f"{prefix} | Trim Top", (wall_x, 0.5 * (door_y0 + door_y1), door_h + 9.5), (trim_t, (door_y1 - door_y0) + 16.0, 21.0), trim_mat, collision=False)


def _compute_placement_transform(
    min_pt: tuple[float, float, float],
    max_pt: tuple[float, float, float],
    target_xy: tuple[float, float],
    floor_z: float,
    target_height: float,
    desired_front_yaw: float,
    target_size: tuple[float, float, float] | None = None,
):
    raw_x = max(1.0, max_pt[0] - min_pt[0])
    raw_y = max(1.0, max_pt[1] - min_pt[1])
    raw_z = max(1.0, max_pt[2] - min_pt[2])

    if target_size is not None:
        sx = target_size[0] / raw_x
        sy = target_size[1] / raw_y
        sz = target_size[2] / raw_z
    else:
        s = target_height / raw_z
        sx = sy = sz = s

    local_cx = 0.5 * (min_pt[0] + max_pt[0]) * sx
    local_cy = 0.5 * (min_pt[1] + max_pt[1]) * sy

    yaw = desired_front_yaw - PACK_FRONT_YAW
    rad = math.radians(yaw)
    cos_y = math.cos(rad)
    sin_y = math.sin(rad)
    rot_cx = local_cx * cos_y - local_cy * sin_y
    rot_cy = local_cx * sin_y + local_cy * cos_y

    loc = ue.Vector(
        target_xy[0] - rot_cx,
        target_xy[1] - rot_cy,
        floor_z - min_pt[2] * sz,
    )
    rot = ue.Rotator(yaw=yaw)
    scale = ue.Vector(sx, sy, sz)
    return loc, rot, scale


def _spawn_mesh_actor(
    label: str,
    mesh,
    loc: ue.Vector,
    rot: ue.Rotator,
    scale: ue.Vector,
    collision: bool,
    movable: bool = False,
    mantle: bool = False,
):
    if collision:
        ensure_simple_collision(mesh)
    actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, loc, rot)
    if not actor:
        raise RuntimeError(f"Could not spawn {label}")
    actor.set_actor_label(label)
    tags = [EXPANSION_TAG]
    if mantle:
        tags.append("MantleSurface")
    actor.set_editor_property("tags", tags)
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh)
    comp.set_editor_property("override_materials", [])
    configure_mesh_collision(actor, comp, collision, movable=movable)
    actor.set_actor_scale3d(scale)
    return actor


def place_mesh(
    label: str,
    full_path: str,
    target_xy: tuple[float, float],
    floor_z: float,
    target_height: float,
    desired_front_yaw: float,
    *,
    collision: bool = True,
    target_size: tuple[float, float, float] | None = None,
    movable: bool = False,
    mantle: bool = False,
):
    mesh = load_asset(full_path)
    if not mesh:
        return None
    b = mesh.get_bounding_box()
    loc, rot, scale = _compute_placement_transform(
        (b.min.x, b.min.y, b.min.z),
        (b.max.x, b.max.y, b.max.z),
        target_xy,
        floor_z,
        target_height,
        desired_front_yaw,
        target_size=target_size,
    )
    return _spawn_mesh_actor(label, mesh, loc, rot, scale, collision, movable=movable, mantle=mantle)


def place_cute_mesh(label: str, subpath: str, *args, **kwargs):
    return place_mesh(label, f"{CUTE_MESH_BASE}/{subpath}", *args, **kwargs)


def place_kenney_group(
    label: str,
    mesh_subpaths: list[str],
    target_xy: tuple[float, float],
    floor_z: float,
    target_height: float,
    desired_front_yaw: float,
    *,
    collision: bool = True,
    target_size: tuple[float, float, float] | None = None,
    movable: bool = False,
    mantle: bool = False,
):
    meshes = []
    for sub in mesh_subpaths:
        m = load_asset(f"{KENNEY_BASE}/{sub}")
        if m:
            meshes.append(m)
    if not meshes:
        return None

    min_x = min_y = min_z = float("inf")
    max_x = max_y = max_z = float("-inf")
    for m in meshes:
        b = m.get_bounding_box()
        min_x = min(min_x, b.min.x)
        min_y = min(min_y, b.min.y)
        min_z = min(min_z, b.min.z)
        max_x = max(max_x, b.max.x)
        max_y = max(max_y, b.max.y)
        max_z = max(max_z, b.max.z)

    loc, rot, scale = _compute_placement_transform(
        (min_x, min_y, min_z),
        (max_x, max_y, max_z),
        target_xy,
        floor_z,
        target_height,
        desired_front_yaw,
        target_size=target_size,
    )
    main_actor = None
    for idx, m in enumerate(meshes):
        part_label = label if idx == 0 else f"{label} | Part {idx}"
        part_col = collision if idx == 0 else False
        a = _spawn_mesh_actor(
            part_label,
            m,
            loc,
            rot,
            scale,
            part_col,
            movable=movable,
            mantle=(mantle and idx == 0),
        )
        if idx == 0:
            main_actor = a
    return main_actor


def place_cute_prefab(
    label: str,
    actor_bp_name: str,
    target_xy: tuple[float, float],
    floor_z: float,
    target_height: float,
    desired_front_yaw: float,
    *,
    collision: bool = False,
    target_size: tuple[float, float, float] | None = None,
    movable: bool = False,
    mantle: bool = False,
):
    full = f"{CUTE_ACTOR_BASE}/{actor_bp_name}"
    bp_class = ASSETS.load_blueprint_class(full)
    if not bp_class:
        bp_asset = ASSETS.load_asset(full)
        if bp_asset and hasattr(bp_asset, "generated_class"):
            bp_class = bp_asset.generated_class()
    if not bp_class:
        ue.log_warning(f"MomsComingHome: missing prefab {full}")
        return None

    temp = ACTORS.spawn_actor_from_class(bp_class, ue.Vector(0.0, 0.0, 0.0), ue.Rotator(0.0, 0.0, 0.0))
    if not temp:
        return None
    try:
        mesh_comps = [
            c for c in temp.get_components_by_class(ue.StaticMeshComponent) if c.get_editor_property("static_mesh")
        ]
        if not mesh_comps:
            return None

        min_x = min_y = min_z = float("inf")
        max_x = max_y = max_z = float("-inf")
        for comp in mesh_comps:
            sm = comp.get_editor_property("static_mesh")
            b = sm.get_bounding_box()
            xf = comp.get_world_transform()
            for bx in (b.min.x, b.max.x):
                for by in (b.min.y, b.max.y):
                    for bz in (b.min.z, b.max.z):
                        pt = xf.transform_location(ue.Vector(bx, by, bz))
                        min_x = min(min_x, pt.x)
                        min_y = min(min_y, pt.y)
                        min_z = min(min_z, pt.z)
                        max_x = max(max_x, pt.x)
                        max_y = max(max_y, pt.y)
                        max_z = max(max_z, pt.z)

        root_loc, root_rot, root_scale = _compute_placement_transform(
            (min_x, min_y, min_z),
            (max_x, max_y, max_z),
            target_xy,
            floor_z,
            target_height,
            desired_front_yaw,
            target_size=target_size,
        )
        temp.set_actor_location(root_loc, False, False)
        temp.set_actor_rotation(root_rot, False)
        temp.set_actor_scale3d(root_scale)

        main_actor = None
        for idx, comp in enumerate(mesh_comps):
            sm = comp.get_editor_property("static_mesh")
            part_xf = comp.get_world_transform()
            part_label = label if idx == 0 else f"{label} | Part {idx}"
            a = _spawn_mesh_actor(
                part_label,
                sm,
                part_xf.translation,
                part_xf.rotation.rotator(),
                part_xf.scale3d,
                collision if idx == 0 else False,
                movable=movable,
                mantle=(mantle and idx == 0),
            )
            if idx == 0:
                main_actor = a
        return main_actor
    finally:
        ACTORS.destroy_actor(temp)


def spawn_hiding_spot(
    name: str,
    loc: tuple[float, float, float],
    yaw: float,
    extent: tuple[float, float, float],
    exit_offset: tuple[float, float, float],
    voice,
    dusty: bool = False,
):
    cls = ue.load_class(None, "/Script/MomsSlipper.HouseSpot")
    actor = ACTORS.spawn_actor_from_class(cls, ue.Vector(*loc), ue.Rotator(yaw=yaw))
    if not actor:
        raise RuntimeError(f"Could not place hiding spot {name}")
    actor.set_actor_label(name)
    actor.set_editor_property("tags", [EXPANSION_TAG])
    actor.set_editor_property("spot_name", name)
    actor.set_editor_property("dusty", dusty)
    actor.set_editor_property("voice", voice)
    actor.set_editor_property("exit_offset", ue.Vector(*exit_offset))
    hit_box = actor.get_editor_property("hit_box")
    hit_box.set_editor_property("box_extent", ue.Vector(*extent))
    return actor


def spawn_yeet_prop(
    prop_name: str,
    mesh_subpath: str,
    loc_xy: tuple[float, float],
    floor_z: float,
    target_max_dim: float,
    desired_front_yaw: float = -90.0,
):
    mesh = load_asset(f"{CUTE_MESH_BASE}/{mesh_subpath}")
    if not mesh:
        return None
    ensure_simple_collision(mesh)
    b = mesh.get_bounding_box()
    max_dim = max(1.0, b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z)
    scale = target_max_dim / max_dim
    base_z = floor_z + 2.0 - b.min.z * scale

    cls = ue.load_class(None, "/Script/MomsSlipper.HouseProp")
    actor = ACTORS.spawn_actor_from_class(
        cls,
        ue.Vector(loc_xy[0], loc_xy[1], base_z),
        ue.Rotator(yaw=desired_front_yaw - PACK_FRONT_YAW),
    )
    if not actor:
        raise RuntimeError(f"Could not place prop {prop_name}")
    actor.set_actor_label(prop_name)
    actor.set_editor_property("tags", [EXPANSION_TAG])
    actor.set_editor_property("prop_name", prop_name)
    comp = actor.get_editor_property("mesh")
    comp.set_static_mesh(mesh)
    comp.set_editor_property("override_materials", [])
    actor.set_actor_scale3d(ue.Vector(scale, scale, scale))
    return actor


def spawn_point_light(label: str, loc: tuple[float, float, float], color_rgb: tuple[int, int, int], intensity: float = 9200.0):
    light = ACTORS.spawn_actor_from_class(ue.PointLight, ue.Vector(*loc), ue.Rotator())
    if not light:
        return None
    light.set_actor_label(label)
    light.set_editor_property("tags", [EXPANSION_TAG])
    comp = light.get_component_by_class(ue.PointLightComponent)
    comp.set_attenuation_radius(2300.0)
    comp.set_intensity(intensity)
    comp.set_editor_property("light_color", ue.Color(color_rgb[0], color_rgb[1], color_rgb[2], 255))
    comp.set_editor_property("cast_shadows", False)
    return light


def open_existing_back_wall(palette):
    for actor in ACTORS.get_all_level_actors():
        if isinstance(actor, ue.StaticMeshActor) and not actor.actor_has_tag(EXPANSION_TAG):
            if actor.get_actor_label() == "Back wall":
                actor.set_actor_hidden_in_game(True)
                configure_mesh_collision(actor, actor.static_mesh_component, collision=False, movable=False)

    wall_mat = palette["Wall"]
    trim_mat = palette["Trim"]
    # Replace Y=1480 with 3 segments and two 400cm wide archways (X: [-430,-30] and [300,700])
    spawn_wall_span("North Wall | Living West", -2040.0, -430.0, 1430.0, 1530.0, 0.0, 650.0, wall_mat)
    spawn_door_frame_x("North Wall | Living Hall Door", -430.0, -30.0, 1480.0, trim_mat, wall_mat)
    spawn_wall_span("North Wall | Center Pier", -30.0, 300.0, 1430.0, 1530.0, 0.0, 650.0, wall_mat)
    spawn_door_frame_x("North Wall | Kitchen Hall Door", 300.0, 700.0, 1480.0, trim_mat, wall_mat)
    spawn_wall_span("North Wall | Kitchen East", 700.0, 2050.0, 1430.0, 1530.0, 0.0, 650.0, wall_mat)


def build_north_wing_shell(palette):
    # Floors (top surface flush at Z = 0)
    spawn_box("Hallway | Floor", (5.0, 1740.0, -35.0), (4000.0, 620.0, 70.0), palette["Wood"])
    spawn_box("Hallway | Runner Rug", (0.0, 1750.0, 1.0), (3300.0, 260.0, 3.0), palette["Rug"], collision=False)

    spawn_box("Kids Bedroom | Floor", (-1272.5, 3215.0, -35.0), (1445.0, 2330.0, 70.0), palette["KidsFloor"])
    spawn_box("Kids Bedroom | Play Rug", (-1240.0, 3250.0, 1.0), (740.0, 820.0, 3.0), palette["Mint"], collision=False)

    spawn_box("Bathroom | Floor", (50.0, 3215.0, -35.0), (1200.0, 2330.0, 70.0), palette["BathTile"])

    spawn_box("Master Bedroom | Floor", (1327.5, 3215.0, -35.0), (1355.0, 2330.0, 70.0), palette["MasterFloor"])
    spawn_box("Master Bedroom | Rug", (1280.0, 3220.0, 1.0), (880.0, 960.0, 3.0), palette["Rug"], collision=False)

    # Outer North Wing perimeter walls (Z: 0..650)
    spawn_wall_span("North Wing | West Wall", -2040.0, -1940.0, 1480.0, 4480.0, 0.0, 650.0, palette["HallWall"])
    spawn_wall_span("North Wing | East Wall", 1950.0, 2050.0, 1480.0, 4480.0, 0.0, 650.0, palette["HallWall"])
    spawn_wall_span("North Wing | Back Wall", -2040.0, 2050.0, 4380.0, 4480.0, 0.0, 650.0, palette["MasterWall"])

    # Hallway North Partition Wall (Y = 2050) with 3 wide doorways
    hall_wall = palette["HallWall"]
    trim = palette["Trim"]
    spawn_wall_span("Hallway North | Seg W1", -2040.0, -1460.0, 2000.0, 2100.0, 0.0, 650.0, hall_wall)
    spawn_door_frame_x("Kids Bedroom | Doorway", -1460.0, -1040.0, 2050.0, trim, hall_wall)
    spawn_wall_span("Hallway North | Seg Mid1", -1040.0, -150.0, 2000.0, 2100.0, 0.0, 650.0, hall_wall)
    spawn_door_frame_x("Bathroom | Doorway", -150.0, 250.0, 2050.0, trim, hall_wall)
    spawn_wall_span("Hallway North | Seg Mid2", 250.0, 1090.0, 2000.0, 2100.0, 0.0, 650.0, hall_wall)
    spawn_door_frame_x("Master Bedroom | Doorway", 1090.0, 1510.0, 2050.0, trim, hall_wall)
    spawn_wall_span("Hallway North | Seg E1", 1510.0, 2050.0, 2000.0, 2100.0, 0.0, 650.0, hall_wall)

    # Interior North-South room partitions (X = -550 and X = +650), each with a 380cm chase-loop doorway
    kids_bath = palette["KidsWall"]
    spawn_wall_span("Partition Kids-Bath | South", -600.0, -500.0, 2050.0, 3420.0, 0.0, 650.0, kids_bath)
    spawn_door_frame_y("Kids-Bath | Side Door", -550.0, 3420.0, 3800.0, trim, kids_bath)
    spawn_wall_span("Partition Kids-Bath | North", -600.0, -500.0, 3800.0, 4430.0, 0.0, 650.0, kids_bath)

    bath_master = palette["BathWall"]
    spawn_wall_span("Partition Bath-Master | South", 600.0, 700.0, 2050.0, 3420.0, 0.0, 650.0, bath_master)
    spawn_door_frame_y("Bath-Master | Ensuite Door", 650.0, 3420.0, 3800.0, trim, bath_master)
    spawn_wall_span("Partition Bath-Master | North", 600.0, 700.0, 3800.0, 4430.0, 0.0, 650.0, bath_master)


def furnish_expansion(palette):
    muffled = ue.HouseVoice.MUFFLED
    echo = ue.HouseVoice.ECHO

    # 1. Living Room & Entry upgrades (clear of all Kid PlayerStarts at X=-1430..-302, Y=-1130)
    place_kenney_group(
        "Living TV Stand",
        [
            "cabinetTelevisionDoors/StaticMeshes/cabinetTelevisionDoors_Clone_",
            "cabinetTelevisionDoors/StaticMeshes/doorLeft",
            "cabinetTelevisionDoors/StaticMeshes/doorRight",
        ],
        (200.0, -1330.0),
        0.0,
        115.0,
        90.0,
        collision=True,
    )
    place_kenney_group(
        "Living Modern TV",
        ["televisionModern/StaticMeshes/televisionModern"],
        (200.0, -1330.0),
        115.0,
        155.0,
        90.0,
        collision=False,
    )
    place_kenney_group("Living Speaker Left", ["speaker/StaticMeshes/speaker"], (-10.0, -1345.0), 0.0, 200.0, 90.0, collision=True)
    place_kenney_group("Living Speaker Right", ["speaker/StaticMeshes/speaker"], (410.0, -1345.0), 0.0, 200.0, 90.0, collision=True)
    place_kenney_group("Front Doormat", ["rugDoormat/StaticMeshes/rugDoormat"], (1180.0, -1340.0), 1.0, 6.0, 90.0, collision=False, target_size=(340.0, 190.0, 5.0))

    # 2. Kitchen upgrades (clear of Mom spawn at (1160, -1140) and kitchen test lane)
    place_kenney_group(
        "Kitchen Stove",
        ["kitchenStove/StaticMeshes/kitchenStove_Clone_", "kitchenStove/StaticMeshes/door"],
        (1825.0, -240.0),
        0.0,
        245.0,
        180.0,
        collision=True,
        mantle=True,
    )
    place_kenney_group(
        "Kitchen Range Hood",
        ["hoodModern/StaticMeshes/hoodModern"],
        (1825.0, -240.0),
        380.0,
        200.0,
        180.0,
        collision=False,
    )
    place_kenney_group(
        "Kitchen Sink Station",
        ["kitchenSink/StaticMeshes/kitchenSink_Clone_", "kitchenSink/StaticMeshes/door"],
        (1825.0, -490.0),
        0.0,
        255.0,
        180.0,
        collision=True,
    )
    place_kenney_group(
        "Kitchen Coffee Machine",
        ["kitchenCoffeeMachine/StaticMeshes/kitchenCoffeeMachine_Clone_", "kitchenCoffeeMachine/StaticMeshes/mug"],
        (1320.0, 360.0),
        448.0,
        80.0,
        -90.0,
        collision=False,
    )
    place_kenney_group("Kitchen Toaster", ["toaster/StaticMeshes/toaster"], (1210.0, 290.0), 448.0, 52.0, -90.0, collision=False)
    place_kenney_group(
        "Kitchen Blender",
        ["kitchenBlender/StaticMeshes/kitchenBlender_Clone_", "kitchenBlender/StaticMeshes/blenderCup", "kitchenBlender/StaticMeshes/blenderTop"],
        (1400.0, 280.0),
        448.0,
        92.0,
        -90.0,
        collision=False,
    )
    place_kenney_group("Kitchen Trashcan", ["trashcan/StaticMeshes/trashcan"], (1845.0, -1060.0), 0.0, 145.0, 180.0, collision=True)

    # 3. Central Hallway (Y: 1430..2050)
    place_kenney_group("Hallway Coat Rack", ["coatRackStanding/StaticMeshes/coatRackStanding"], (-1820.0, 1740.0), 0.0, 270.0, 0.0, collision=True)
    place_kenney_group(
        "Hallway Bookcase",
        ["bookcaseClosedDoors/StaticMeshes/bookcaseClosedDoors_Clone_", "bookcaseClosedDoors/StaticMeshes/doorLeft", "bookcaseClosedDoors/StaticMeshes/doorRight"],
        (-740.0, 1930.0),
        0.0,
        320.0,
        -90.0,
        collision=True,
    )
    # Hallway hiding spot cabinet (Movable overlay over static collider)
    spawn_box("Hallway Cabinet | Collider", (820.0, 1920.0, 145.0), (260.0, 150.0, 290.0), palette["Wood"], hidden_in_game=True, mantle=True)
    place_cute_prefab("Hallway Linen Cabinet", "AC_Closet_01", (820.0, 1920.0), 0.0, 290.0, -90.0, collision=False, target_size=(270.0, 160.0, 290.0), movable=True)
    spawn_hiding_spot("Hallway cabinet", (820.0, 1820.0, 91.0), 90.0, (24.0, 82.0, 76.0), (-135.0, 0.0, -39.0), muffled, dusty=True)

    place_cute_mesh("Hallway Lounge Chair", "Furniture/SM_Armchair_18", (1760.0, 1740.0), 0.0, 250.0, 180.0, collision=True, mantle=True)
    place_cute_mesh("Hallway Art Left", "Decorations/SM_Picture_08", (-1740.0, 1985.0), 350.0, 170.0, -90.0, collision=False)
    place_cute_mesh("Hallway Art Center", "Decorations/SM_Picture_17", (-440.0, 1985.0), 360.0, 165.0, -90.0, collision=False)
    place_cute_mesh("Hallway Art Right", "Decorations/SM_Picture_21", (1740.0, 1985.0), 355.0, 165.0, -90.0, collision=False)
    place_cute_mesh("Hallway Plant West", "Plants/SM_Plants_15", (-1820.0, 1920.0), 0.0, 240.0, -45.0, collision=False)
    place_cute_mesh("Hallway Plant East", "Plants/SM_Plants_19", (1820.0, 1560.0), 0.0, 240.0, 135.0, collision=False)

    # 4. Kids Bedroom (NW: X: [-1940, -600], Y: [2100, 4380])
    spawn_box("Kids Bunk Bed | Collider", (-1660.0, 3920.0, 145.0), (260.0, 420.0, 290.0), palette["Ink"], hidden_in_game=True, mantle=True)
    place_kenney_group(
        "Kids Bunk Bed",
        [
            "bedBunk/StaticMeshes/bedBunk_Clone_",
            "bedBunk/StaticMeshes/coverBottom",
            "bedBunk/StaticMeshes/pillowBottom",
            "bedBunk/StaticMeshes/coverTop",
            "bedBunk/StaticMeshes/pillowTop",
        ],
        (-1660.0, 3920.0),
        0.0,
        305.0,
        -90.0,
        collision=False,
        target_size=(270.0, 430.0, 305.0),
        movable=True,
    )
    spawn_hiding_spot("Under the bunk bed", (-1510.0, 3920.0, 66.0), 180.0, (24.0, 82.0, 56.0), (-125.0, 0.0, -14.0), muffled, dusty=True)

    # Stepped Cardboard Boxes next to Bunk Bed for Kids parkour up onto the bunk
    place_kenney_group("Kids Box Step Low", ["cardboardBoxClosed/StaticMeshes/cardboardBoxClosed"], (-1340.0, 3660.0), 0.0, 105.0, -90.0, collision=True, mantle=True)
    place_kenney_group("Kids Box Step Mid", ["cardboardBoxClosed/StaticMeshes/cardboardBoxClosed"], (-1340.0, 3830.0), 0.0, 195.0, -90.0, collision=True, mantle=True)
    place_kenney_group("Kids Open Box", ["cardboardBoxOpen/StaticMeshes/cardboardBoxOpen"], (-1800.0, 3360.0), 0.0, 110.0, 0.0, collision=True)

    place_cute_mesh("Kids Single Bed", "Furniture/SM_Bed_07", (-1680.0, 2760.0), 0.0, 230.0, 0.0, collision=True, mantle=True)
    place_kenney_group("Kids Floor Lamp", ["lampRoundFloor/StaticMeshes/lampRoundFloor"], (-1840.0, 2240.0), 0.0, 275.0, 0.0, collision=True)
    place_kenney_group("Kids Toy Bookcase", ["bookcaseOpen/StaticMeshes/bookcaseOpen"], (-1180.0, 4270.0), 0.0, 310.0, -90.0, collision=True)

    # Kids Wardrobe hiding spot
    spawn_box("Kids Closet | Collider", (-760.0, 4210.0, 165.0), (260.0, 160.0, 330.0), palette["Mint"], hidden_in_game=True, mantle=True)
    place_cute_prefab("Kids Wardrobe", "AC_Closet_02", (-760.0, 4210.0), 0.0, 330.0, -90.0, collision=False, target_size=(270.0, 165.0, 330.0), movable=True)
    spawn_hiding_spot("Kids closet", (-760.0, 4110.0, 91.0), 90.0, (24.0, 82.0, 76.0), (-125.0, 0.0, -39.0), muffled, dusty=False)

    # Kids Study Desk corner
    place_cute_mesh("Kids Study Desk", "Furniture/SM_Work_Table_06", (-770.0, 2740.0), 0.0, 210.0, 180.0, collision=True)
    place_kenney_group("Kids Laptop", ["laptop/StaticMeshes/laptop"], (-750.0, 2740.0), 210.0, 58.0, 180.0, collision=False)
    place_cute_mesh("Kids Book Stack", "Decorations/SM_Book_08", (-780.0, 2570.0), 210.0, 42.0, 155.0, collision=False)
    place_cute_mesh("Kids Homework", "Decorations/SM_Paper_01", (-740.0, 2890.0), 210.0, 6.0, 190.0, collision=False)
    place_cute_mesh("Kids Study Chair", "Furniture/SM_Chair_PC_04", (-960.0, 2740.0), 0.0, 220.0, 0.0, collision=False)
    place_kenney_group("Kids Ceiling Fan", ["ceilingFan/StaticMeshes/ceilingFan"], (-1250.0, 3220.0), 580.0, 65.0, 0.0, collision=False)

    # 5. Full Bathroom (N-Center: X: [-500, +600], Y: [2100, 4380])
    # Bathtub hiding spot (Movable overlay over low MantleSurface rim collider)
    spawn_box("Bathroom Tub | Collider", (-220.0, 4130.0, 55.0), (310.0, 150.0, 110.0), palette["BathTile"], hidden_in_game=True, mantle=True)
    place_cute_mesh("Cute Bathtub", "Bathroom/SM_Bath_03", (-220.0, 4130.0), 0.0, 320.0, -90.0, collision=False, target_size=(330.0, 165.0, 320.0), movable=True)
    spawn_hiding_spot("In the bathtub", (-220.0, 4035.0, 76.0), 90.0, (24.0, 82.0, 58.0), (-125.0, 0.0, -24.0), echo, dusty=False)

    # Walk-in Shower hiding spot
    spawn_box("Bathroom Shower | Collider", (440.0, 4140.0, 175.0), (150.0, 150.0, 350.0), palette["Trim"], hidden_in_game=True)
    place_kenney_group(
        "Bathroom Walk-In Shower",
        [
            "showerRound/StaticMeshes/showerRound_Clone_",
            "showerRound/StaticMeshes/doorLeft",
            "showerRound/StaticMeshes/doorRight",
            "showerRound/StaticMeshes/faucet",
        ],
        (410.0, 4110.0),
        0.0,
        365.0,
        -135.0,
        collision=False,
        movable=True,
    )
    spawn_hiding_spot("In the shower", (315.0, 4015.0, 96.0), 45.0, (24.0, 76.0, 76.0), (-135.0, 0.0, -44.0), echo, dusty=False)

    # Toilet, Vanity Sink + Mixer + Mirror + Toothbrush/Toothpaste, Stacked Washer/Dryer, Cabinet, Bath Mat
    place_cute_prefab("Bathroom Toilet", "AC_Toilet_03", (-355.0, 2940.0), 0.0, 195.0, 0.0, collision=True, mantle=True)
    place_cute_mesh("Bathroom Vanity Sink", "Bathroom/SM_Wash_Basin_07", (465.0, 2920.0), 0.0, 235.0, 180.0, collision=True)
    place_cute_mesh("Bathroom Faucet", "Bathroom/SM_Mixer_08", (495.0, 2920.0), 178.0, 46.0, 180.0, collision=False)
    place_cute_mesh("Bathroom Toothbrush", "Bathroom/SM_Toothbrush_01", (470.0, 2874.0), 178.0, 8.0, 160.0, collision=False)
    place_cute_mesh("Bathroom Toothpaste", "Bathroom/SM_Toothpaste_01", (475.0, 2990.0), 178.0, 16.0, 170.0, collision=False)
    place_kenney_group("Bathroom Mirror", ["bathroomMirror/StaticMeshes/bathroomMirror"], (555.0, 2920.0), 270.0, 155.0, 180.0, collision=False)
    place_kenney_group(
        "Bathroom Washer Dryer",
        [
            "washerDryerStacked/StaticMeshes/washerDryerStacked_Clone_",
            "washerDryerStacked/StaticMeshes/washerDoor",
            "washerDryerStacked/StaticMeshes/dryerDoor",
        ],
        (-360.0, 2350.0),
        0.0,
        355.0,
        0.0,
        collision=True,
        mantle=True,
    )
    place_kenney_group(
        "Bathroom Towel Cabinet",
        ["bathroomCabinet/StaticMeshes/bathroomCabinet_Clone_", "bathroomCabinet/StaticMeshes/door"],
        (465.0, 2350.0),
        0.0,
        245.0,
        180.0,
        collision=True,
    )
    place_kenney_group("Bathroom Bath Mat", ["rugRounded/StaticMeshes/rugRounded"], (50.0, 3360.0), 1.0, 5.0, 0.0, collision=False, target_size=(260.0, 380.0, 4.0))
    place_kenney_group("Bathroom Trashcan", ["trashcan/StaticMeshes/trashcan"], (-385.0, 3280.0), 0.0, 115.0, 0.0, collision=True)

    # 6. Master Bedroom (NE: X: [+700, +1950], Y: [2100, 4380])
    spawn_box("Master Bed | Collider", (1320.0, 3960.0, 95.0), (350.0, 390.0, 190.0), palette["Ink"], hidden_in_game=True, mantle=True)
    place_cute_prefab("Mom King Bed", "AC_Bed_02", (1320.0, 3960.0), 0.0, 260.0, -90.0, collision=False, target_size=(370.0, 410.0, 260.0), movable=True)
    spawn_hiding_spot("Under Mom's bed", (1320.0, 3745.0, 66.0), 90.0, (24.0, 88.0, 54.0), (-125.0, 0.0, -14.0), muffled, dusty=True)

    # Bedside Nightstands + Lamps
    place_cute_prefab("Master Nightstand Left", "AC_Nightstand_02", (870.0, 4170.0), 0.0, 165.0, -90.0, collision=True)
    place_kenney_group("Master Lamp Left", ["lampRoundTable/StaticMeshes/lampRoundTable"], (870.0, 4170.0), 165.0, 95.0, -90.0, collision=False)
    place_cute_prefab("Master Nightstand Right", "AC_Nightstand_02", (1770.0, 4170.0), 0.0, 165.0, -90.0, collision=True)
    place_kenney_group("Master Lamp Right", ["lampRoundTable/StaticMeshes/lampRoundTable"], (1770.0, 4170.0), 165.0, 95.0, -90.0, collision=False)
    place_kenney_group("Master Radio", ["radio/StaticMeshes/radio"], (870.0, 4090.0), 165.0, 58.0, -90.0, collision=False)

    # Master Closet hiding spot (facing West into room)
    spawn_box("Master Closet | Collider", (1790.0, 2860.0, 165.0), (165.0, 320.0, 330.0), palette["Wood"], hidden_in_game=True, mantle=True)
    place_cute_prefab("Master Double Wardrobe", "AC_Closet_02", (1790.0, 2860.0), 0.0, 335.0, 180.0, collision=False, target_size=(330.0, 175.0, 335.0), movable=True)
    spawn_hiding_spot("Mom's closet", (1695.0, 2860.0, 91.0), 0.0, (24.0, 88.0, 76.0), (-125.0, 0.0, -39.0), muffled, dusty=False)

    # Master Bedroom lounge & reading corner
    place_cute_mesh("Master Love Seat", "Furniture/SM_Couch_11", (1040.0, 2380.0), 0.0, 270.0, 90.0, collision=True, mantle=True)
    place_cute_mesh("Master Reading Chair", "Furniture/SM_Armchair_18", (1740.0, 2290.0), 0.0, 260.0, 135.0, collision=True, mantle=True)
    place_cute_mesh("Master Coffee Table", "Furniture/SM_Coffee_Table_03", (1180.0, 2660.0), 0.0, 165.0, 90.0, collision=True, target_size=(260.0, 220.0, 165.0))
    place_kenney_group(
        "Master Bookcase",
        ["bookcaseClosedDoors/StaticMeshes/bookcaseClosedDoors_Clone_", "bookcaseClosedDoors/StaticMeshes/doorLeft", "bookcaseClosedDoors/StaticMeshes/doorRight"],
        (805.0, 2940.0),
        0.0,
        325.0,
        0.0,
        collision=True,
    )
    place_cute_mesh("Master Wall Art", "Decorations/SM_Picture_17", (1320.0, 4360.0), 390.0, 175.0, -90.0, collision=False)
    place_cute_mesh("Master Plant Corner", "Plants/SM_Plants_15", (1840.0, 3600.0), 0.0, 250.0, 180.0, collision=False)
    place_kenney_group("Master Ceiling Fan", ["ceilingFan/StaticMeshes/ceilingFan"], (1320.0, 3220.0), 580.0, 65.0, 0.0, collision=False)

    # 7. New YEETable AHouseProps across Kids Bedroom, Bathroom, and Master Bedroom
    spawn_yeet_prop("the kid's guitar", "Decorations/SM_Guitar_01", (-1080.0, 3160.0), 0.0, 140.0, -70.0)
    spawn_yeet_prop("the toy truck", "Decorations/SM_Toy_02", (-1460.0, 3260.0), 0.0, 130.0, -90.0)
    spawn_yeet_prop("the kid's console", "Decorations/SM_GameConsole_01", (-980.0, 2500.0), 0.0, 125.0, -90.0)

    spawn_yeet_prop("the bathroom stool", "Furniture/SM_Chair_17", (60.0, 2720.0), 0.0, 140.0, -90.0)
    spawn_yeet_prop("the bath toy", "Decorations/SM_Toy_03", (80.0, 3780.0), 0.0, 115.0, -90.0)

    spawn_yeet_prop("Mom's fancy lamp", "Decorations/SM_Light_05", (1460.0, 2740.0), 0.0, 135.0, -90.0)
    spawn_yeet_prop("Mom's bedroom plant", "Plants/SM_Plants_05", (1160.0, 3360.0), 0.0, 140.0, -90.0)


def update_lighting_and_cameras():
    spawn_point_light("Hallway fill", (0.0, 1740.0, 560.0), (255, 225, 190), intensity=9200.0)
    spawn_point_light("Kids room fill", (-1250.0, 3200.0, 580.0), (200, 230, 255), intensity=9200.0)
    spawn_point_light("Bathroom fill", (50.0, 3200.0, 580.0), (225, 250, 255), intensity=9200.0)
    spawn_point_light("Master room fill", (1300.0, 3200.0, 580.0), (255, 210, 185), intensity=9200.0)

    for actor in ACTORS.get_all_level_actors():
        if isinstance(actor, ue.CameraActor) and actor.actor_has_tag("GlanceCamera"):
            loc = ue.Vector(40.0, -2550.0, 2650.0)
            rot = ue.MathLibrary.find_look_at_rotation(loc, ue.Vector(40.0, 1150.0, 120.0))
            actor.set_actor_location_and_rotation(loc, rot, False, False)
            cam = actor.get_component_by_class(ue.CameraComponent)
            if cam:
                cam.set_editor_property("field_of_view", 64.0)
            ue.log("MomsComingHome: updated GlanceCamera to cover expanded 6-room house")
            break


def verify_house_expansion(world):
    spots = [a for a in ACTORS.get_all_level_actors() if isinstance(a, ue.HouseSpot)]
    props = [a for a in ACTORS.get_all_level_actors() if isinstance(a, ue.HouseProp)]

    ue.log(f"MomsComingHome: VERIFY EXPANSION spots={len(spots)} props={len(props)}")
    if len(spots) < 15:
        raise RuntimeError(f"Expected >= 15 AHouseSpot actors, got {len(spots)}")
    if len(props) < 14:
        raise RuntimeError(f"Expected >= 14 AHouseProp actors, got {len(props)}")

    for prop in props:
        orig, ext = prop.get_actor_bounds(False)
        if max(ext.x, ext.y, ext.z) > 120.0:
            raise RuntimeError(f"Prop '{prop.get_actor_label()}' exceeds max half-extent 120cm: ({ext.x:.1f},{ext.y:.1f},{ext.z:.1f})")

    for spot in spots:
        if spot.actor_has_tag(EXPANSION_TAG):
            s_loc = spot.get_actor_location()
            exit_loc = spot.get_actor_transform().transform_location(spot.get_editor_property("exit_offset"))
            ue.log(
                f"MomsComingHome: NEW_SPOT '{spot.get_editor_property('spot_name')}' "
                f"spot=({s_loc.x:.0f},{s_loc.y:.0f},{s_loc.z:.0f}) "
                f"exit=({exit_loc.x:.0f},{exit_loc.y:.0f},{exit_loc.z:.0f})"
            )


def main():
    if not LEVELS.load_level(MAP_PATH):
        raise RuntimeError(f"Could not load {MAP_PATH}")

    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from optimize_house_performance import split_trim
    split_trim(ACTORS)
    clear_previous_expansion()
    palette = build_palette()
    open_existing_back_wall(palette)
    build_north_wing_shell(palette)
    furnish_expansion(palette)
    update_lighting_and_cameras()

    from house_furniture_layout import apply as apply_furniture_layout
    from refine_house_presentation import tune_lighting
    tune_lighting(ACTORS, {actor.get_actor_label(): actor for actor in ACTORS.get_all_level_actors()})
    apply_furniture_layout(ACTORS, ASSETS)

    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    verify_house_expansion(world)

    ACTORS.set_selected_level_actors([])
    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP_PATH}")

    ue.log("MomsComingHome: expanded and saved 6-room L_House cleanly")


if __name__ == "__main__":
    main()
