"""Upgrade /Game/House/L_House from blockout shapes to stylized Cute_Furniture_Free assets."""

import math
from pathlib import Path
import sys
import unreal as ue


MAP_PATH = "/Game/House/L_House"
DECOR_TAG = "CuteFurnitureDecor"
MESH_BASE = "/Game/Cute_Furniture_Free/Static_Meshes"
ACTOR_BASE = "/Game/Cute_Furniture_Free/Actors"
PACK_FRONT_YAW = 90.0

ASSETS = ue.EditorAssetLibrary
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
STATIC_MESH_SUBSYS = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)


def load_mesh(subpath: str):
    full = f"{MESH_BASE}/{subpath}"
    mesh = ASSETS.load_asset(full)
    if not mesh:
        ue.log_warning(f"MomsComingHome: missing Cute_Furniture_Free mesh {full}")
    return mesh


def load_actor_bp_class(bp_name: str):
    full = f"{ACTOR_BASE}/{bp_name}"
    bp_class = ASSETS.load_blueprint_class(full)
    if not bp_class:
        bp_asset = ASSETS.load_asset(full)
        if bp_asset and hasattr(bp_asset, "generated_class"):
            bp_class = bp_asset.generated_class()
    if not bp_class:
        ue.log_warning(f"MomsComingHome: missing Cute_Furniture_Free actor BP {full}")
    return bp_class


def has_simple_collision(mesh) -> bool:
    if not mesh:
        return False
    try:
        if STATIC_MESH_SUBSYS and STATIC_MESH_SUBSYS.get_simple_collision_count(mesh) > 0:
            return True
    except Exception:
        pass
    try:
        body_setup = mesh.get_editor_property("body_setup")
        if body_setup:
            agg = body_setup.get_editor_property("agg_geom")
            total = (
                len(agg.get_editor_property("box_elems"))
                + len(agg.get_editor_property("sphere_elems"))
                + len(agg.get_editor_property("capsule_elems"))
                + len(agg.get_editor_property("convex_elems"))
            )
            return total > 0
    except Exception:
        pass
    return False


def ensure_simple_collision(mesh) -> bool:
    if has_simple_collision(mesh):
        return True
    if not mesh:
        return False

    ue.log(f"MomsComingHome: adding box collision to {mesh.get_name()} (subsys={STATIC_MESH_SUBSYS})")
    if STATIC_MESH_SUBSYS:
        try:
            added = STATIC_MESH_SUBSYS.add_simple_collisions(mesh, ue.ScriptCollisionShapeType.BOX)
            ue.log(f"MomsComingHome: add_simple_collisions returned {added} for {mesh.get_name()}")
            if added > 0:
                ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False)
                return True
        except Exception as exc:
            ue.log_warning(f"MomsComingHome: add_simple_collisions failed for {mesh.get_name()}: {exc}")

    # Fallback: directly populate FKBoxElem on UBodySetup in commandlet mode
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
        ue.log(f"MomsComingHome: added fallback KBoxElem to {mesh.get_name()}")
        return has_simple_collision(mesh)
    except Exception as exc:
        ue.log_warning(f"MomsComingHome: fallback KBoxElem failed for {mesh.get_name()}: {exc}")

    return has_simple_collision(mesh)


def clear_previous_decor():
    removed = 0
    for actor in list(ACTORS.get_all_level_actors()):
        if actor and actor.actor_has_tag(DECOR_TAG):
            ACTORS.destroy_actor(actor)
            removed += 1
    if removed:
        ue.log(f"MomsComingHome: cleared {removed} prior {DECOR_TAG} actors")


def hide_blockout_actors(target_labels: set[str]):
    hidden_count = 0
    for actor in ACTORS.get_all_level_actors():
        if not isinstance(actor, ue.StaticMeshActor) or actor.actor_has_tag(DECOR_TAG):
            continue
        if actor.get_actor_label() in target_labels:
            actor.set_actor_hidden_in_game(True)
            hidden_count += 1
    return hidden_count


def _spawn_decor_mesh_actor(
    label: str,
    mesh,
    loc: ue.Vector,
    rot: ue.Rotator,
    scale: ue.Vector,
    collision: bool,
    movable: bool = False,
):
    if collision:
        ensure_simple_collision(mesh)
    actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, loc, rot)
    if not actor:
        raise RuntimeError(f"Could not spawn {label}")
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [DECOR_TAG])
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh)
    comp.set_editor_property("override_materials", [])
    comp.set_editor_property(
        "mobility",
        ue.ComponentMobility.MOVABLE if movable else ue.ComponentMobility.STATIC,
    )
    actor.set_actor_enable_collision(collision)
    comp.set_collision_profile_name("BlockAll" if collision else "NoCollision")
    comp.set_collision_enabled(
        ue.CollisionEnabled.QUERY_AND_PHYSICS if collision else ue.CollisionEnabled.NO_COLLISION
    )
    actor.set_actor_scale3d(scale)
    return actor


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


def place_decor(
    label: str,
    mesh_subpath: str,
    target_xy: tuple[float, float],
    floor_z: float,
    target_height: float,
    desired_front_yaw: float,
    collision: bool = False,
    target_size: tuple[float, float, float] | None = None,
    movable: bool = False,
):
    mesh = load_mesh(mesh_subpath)
    if not mesh:
        return None

    bounds = mesh.get_bounding_box()
    loc, rot, scale = _compute_placement_transform(
        (bounds.min.x, bounds.min.y, bounds.min.z),
        (bounds.max.x, bounds.max.y, bounds.max.z),
        target_xy,
        floor_z,
        target_height,
        desired_front_yaw,
        target_size=target_size,
    )
    return _spawn_decor_mesh_actor(label, mesh, loc, rot, scale, collision, movable=movable)


def place_prefab_decor(
    label: str,
    actor_bp_name: str,
    target_xy: tuple[float, float],
    floor_z: float,
    target_height: float,
    desired_front_yaw: float,
    collision: bool = False,
    target_size: tuple[float, float, float] | None = None,
    movable: bool = False,
):
    bp_class = load_actor_bp_class(actor_bp_name)
    if not bp_class:
        return None

    temp = ACTORS.spawn_actor_from_class(bp_class, ue.Vector(0.0, 0.0, 0.0), ue.Rotator(0.0, 0.0, 0.0))
    if not temp:
        raise RuntimeError(f"Could not spawn temp prefab {actor_bp_name} for {label}")

    try:
        mesh_comps = [
            c
            for c in temp.get_components_by_class(ue.StaticMeshComponent)
            if c.get_editor_property("static_mesh")
        ]
        if not mesh_comps:
            raise RuntimeError(f"Prefab {actor_bp_name} has no StaticMeshComponents with static_mesh")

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
            spawned_part = _spawn_decor_mesh_actor(
                part_label,
                sm,
                part_xf.translation,
                part_xf.rotation.rotator(),
                part_xf.scale3d,
                collision,
                movable=movable,
            )
            if idx == 0:
                main_actor = spawned_part
        return main_actor
    finally:
        ACTORS.destroy_actor(temp)


def upgrade_props():
    prop_map = {
        "the yellow lamp": ("Decorations/SM_Light_05", "the yellow lamp", 120.0),
        "the kitchen stool": ("Furniture/SM_Chair_17", "the kitchen stool", 145.0),
        "the cereal tin": ("Plants/SM_Plants_05", "Mom's favorite plant", 140.0),
        "Mom's favorite plant": ("Plants/SM_Plants_05", "Mom's favorite plant", 140.0),
        "the red toy": ("Decorations/SM_Toy_02", "the red toy", 140.0),
        "the floor lamp": ("Decorations/SM_Guitar_01", "the guitar", 175.0),
        "the guitar": ("Decorations/SM_Guitar_01", "the guitar", 175.0),
        "the green footstool": ("Decorations/SM_Toy_03", "the cute toy", 115.0),
        "the cute toy": ("Decorations/SM_Toy_03", "the cute toy", 115.0),
        "the blue tin": ("Decorations/SM_GameConsole_01", "the game console", 135.0),
        "the game console": ("Decorations/SM_GameConsole_01", "the game console", 135.0),
    }

    prop_class = ue.load_class(None, "/Script/MomsSlipper.HouseProp")
    if not prop_class:
        raise RuntimeError("Could not load /Script/MomsSlipper.HouseProp")

    upgraded = 0
    for actor in ACTORS.get_all_level_actors():
        if not isinstance(actor, ue.HouseProp):
            continue
        current_name = str(actor.get_editor_property("prop_name"))
        if current_name not in prop_map:
            continue
        mesh_subpath, new_prop_name, target_max_dim = prop_map[current_name]
        mesh = load_mesh(mesh_subpath)
        if not ensure_simple_collision(mesh):
            ue.log_warning(f"MomsComingHome: skipping prop '{current_name}' ({mesh_subpath}) - no simple collision")
            continue

        comp = actor.get_editor_property("mesh")
        bounds = mesh.get_bounding_box()
        max_dim = max(
            1.0,
            bounds.max.x - bounds.min.x,
            bounds.max.y - bounds.min.y,
            bounds.max.z - bounds.min.z,
        )
        scale = target_max_dim / max_dim

        comp.set_static_mesh(mesh)
        comp.set_editor_property("override_materials", [])
        actor.set_actor_scale3d(ue.Vector(scale, scale, scale))
        actor.set_actor_rotation(ue.Rotator(yaw=-90.0 - PACK_FRONT_YAW), False)

        # Keep prop slightly above surface (z=2 or tabletop z=263) so visibility traces never clip the floor
        loc = actor.get_actor_location()
        base_z = 263.0 if loc.z > 200.0 else 2.0
        loc.z = base_z - bounds.min.z * scale
        actor.set_actor_location(loc, False, False)
        actor.set_editor_property("prop_name", new_prop_name)
        upgraded += 1

    return upgraded


def verify_layout():
    actors_by_label = {a.get_actor_label(): a for a in ACTORS.get_all_level_actors() if a}
    for check_label in ("Cute Couch", "Cute Coffee Table", "Cute Fridge"):
        actor = actors_by_label.get(check_label)
        if actor:
            orig, ext = actor.get_actor_bounds(False)
            ue.log(
                f"MomsComingHome: VERIFY {check_label} bnd=({orig.x:.1f},{orig.y:.1f},{orig.z:.1f}) "
                f"ext=({ext.x:.1f},{ext.y:.1f},{ext.z:.1f})"
            )

    couch = actors_by_label.get("Cute Couch")
    if couch:
        _, couch_ext = couch.get_actor_bounds(False)
        if couch_ext.x <= couch_ext.y:
            raise RuntimeError(f"Cute Couch orientation check failed: ext.x ({couch_ext.x:.1f}) <= ext.y ({couch_ext.y:.1f})")

    for actor in ACTORS.get_all_level_actors():
        if isinstance(actor, ue.HouseProp):
            orig, ext = actor.get_actor_bounds(False)
            prop_name = actor.get_editor_property("prop_name")
            ue.log(
                f"MomsComingHome: VERIFY PROP '{actor.get_actor_label()}' ({prop_name}) "
                f"bnd=({orig.x:.1f},{orig.y:.1f},{orig.z:.1f}) ext=({ext.x:.1f},{ext.y:.1f},{ext.z:.1f})"
            )
            if max(ext.x, ext.y, ext.z) > 120.0:
                raise RuntimeError(
                    f"HouseProp '{actor.get_actor_label()}' ({prop_name}) half-extent exceeds 120.0 cm: "
                    f"({ext.x:.1f}, {ext.y:.1f}, {ext.z:.1f})"
                )


def main():
    if not LEVELS.load_level(MAP_PATH):
        raise RuntimeError(f"Could not load {MAP_PATH}")

    ue.log(f"MomsComingHome: using Cute_Furniture_Free PACK_FRONT_YAW={PACK_FRONT_YAW:.1f}")

    clear_previous_decor()

    # Hide replaced blocky static meshes while preserving their collision & MantleSurface tags
    replaced_labels = {
        "Couch | frame",
        "Couch | apron",
        "Couch | cushion",
        "Couch | back",
        "Couch | arm",
        "Coffee table | top",
        "Coffee table | leg",
        "Fridge",
        "Fridge | door",
        "Fridge | handle",
        "Toy chest",
        "Cabinet",
        "Kitchen counter",
        "Kitchen counter | top",
    }
    hidden_count = hide_blockout_actors(replaced_labels)

    spawned = []

    def add_single(*args, **kwargs):
        a = place_decor(*args, **kwargs)
        if a:
            spawned.append(a)
        return a

    def add_prefab(*args, **kwargs):
        a = place_prefab_decor(*args, **kwargs)
        if a:
            spawned.append(a)
        return a

    # 1. Dress major existing blockout furniture (NoCollision overlays over preserved colliders)
    add_single(
        "Cute Couch",
        "Furniture/SM_Couch_08",
        (-1130.0, 957.0),
        0.0,
        350.0,
        -90.0,
        collision=False,
        target_size=(780.0, 310.0, 350.0),
        movable=True,
    )
    add_single(
        "Cute Coffee Table",
        "Furniture/SM_Coffee_Table_03",
        (-1030.0, 36.0),
        0.0,
        262.0,
        -90.0,
        collision=False,
        target_size=(630.0, 304.0, 262.0),
    )
    add_prefab(
        "Cute Fridge",
        "AC_Fridge_01",
        (1500.0, 1060.0),
        0.0,
        444.0,
        -90.0,
        collision=False,
        target_size=(345.0, 310.0, 444.0),
        movable=True,
    )
    add_prefab(
        "Cute Toy Chest",
        "AC_Nightstand_02",
        (-1670.0, 30.0),
        0.0,
        186.0,
        -90.0,
        collision=False,
        target_size=(265.0, 250.0, 186.0),
        movable=True,
    )
    add_prefab(
        "Cute Kitchen Cabinet",
        "AC_Closet_01",
        (1640.0, 190.0),
        0.0,
        252.0,
        -90.0,
        collision=False,
        target_size=(273.0, 330.0, 252.0),
        movable=True,
    )
    add_prefab(
        "Cute Kitchen Counter Left",
        "AC_Kitchen_D_01",
        (1090.0, 360.0),
        0.0,
        445.0,
        -90.0,
        collision=False,
        target_size=(380.0, 396.0, 445.0),
    )
    add_prefab(
        "Cute Kitchen Counter Right",
        "AC_Kitchen_D_08",
        (1470.0, 360.0),
        0.0,
        445.0,
        -90.0,
        collision=False,
        target_size=(380.0, 396.0, 445.0),
    )

    # 2. Kitchen countertop props (The Un-Thawed Chicken Station)
    add_prefab("Cute Microwave", "AC_Microwave_01", (1500.0, 400.0), 450.0, 135.0, -90.0, collision=False)
    add_single("Cute Cutting Board", "Kitchen/SM_Cutting_board_02", (1070.0, 360.0), 448.0, 10.0, -90.0, collision=False)
    add_single("Cute Utensils", "Kitchen/SM_Utensils_01", (1175.0, 390.0), 448.0, 35.0, -90.0, collision=False)

    # 3. Coffee table clutter (leaving (-1030, 36) open for the Home Screen snacking kid)
    add_single("Cute Console", "Decorations/SM_GameConsole_01", (-1210.0, 40.0), 262.0, 28.0, -90.0, collision=False)
    add_single("Cute Books", "Decorations/SM_Book_03", (-840.0, 30.0), 262.0, 45.0, -60.0, collision=False)

    # 4. Living room corners & gaming setup
    add_single("Cute Armchair", "Furniture/SM_Armchair_02", (-420.0, 920.0), 0.0, 260.0, -135.0, collision=True)
    add_single("Cute Exercise Bike", "Decorations/SM_ExerciseBike_01", (-1720.0, 1210.0), 0.0, 280.0, -45.0, collision=True)
    add_single("Cute Desk", "Furniture/SM_Work_Table_06", (-1780.0, -400.0), 0.0, 220.0, 0.0, collision=True)
    add_single("Cute PC", "Decorations/SM_Computer_01", (-1790.0, -400.0), 220.0, 145.0, 0.0, collision=False)
    add_single("Cute Keyboard", "Decorations/SM_Keyboard_01", (-1710.0, -400.0), 220.0, 15.0, 0.0, collision=False)
    add_single("Cute Mouse", "Decorations/SM_Mouse_01", (-1710.0, -320.0), 220.0, 14.0, 0.0, collision=False)
    add_single("Cute Gaming Chair", "Furniture/SM_Chair_PC_04", (-1570.0, -400.0), 0.0, 230.0, 180.0, collision=False)

    # 5. Kitchen dining corner (east side, clear of open lanes)
    add_single("Cute Dining Table", "Furniture/SM_Kitchen_Table_09", (1680.0, -680.0), 0.0, 210.0, -90.0, collision=True)
    add_single("Cute Dining Chair South", "Furniture/SM_Chair_17", (1680.0, -860.0), 0.0, 210.0, 90.0, collision=False)
    add_single("Cute Dining Chair North", "Furniture/SM_Chair_17", (1680.0, -500.0), 0.0, 210.0, -90.0, collision=False)

    # 6. Wall art & grandfather clock (visible in Home Screen camera, clear of north hallway archways)
    add_single("Cute Painting Living Left", "Decorations/SM_Picture_08", (-1130.0, 1415.0), 380.0, 180.0, -90.0, collision=False)
    add_single("Cute Painting Living Right", "Decorations/SM_Picture_17", (-740.0, 1415.0), 390.0, 165.0, -90.0, collision=False)
    add_single("Cute Grandfather Clock", "Decorations/SM_Clock_03", (-620.0, 1340.0), 0.0, 330.0, -90.0, collision=False)
    add_single("Cute Painting Kitchen", "Decorations/SM_Picture_21", (1180.0, 1415.0), 385.0, 170.0, -90.0, collision=False)

    # 7. Potted plants in corners
    add_single("Cute Plant NW", "Plants/SM_Plants_15", (-1830.0, 1340.0), 0.0, 260.0, -45.0, collision=False)
    add_single("Cute Plant Divider", "Plants/SM_Plants_19", (185.0, 1340.0), 0.0, 240.0, -110.0, collision=False)
    add_single("Cute Plant NE", "Plants/SM_Plants_05", (1840.0, 1340.0), 0.0, 210.0, -135.0, collision=False)
    add_single("Cute Plant SE", "Plants/SM_Plants_15", (1840.0, -1280.0), 0.0, 250.0, 135.0, collision=False)

    upgraded_props = upgrade_props()
    verify_layout()
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from house_furniture_layout import apply as apply_furniture_layout
    apply_furniture_layout(ACTORS, ASSETS)

    ACTORS.set_selected_level_actors([])
    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP_PATH}")

    ue.log(
        f"MomsComingHome: upgraded and saved L_House "
        f"(hidden_blockout={hidden_count}, decor_groups={len(spawned)}, props_upgraded={upgraded_props})"
    )


if __name__ == "__main__":
    main()
