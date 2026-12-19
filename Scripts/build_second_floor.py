"""Build the second floor of /Game/House/L_House.

Adds a west stair hall with a U-shaped switchback staircase, an upstairs gallery that overlooks the
living room and kitchen, and three rooms above the north wing: the Playroom, the Upstairs Bathroom and
Mom's Master Suite. Everything this script places is tagged `SecondFloor` and is rebuilt from scratch
on every run.

Run after expand_house_map.py, house_furniture_layout.py and refine_house_presentation.py:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/build_second_floor.py

Lighting: upstairs geometry and lights use lighting channel 1, and the ground floor stays on channel 0.
Neither floor's unshadowed fill lights can bleed through the slab. Characters, props and slippers
receive both channels (set in C++).
"""

import math
from pathlib import Path
import sys

import unreal as ue

MAP = "/Game/House/L_House"
TAG = "SecondFloor"
FOLDER = "Second Floor"

# Heights. The house uses ~1.9x real-world scale: the kid is ~207 uu tall and Mom ~338 uu.
FLOOR = 700.0          # Upstairs walking surface.
SLAB_BOTTOM = 650.0    # Ground-floor ceiling, flush with the tops of the north-wing walls.
WALL_TOP = 1350.0      # Upstairs walls are 650 tall, the same as downstairs.
DOOR_H = 430.0
WALL_T = 100.0

# Footprint above the north wing (outer faces).
HOUSE_W, HOUSE_E = -2040.0, 2050.0
UP_S, UP_N = 1430.0, 4480.0

# West stair hall annex (outer faces).
HALL_W, HALL_E = -3340.0, -2040.0
HALL_S, HALL_N = 1430.0, 2450.0
FOYER_W = -2340.0                     # Foyer: X [FOYER_W, HALL_E], full depth.
FLIGHT_W = -2890.0                    # Flights run between FLIGHT_W and FOYER_W (550).
FLIGHT_B = (1530.0, 1880.0)           # Upper flight, rises east to the top landing.
SPINE = (1880.0, 2000.0)              # Central stair wall.
FLIGHT_A = (2000.0, 2350.0)           # Lower flight, rises west from the foyer.
MID_LANDING_Z = 350.0
RISERS = 8

ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
CUTE = "/Game/Cute_Furniture_Free/Static_Meshes"
CUTE_ACTORS = "/Game/Cute_Furniture_Free/Actors"
KENNEY = "/Game/KenneyFurniture"
SURFACES = "/Game/House/Materials/Surfaces"
PACK_FRONT_YAW = 90.0

CHANNELS_UP = (False, True, False)
CHANNELS_DOWN = (True, False, False)
CHANNELS_HALL = (False, False, True)
CHANNELS_ALL = (True, True, True)


def load(path):
    asset = ASSETS.load_asset(path)
    if not asset:
        raise RuntimeError(f"Second floor: missing asset {path}")
    return asset


CUBE = load("/Engine/BasicShapes/Cube")
CYLINDER = load("/Engine/BasicShapes/Cylinder")
SPHERE = load("/Engine/BasicShapes/Sphere")


# ---------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------

def finish(name, parent_name, tint, pattern=0.0):
    """Material instance of one of refine_house_presentation's procedural parents."""
    path = f"{SURFACES}/{name}"
    instance = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if not instance:
        instance = TOOLS.create_asset(name, SURFACES, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    edit = ue.MaterialEditingLibrary
    edit.set_material_instance_parent(instance, load(f"{SURFACES}/{parent_name}"))
    edit.set_material_instance_vector_parameter_value(instance, "Tint", ue.LinearColor(*tint, 1.0))
    edit.set_material_instance_scalar_parameter_value(instance, "Pattern", pattern)
    edit.update_material_instance(instance)
    ASSETS.save_loaded_asset(instance, only_if_is_dirty=False)
    return instance


def window_glass():
    """Clear glass, so the afternoon sun reaches the upstairs rooms through the windows."""
    path = "/Game/House/Materials/M_WindowGlass"
    if ASSETS.does_asset_exist(path):
        return load(path)
    material = TOOLS.create_asset("M_WindowGlass", "/Game/House/Materials", ue.Material, ue.MaterialFactoryNew())
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("translucency_lighting_mode", ue.TranslucencyLightingMode.TLM_SURFACE)
    edit = ue.MaterialEditingLibrary
    color = edit.create_material_expression(material, ue.MaterialExpressionConstant3Vector, -320, -80)
    color.set_editor_property("constant", ue.LinearColor(0.62, 0.80, 0.92, 1.0))
    edit.connect_material_property(color, "", ue.MaterialProperty.MP_BASE_COLOR)
    for value, prop, y in ((0.16, ue.MaterialProperty.MP_OPACITY, 60), (0.04, ue.MaterialProperty.MP_ROUGHNESS, 160),
                           (0.9, ue.MaterialProperty.MP_SPECULAR, 260)):
        scalar = edit.create_material_expression(material, ue.MaterialExpressionConstant, -320, y)
        scalar.set_editor_property("r", value)
        edit.connect_material_property(scalar, "", prop)
    edit.recompile_material(material)
    ASSETS.save_loaded_asset(material, only_if_is_dirty=False)
    return material


def build_palette():
    m = lambda name: load(f"/Game/House/Materials/{name}")
    s = lambda name: load(f"{SURFACES}/{name}")
    return {
        "plaster": s("MI_WarmPlaster"),
        "hall": s("MI_SageWallpaper"),
        "kids": s("MI_BlueWallpaper"),
        "master": s("MI_RoseWallpaper"),
        "bathwall": s("MI_BathWallTile"),
        "oak": s("MI_HoneyOak"),
        "lightoak": s("MI_LightOak"),
        "walnut": s("MI_WalnutBoards"),
        "bathfloor": s("MI_BathCeramic"),
        "rug": s("MI_LivingWovenRug"),
        "mat": s("MI_KitchenWovenMat"),
        "trim": m("M_Trim"),
        "ink": m("M_Ink"),
        "mint": m("M_Mint"),
        "yellow": m("M_Yellow"),
        "red": m("M_Rug"),
        "wood": m("M_Wood"),
        "glass": window_glass(),
        "duvet": finish("MI_DuvetLinen", "M_HouseTextile", (0.62, 0.55, 0.50), 0.55),
        "sheet": finish("MI_SheetCotton", "M_HouseTextile", (0.78, 0.76, 0.72), 0.25),
        "plush": finish("MI_PlushRug", "M_HouseTextile", (0.42, 0.30, 0.36), 1.0),
        "playrug": finish("MI_PlayroomRug", "M_HouseTextile", (0.16, 0.34, 0.44), 1.2),
        "runner": finish("MI_HallRunner", "M_HouseTextile", (0.33, 0.12, 0.10), 1.1),
        "towel": finish("MI_TowelTerry", "M_HouseTextile", (0.70, 0.78, 0.80), 0.7),
        "curtain": finish("MI_ShowerCurtain", "M_HouseTextile", (0.66, 0.84, 0.86), 0.35),
        "drape": finish("MI_RoseDrape", "M_HouseTextile", (0.50, 0.26, 0.30), 0.6),
        "wicker": finish("MI_HamperWicker", "M_HouseTextile", (0.46, 0.33, 0.18), 1.4),
        "beanbag": finish("MI_BeanbagVinyl", "M_HouseTextile", (0.75, 0.42, 0.08), 0.3),
    }


# ---------------------------------------------------------------------------
# Placement helpers
# ---------------------------------------------------------------------------

def lighting_channels(channels):
    lighting = ue.LightingChannels()
    for index, enabled in enumerate(channels):
        lighting.set_editor_property(f"channel{index}", enabled)
    return lighting


def set_channels(component, channels):
    component.set_editor_property("lighting_channels", lighting_channels(channels))


def tag_actor(actor, label, extra=()):
    actor.set_actor_label(label)
    actor.set_folder_path(FOLDER)
    actor.tags = [ue.Name(TAG), *(ue.Name(t) for t in extra)]


def apply_collision(actor, component, mode):
    """mode: block, none, pawn (invisible player blocker) or ramp (walkable, ignores camera)."""
    if mode == "none":
        component.set_collision_profile_name("NoCollision")
        actor.set_actor_enable_collision(False)
        component.set_editor_property("generate_overlap_events", False)
        return
    actor.set_actor_enable_collision(True)
    if mode == "block":
        component.set_collision_profile_name("BlockAll")
        return
    component.set_collision_profile_name("Custom")
    component.set_collision_enabled(ue.CollisionEnabled.QUERY_AND_PHYSICS)
    component.set_collision_object_type(ue.CollisionChannel.ECC_WORLD_STATIC)
    component.set_collision_response_to_all_channels(ue.CollisionResponseType.ECR_BLOCK)
    component.set_collision_response_to_channel(ue.CollisionChannel.ECC_CAMERA, ue.CollisionResponseType.ECR_IGNORE)
    component.set_collision_response_to_channel(ue.CollisionChannel.ECC_VISIBILITY, ue.CollisionResponseType.ECR_IGNORE)
    if mode == "pawn":
        component.set_collision_response_to_all_channels(ue.CollisionResponseType.ECR_IGNORE)
        component.set_collision_response_to_channel(ue.CollisionChannel.ECC_PAWN, ue.CollisionResponseType.ECR_BLOCK)
    component.set_editor_property("generate_overlap_events", False)


def box(label, center, size, material=None, *, collision="none", mantle=False, channels=CHANNELS_UP,
        shadow=True, mesh=CUBE, rotation=None, hidden=False, movable=False, cull=0.0):
    actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, ue.Vector(*center), rotation or ue.Rotator())
    if not actor:
        raise RuntimeError(f"Could not place {label}")
    tag_actor(actor, label, ("MantleSurface",) if mantle else ())
    component = actor.static_mesh_component
    component.set_mobility(ue.ComponentMobility.MOVABLE if movable else ue.ComponentMobility.STATIC)
    component.set_static_mesh(mesh)
    if material:
        component.set_material(0, material)
    actor.set_actor_scale3d(ue.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    apply_collision(actor, component, collision)
    set_channels(component, channels)
    component.set_cast_shadow(shadow and not hidden)
    if cull > 0.0:
        component.set_editor_property("ld_max_draw_distance", cull)
    if hidden:
        actor.set_actor_hidden_in_game(True)
        component.set_visibility(False)
    return actor


def span(label, x0, x1, y0, y1, z0, z1, material, **kwargs):
    return box(label, ((x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5),
               (abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)), material, **kwargs)


def blocker(label, x0, x1, y0, y1, z0, z1):
    """Invisible wall that stops players only; cameras, slippers and thrown props pass."""
    return span(label, x0, x1, y0, y1, z0, z1, None, collision="pawn", hidden=True, channels=CHANNELS_ALL)


def placement(bounds_min, bounds_max, xy, floor, height, yaw, size=None):
    raw = [max(1.0, bounds_max[i] - bounds_min[i]) for i in range(3)]
    if size:
        sx, sy, sz = size[0] / raw[0], size[1] / raw[1], size[2] / raw[2]
    else:
        sx = sy = sz = height / raw[2]
    cx = 0.5 * (bounds_min[0] + bounds_max[0]) * sx
    cy = 0.5 * (bounds_min[1] + bounds_max[1]) * sy
    actual_yaw = yaw - PACK_FRONT_YAW
    c, s = math.cos(math.radians(actual_yaw)), math.sin(math.radians(actual_yaw))
    location = ue.Vector(xy[0] - (cx * c - cy * s), xy[1] - (cx * s + cy * c), floor - bounds_min[2] * sz)
    return location, ue.Rotator(yaw=actual_yaw), ue.Vector(sx, sy, sz)


def mesh_bounds(meshes):
    lo = [float("inf")] * 3
    hi = [float("-inf")] * 3
    for mesh in meshes:
        b = mesh.get_bounding_box()
        for i, key in enumerate("xyz"):
            lo[i] = min(lo[i], getattr(b.min, key))
            hi[i] = max(hi[i], getattr(b.max, key))
    return lo, hi


def ensure_collision(mesh):
    """Gives a pack mesh a bounding box collider if it has none (shared with expand_house_map.py)."""
    if str(Path(__file__).resolve().parent) not in sys.path:
        sys.path.insert(0, str(Path(__file__).resolve().parent))
    from expand_house_map import ensure_simple_collision
    if not ensure_simple_collision(mesh):
        raise RuntimeError(f"Second floor: {mesh.get_name()} has no collision")


def furniture(label, mesh_paths, xy, height, yaw, *, floor=FLOOR, size=None, collision="none", mantle=False,
              movable=False, shadow=True, cull=0.0, channels=CHANNELS_UP):
    """Places a pack mesh (or a multi-part Kenney group) by its bounds, front facing `yaw`."""
    meshes = [load(path) for path in mesh_paths]
    lo, hi = mesh_bounds(meshes)
    location, rotation, scale = placement(lo, hi, xy, floor, height, yaw, size)
    main = None
    for index, mesh in enumerate(meshes):
        if collision == "block" and index == 0:
            ensure_collision(mesh)
        actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, location, rotation)
        tag_actor(actor, label if index == 0 else f"{label} | Part {index}",
                  ("MantleSurface",) if mantle and index == 0 else ())
        component = actor.static_mesh_component
        component.set_mobility(ue.ComponentMobility.MOVABLE if movable else ue.ComponentMobility.STATIC)
        component.set_static_mesh(mesh)
        component.set_editor_property("override_materials", [])
        actor.set_actor_scale3d(scale)
        apply_collision(actor, component, collision if index == 0 else "none")
        set_channels(component, channels)
        component.set_cast_shadow(shadow)
        if cull > 0.0:
            component.set_editor_property("ld_max_draw_distance", cull)
        main = main or actor
    return main


def cute(label, sub, xy, height, yaw, **kwargs):
    return furniture(label, [f"{CUTE}/{sub}"], xy, height, yaw, **kwargs)


def kenney(label, name, parts, xy, height, yaw, **kwargs):
    return furniture(label, [f"{KENNEY}/{name}/StaticMeshes/{part}" for part in parts], xy, height, yaw, **kwargs)


def prefab(label, blueprint, xy, height, yaw, *, size=None, movable=False, collision="none"):
    """Flattens a Cute Furniture actor prefab into static mesh actors."""
    cls = ASSETS.load_blueprint_class(f"{CUTE_ACTORS}/{blueprint}")
    temp = ACTORS.spawn_actor_from_class(cls, ue.Vector(), ue.Rotator())
    try:
        comps = [c for c in temp.get_components_by_class(ue.StaticMeshComponent) if c.static_mesh]
        lo = [float("inf")] * 3
        hi = [float("-inf")] * 3
        for comp in comps:
            b = comp.static_mesh.get_bounding_box()
            xf = comp.get_world_transform()
            for bx in (b.min.x, b.max.x):
                for by in (b.min.y, b.max.y):
                    for bz in (b.min.z, b.max.z):
                        p = xf.transform_location(ue.Vector(bx, by, bz))
                        for i, key in enumerate("xyz"):
                            lo[i] = min(lo[i], getattr(p, key))
                            hi[i] = max(hi[i], getattr(p, key))
        location, rotation, scale = placement(lo, hi, xy, FLOOR, height, yaw, size)
        temp.set_actor_location(location, False, False)
        temp.set_actor_rotation(rotation, False)
        temp.set_actor_scale3d(scale)
        main = None
        for index, comp in enumerate(comps):
            xf = comp.get_world_transform()
            actor = ACTORS.spawn_actor_from_class(ue.StaticMeshActor, xf.translation, xf.rotation.rotator())
            tag_actor(actor, label if index == 0 else f"{label} | Part {index}")
            component = actor.static_mesh_component
            component.set_mobility(ue.ComponentMobility.MOVABLE if movable else ue.ComponentMobility.STATIC)
            component.set_static_mesh(comp.static_mesh)
            for slot, material in enumerate(comp.get_materials()):
                component.set_material(slot, material)
            actor.set_actor_scale3d(xf.scale3d)
            apply_collision(actor, component, collision if index == 0 else "none")
            set_channels(component, CHANNELS_UP)
            main = main or actor
        return main
    finally:
        ACTORS.destroy_actor(temp)


def hiding_spot(name, location, yaw, extent, exit_offset, archetype, voice=None, dusty=False):
    actor = ACTORS.spawn_actor_from_class(ue.HouseSpot, ue.Vector(*location), ue.Rotator(yaw=yaw))
    tag_actor(actor, name)
    actor.set_editor_property("spot_name", name)
    actor.set_editor_property("archetype", archetype)
    actor.set_editor_property("dusty", dusty)
    actor.set_editor_property("voice", voice or ue.HouseVoice.MUFFLED)
    actor.set_editor_property("exit_offset", ue.Vector(*exit_offset))
    actor.get_editor_property("hit_box").set_editor_property("box_extent", ue.Vector(*extent))
    return actor


def throwable_mesh(source_path):
    source = load(source_path)
    path = f"/Game/House/Furniture/Throwables/{source.get_name()}_Throwable"
    if ASSETS.does_asset_exist(path):
        return load(path)
    mesh = ASSETS.duplicate_asset(source.get_path_name(), path)
    ensure_collision(mesh)
    mesh.get_editor_property("body_setup").set_editor_property(
        "collision_trace_flag", ue.CollisionTraceFlag.CTF_USE_SIMPLE_AND_COMPLEX)
    ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False)
    return mesh


def yeet_prop(name, mesh, xy, size, material=None, *, floor=FLOOR, yaw=0.0, small=True):
    """A HouseProp the kids can YEET with Q. `size` is the world bounding size."""
    b = mesh.get_bounding_box()
    raw = [max(1.0, getattr(b.max, k) - getattr(b.min, k)) for k in "xyz"]
    scale = ue.Vector(size[0] / raw[0], size[1] / raw[1], size[2] / raw[2])
    location = ue.Vector(xy[0], xy[1], floor + 1.0 - b.min.z * scale.z)
    actor = ACTORS.spawn_actor_from_class(ue.HouseProp, location, ue.Rotator(yaw=yaw))
    tag_actor(actor, name, ("SmallThrowable",) if small else ())
    actor.set_editor_property("prop_name", name)
    component = actor.get_editor_property("mesh")
    component.set_static_mesh(mesh)
    if material:
        component.set_material(0, material)
    actor.set_actor_scale3d(scale)
    return actor


def point_light(label, location, lumens, radius, kelvin, channels=CHANNELS_UP, source_radius=8.0):
    light = ACTORS.spawn_actor_from_class(ue.PointLight, ue.Vector(*location), ue.Rotator())
    tag_actor(light, label)
    comp = light.get_component_by_class(ue.PointLightComponent)
    comp.set_mobility(ue.ComponentMobility.MOVABLE)
    comp.set_editor_property("intensity_units", ue.LightUnits.LUMENS)
    comp.set_intensity(lumens)
    comp.set_attenuation_radius(radius)
    comp.set_editor_property("use_temperature", True)
    comp.set_temperature(kelvin)
    comp.set_editor_property("cast_shadows", False)
    comp.set_editor_property("source_radius", source_radius)
    comp.set_editor_property("indirect_lighting_intensity", 1.1)
    comp.set_editor_property("max_draw_distance", 4200.0)
    comp.set_editor_property("lighting_channels", lighting_channels(channels))
    return light


# ---------------------------------------------------------------------------
# Walls with openings
# ---------------------------------------------------------------------------

def wall(label, axis, fixed, start, end, material, openings=(), *, z0=FLOOR, z1=WALL_TOP, thick=WALL_T,
         trim=None, baseboard_faces=(-1, 1), channels=CHANNELS_UP):
    """A wall along X (axis='x', fixed=Y center) or Y (axis='y', fixed=X center).

    openings: (a, b, bottom, top) in absolute coordinates along the wall and in Z.
    """
    openings = sorted(openings)

    def piece(name, a, b, bottom, top, mat, **kwargs):
        if b - a < 0.5 or top - bottom < 0.5:
            return
        if axis == "x":
            span(name, a, b, fixed - thick / 2, fixed + thick / 2, bottom, top, mat, channels=channels, **kwargs)
        else:
            span(name, fixed - thick / 2, fixed + thick / 2, a, b, bottom, top, mat, channels=channels, **kwargs)

    cursor = start
    solid = []
    for a, b, bottom, top in openings:
        piece(f"{label} | Pier", cursor, a, z0, z1, material, collision="block")
        solid.append((cursor, a))
        piece(f"{label} | Below opening", a, b, z0, bottom, material, collision="block")
        piece(f"{label} | Above opening", a, b, top, z1, material, collision="block")
        if trim:
            casing(label, axis, fixed, a, b, bottom, top, trim, thick, channels)
        cursor = b
    piece(f"{label} | Pier", cursor, end, z0, z1, material, collision="block")
    solid.append((cursor, end))
    if trim:
        for a, b in solid:
            if b - a < 1.0:
                continue
            for face in baseboard_faces:
                offset = fixed + face * (thick / 2 + 4)
                if axis == "x":
                    span(f"{label} | Baseboard", a, b, offset - 4, offset + 4, z0, z0 + 34, trim,
                         channels=channels, shadow=False, cull=5000.0)
                else:
                    span(f"{label} | Baseboard", offset - 4, offset + 4, a, b, z0, z0 + 34, trim,
                         channels=channels, shadow=False, cull=5000.0)


def casing(label, axis, fixed, a, b, bottom, top, trim, thick, channels):
    depth = thick + 16
    is_door = bottom <= FLOOR + 1 or bottom <= 1
    if axis == "x":
        span(f"{label} | Casing left", a, a + 14, fixed - depth / 2, fixed + depth / 2, bottom, top, trim,
             channels=channels, shadow=False)
        span(f"{label} | Casing right", b - 14, b, fixed - depth / 2, fixed + depth / 2, bottom, top, trim,
             channels=channels, shadow=False)
        span(f"{label} | Casing head", a - 8, b + 8, fixed - depth / 2, fixed + depth / 2, top, top + 18, trim,
             channels=channels, shadow=False)
        if not is_door:
            span(f"{label} | Sill", a - 12, b + 12, fixed - depth / 2 - 10, fixed + depth / 2 + 10, bottom - 12,
                 bottom, trim, channels=channels, shadow=False)
    else:
        span(f"{label} | Casing south", fixed - depth / 2, fixed + depth / 2, a, a + 14, bottom, top, trim,
             channels=channels, shadow=False)
        span(f"{label} | Casing north", fixed - depth / 2, fixed + depth / 2, b - 14, b, bottom, top, trim,
             channels=channels, shadow=False)
        span(f"{label} | Casing head", fixed - depth / 2, fixed + depth / 2, a - 8, b + 8, top, top + 18, trim,
             channels=channels, shadow=False)
        if not is_door:
            span(f"{label} | Sill", fixed - depth / 2 - 10, fixed + depth / 2 + 10, a - 12, b + 12, bottom - 12,
                 bottom, trim, channels=channels, shadow=False)


def window(label, axis, fixed, a, b, bottom, top, p, channels=CHANNELS_UP):
    """Glass pane plus mullion and sash for an opening made by wall()."""
    mid = (a + b) * 0.5
    if axis == "x":
        span(f"{label} | Glass", a, b, fixed - 3, fixed + 3, bottom, top, p["glass"], collision="block",
             channels=channels, shadow=False)
        span(f"{label} | Mullion", mid - 5, mid + 5, fixed - 7, fixed + 7, bottom, top, p["wood"], channels=channels)
        span(f"{label} | Sash", a, b, fixed - 7, fixed + 7, (bottom + top) * 0.5 - 5, (bottom + top) * 0.5 + 5,
             p["wood"], channels=channels)
    else:
        span(f"{label} | Glass", fixed - 3, fixed + 3, a, b, bottom, top, p["glass"], collision="block",
             channels=channels, shadow=False)
        span(f"{label} | Mullion", fixed - 7, fixed + 7, mid - 5, mid + 5, bottom, top, p["wood"], channels=channels)
        span(f"{label} | Sash", fixed - 7, fixed + 7, a, b, (bottom + top) * 0.5 - 5, (bottom + top) * 0.5 + 5,
             p["wood"], channels=channels)


def door_opening(a, b, floor=FLOOR):
    return (a, b, floor, floor + DOOR_H)


def window_opening(a, b, floor=FLOOR):
    return (a, b, floor + 200.0, floor + 520.0)


# ---------------------------------------------------------------------------
# Structure
# ---------------------------------------------------------------------------

def clear_previous():
    removed = 0
    for actor in list(ACTORS.get_all_level_actors()):
        if actor.actor_has_tag(TAG):
            ACTORS.destroy_actor(actor)
            removed += 1
    ue.log(f"Second floor: removed {removed} actors from the previous build")


def open_ground_doorway(p):
    """Cuts the hallway's west wall for the stair hall and moves the hallway decor out of the way."""
    actors = {a.get_actor_label(): a for a in ACTORS.get_all_level_actors()}
    old = actors.get("North Wing | West Wall")
    if old and not old.actor_has_tag(TAG):
        old.modify()
        old.set_actor_hidden_in_game(True)
        old.set_is_temporarily_hidden_in_editor(True)
        old.set_actor_enable_collision(False)
        old.static_mesh_component.set_collision_profile_name("NoCollision")
    wall_material = old.static_mesh_component.get_material(0) if old else p["hall"]
    wall("Stair hall | Ground west wall", "y", -1990.0, 1480.0, 4480.0, wall_material,
         [door_opening(1600.0, 1980.0, 0.0)], z0=0.0, z1=SLAB_BOTTOM, trim=p["trim"], baseboard_faces=(),
         channels=CHANNELS_DOWN)
    for label, location in (("Hallway Coat Rack", (1862.0, 1900.0)), ("Hallway Plant West", (-1610.0, 1600.0))):
        group = [a for name, a in actors.items() if name == label or name.startswith(label + " | Part ")]
        if not group:
            continue
        center, _ = group[0].get_actor_bounds(False)
        shift = ue.Vector(location[0] - center.x, location[1] - center.y, 0.0)
        for actor in group:
            actor.modify()
            actor.set_actor_location(actor.get_actor_location() + shift, False, True)


def build_slab(p):
    # Ceiling half lit by the ground floor, walking half lit by the upstairs.
    span("Upper floor | Ceiling", HOUSE_W, HOUSE_E, UP_S, UP_N, SLAB_BOTTOM, SLAB_BOTTOM + 25, p["plaster"],
         collision="block", channels=CHANNELS_DOWN)
    floors = (
        ("Gallery | Floor", HOUSE_W, HOUSE_E, UP_S, 2050.0, p["oak"]),
        ("Playroom | Floor", HOUSE_W, -550.0, 2050.0, UP_N, p["lightoak"]),
        ("Upstairs Bathroom | Floor", -550.0, 650.0, 2050.0, UP_N, p["bathfloor"]),
        ("Master Suite | Floor", 650.0, HOUSE_E, 2050.0, UP_N, p["walnut"]),
    )
    for label, x0, x1, y0, y1, material in floors:
        span(label, x0, x1, y0, y1, SLAB_BOTTOM + 25, FLOOR, material, collision="block")
    # Painted fascia hides the slab edge seen from the living room.
    span("Gallery | Fascia", HOUSE_W, HOUSE_E, UP_S - 6, UP_S + 2, SLAB_BOTTOM - 14, FLOOR + 6, p["trim"],
         channels=CHANNELS_ALL)


def build_upstairs_walls(p):
    trim = p["trim"]
    # Perimeter.
    wall("Upstairs | West wall", "y", -1990.0, UP_S, UP_N, p["kids"],
         [door_opening(1530.0, 1880.0), window_opening(2700.0, 3150.0), window_opening(3650.0, 4100.0)], trim=trim)
    window("Playroom | West window", "y", -1990.0, 2700.0, 3150.0, FLOOR + 200, FLOOR + 520, p)
    window("Playroom | Nook window", "y", -1990.0, 3650.0, 4100.0, FLOOR + 200, FLOOR + 520, p)
    wall("Upstairs | East wall", "y", 2000.0, UP_S, UP_N, p["master"],
         [window_opening(3000.0, 3450.0)], trim=trim)
    window("Master Suite | East window", "y", 2000.0, 3000.0, 3450.0, FLOOR + 200, FLOOR + 520, p)
    wall("Upstairs | North wall", "x", 4430.0, HOUSE_W, HOUSE_E, p["plaster"],
         [window_opening(-1450.0, -1050.0), window_opening(-150.0, 250.0), window_opening(1080.0, 1520.0)],
         trim=trim)
    for name, a, b in (("Playroom | North window", -1450.0, -1050.0), ("Upstairs Bathroom | Frosted window", -150.0, 250.0),
                       ("Master Suite | North window", 1080.0, 1520.0)):
        window(name, "x", 4430.0, a, b, FLOOR + 200, FLOOR + 520, p)

    # Gallery north wall with the three room doors.
    wall("Gallery | North wall", "x", 2050.0, -1940.0, 1950.0, p["hall"],
         [door_opening(-1460.0, -1040.0), door_opening(-150.0, 250.0), door_opening(1090.0, 1510.0)], trim=trim)
    # Room partitions with the chase-loop side doors.
    wall("Playroom | Bathroom partition", "y", -550.0, 2100.0, 4380.0, p["bathwall"],
         [door_opening(3420.0, 3800.0)], trim=trim)
    wall("Upstairs Bathroom | Master partition", "y", 650.0, 2100.0, 4380.0, p["master"],
         [door_opening(3420.0, 3800.0)], trim=trim)

    # Wall caps keep players inside the cutaway: they are invisible and stop pawns only.
    for name, x0, x1, y0, y1 in (("west", HOUSE_W, -1940.0, UP_S, UP_N), ("east", 1950.0, HOUSE_E, UP_S, UP_N),
                                 ("north", HOUSE_W, HOUSE_E, 4380.0, UP_N)):
        blocker(f"Upstairs | {name} wall cap", x0, x1, y0, y1, WALL_TOP, WALL_TOP + 400.0)


def build_gallery(p):
    """Upper hallway with the living room overlook."""
    rail_y = UP_S + 18.0
    rail_top = FLOOR + 150.0
    drop = (-1480.0, -1262.0)   # Low section above the living room bookshelf.
    x0, x1 = -1940.0, 1950.0

    # Newel posts, handrail and balusters. The tall sections have an invisible pawn blocker above them;
    # the low drop-down section can be hopped over onto the bookshelf below.
    for x in (x0 + 10, drop[0] - 9, drop[1] + 9, x1 - 10, -600.0, 600.0):
        span("Gallery banister | Newel", x - 9, x + 9, rail_y - 9, rail_y + 9, FLOOR, rail_top + 14, p["oak"])
    for a, b, top in ((x0, drop[0], rail_top), (drop[0], drop[1], FLOOR + 80.0), (drop[1], x1, rail_top)):
        span("Gallery banister | Handrail", a, b, rail_y - 7, rail_y + 7, top - 8, top + 4, p["oak"])
        span("Gallery banister | Shoe rail", a, b, rail_y - 6, rail_y + 6, FLOOR, FLOOR + 10, p["oak"])
        count = max(2, int((b - a) / 26.0))
        for i in range(1, count):
            x = a + (b - a) * i / count
            span("Gallery banister | Baluster", x - 2.5, x + 2.5, rail_y - 2.5, rail_y + 2.5, FLOOR + 10, top - 8,
                 p["trim"], shadow=False, cull=6000.0)
    span("Gallery banister | Drop rail collision", drop[0], drop[1], rail_y - 8, rail_y + 8, FLOOR, FLOOR + 80.0,
         None, collision="pawn", hidden=True)
    for a, b in ((x0, drop[0]), (drop[1], x1)):
        blocker("Gallery banister | Overlook guard", a, b, UP_S, rail_y + 8, FLOOR, WALL_TOP + 400.0)
    # Keep players off the tops of the living room and kitchen walls on either side of the overlook.
    blocker("Overlook | West wall guard", HOUSE_W, -1940.0, -1480.0, UP_S, 625.0, WALL_TOP + 400.0)
    blocker("Overlook | East wall guard", 1950.0, HOUSE_E, -1480.0, UP_S, 625.0, WALL_TOP + 400.0)

    # Dressing.
    span("Gallery | Runner rug", -1700.0, 1700.0, 1640.0, 1880.0, FLOOR, FLOOR + 2.0, p["runner"], shadow=False)
    span("Gallery console | Top", -760.0, -360.0, 1930.0, 1990.0, FLOOR + 92, FLOOR + 100, p["walnut"],
         collision="block", mantle=True)
    for x in (-750.0, -370.0):
        span("Gallery console | Leg", x - 5, x + 5, 1935.0, 1985.0, FLOOR, FLOOR + 92, p["walnut"])
    kenney("Gallery console | Lamp", "lampRoundTable", ["lampRoundTable"], (-660.0, 1960.0), 63.0, -90.0,
           floor=FLOOR + 100, shadow=False)
    cute("Gallery console | Books", "Decorations/SM_Book_08", (-460.0, 1958.0), 14.0, -70.0, floor=FLOOR + 100,
         shadow=False, cull=3500.0)
    cute("Gallery | Fern", "Plants/SM_Plants_19", (1810.0, 1890.0), 160.0, 200.0)
    cute("Gallery | Corner palm", "Plants/SM_Plants_15", (-1830.0, 1930.0), 150.0, 40.0)
    for name, sub, x, z, h in (("Gallery art | Family portrait", "Decorations/SM_Picture_21", -1680.0, 330.0, 140.0),
                               ("Gallery art | Beach holiday", "Decorations/SM_Picture_08", 450.0, 320.0, 120.0),
                               ("Gallery art | Baby's first steps", "Decorations/SM_Picture_17", 1800.0, 330.0, 130.0)):
        cute(name, sub, (x, 1993.0), h, -90.0, floor=FLOOR + z, shadow=False)

    # Linen closet hiding spot between the bathroom and master doors.
    span("Linen closet | Collider", 715.0, 905.0, 1890.0, 2000.0, FLOOR, FLOOR + 260, None, collision="block",
         hidden=True, mantle=True)
    prefab("Linen closet", "AC_Closet_01", (810.0, 1945.0), 260.0, -90.0, size=(190.0, 110.0, 260.0), movable=True)
    hiding_spot("Linen closet", (810.0, 1868.0, FLOOR + 74.0), 90.0, (22.0, 63.0, 65.0), (-105.0, 0.0, -42.0),
                ue.HidingSpotArchetype.HINGED_DOOR, dusty=True)

    point_light("Gallery | West sconce", (-930.0, 1975.0, FLOOR + 360.0), 1500.0, 760.0, 3300.0)
    point_light("Gallery | East sconce", (1600.0, 1975.0, FLOOR + 360.0), 1500.0, 760.0, 3300.0)
    point_light("Gallery | Console lamp glow", (-660.0, 1960.0, FLOOR + 150.0), 380.0, 360.0, 2700.0)
    for x in (-930.0, 1600.0):
        span("Gallery sconce | Plate", x - 14, x + 14, 1990.0, 2000.0, FLOOR + 340, FLOOR + 380, p["oak"])
        span("Gallery sconce | Shade", x - 18, x + 18, 1970.0, 1992.0, FLOOR + 352, FLOOR + 384, p["yellow"],
             mesh=CYLINDER, shadow=False)


# ---------------------------------------------------------------------------
# Stair hall
# ---------------------------------------------------------------------------

def flight(label, y_range, x_foot, direction, z_foot, p):
    """Visual steps plus an invisible ramp over their nosings, so feet and cameras never catch on risers."""
    run = abs(x_foot - FLIGHT_W) if direction < 0 else abs(FOYER_W - x_foot)
    rise = MID_LANDING_Z
    tread = run / RISERS
    riser = rise / RISERS
    y0, y1 = y_range
    for k in range(1, RISERS + 1):
        a = x_foot + direction * (k - 1) * tread
        b = x_foot + direction * k * tread
        lo_x, hi_x = min(a, b), max(a, b)
        top = z_foot + k * riser
        # Solid stacked steps read as a closed-stringer suburban stair.
        span(f"{label} | Step", lo_x, hi_x, y0, y1, z_foot, top - 4, p["plaster"], channels=CHANNELS_HALL)
        span(f"{label} | Tread", lo_x - (6 if direction > 0 else 0), hi_x + (6 if direction < 0 else 0), y0, y1,
             top - 4, top, p["oak"], channels=CHANNELS_HALL)
        span(f"{label} | Runner", lo_x, hi_x, y0 + 70, y1 - 70, top, top + 1.5, p["runner"], shadow=False,
             channels=CHANNELS_HALL)
    # Ramp: top surface passes through every nosing and meets the floor one tread before the first riser.
    angle = math.degrees(math.atan2(rise, run))
    length = math.hypot(run, rise) + 4.0
    thickness = 12.0
    u_mid = (RISERS - 2) * tread / 2.0
    z_mid = z_foot + rise / 2.0
    x_mid = x_foot + direction * u_mid
    # Push the box down along the slope normal so its top face is the nosing line.
    cx = x_mid + direction * math.sin(math.radians(angle)) * thickness / 2.0
    cz = z_mid - math.cos(math.radians(angle)) * thickness / 2.0
    box(f"{label} | Walk ramp", (cx, (y0 + y1) / 2.0, cz), (length, y1 - y0, thickness), None,
        collision="ramp", hidden=True, channels=CHANNELS_ALL,
        rotation=ue.Rotator(pitch=angle, yaw=0.0 if direction > 0 else 180.0))
    flight_top_tread(label, y_range, x_foot, direction, z_foot)


def flight_top_tread(label, y_range, x_foot, direction, z_foot):
    """The ramp ends one tread short of the landing. Walkers are wide enough to bridge that; a limp kid is not."""
    run = abs(x_foot - FLIGHT_W) if direction < 0 else abs(FOYER_W - x_foot)
    top = z_foot + MID_LANDING_Z
    x_far = x_foot + direction * run
    span(f"{label} | Walk ramp top", x_far, x_far - direction * (run / RISERS + 4.0), *y_range, top - 12.0, top, None,
         collision="ramp", hidden=True, channels=CHANNELS_ALL)


def build_stair_hall(p):
    hall = p["hall"]
    trim = p["trim"]
    both = CHANNELS_HALL
    # Floor and outer walls (one open-top volume spanning both storeys).
    span("Stair hall | Floor", HALL_W + WALL_T, HALL_E, HALL_S + WALL_T, HALL_N - WALL_T, -70.0, 0.0, p["oak"],
         collision="block", channels=both)
    wall("Stair hall | West wall", "y", HALL_W + WALL_T / 2, HALL_S, HALL_N, hall,
         [window_opening(1700.0, 2180.0, 420.0)], z0=-25.0, trim=trim, channels=both, baseboard_faces=(1,))
    window("Stair hall | Landing window", "y", HALL_W + WALL_T / 2, 1700.0, 2180.0, 620.0, 940.0, p, channels=both)
    wall("Stair hall | South wall", "x", HALL_S + WALL_T / 2, HALL_W, HALL_E, hall, z0=-25.0, channels=both)
    wall("Stair hall | North wall", "x", HALL_N - WALL_T / 2, HALL_W, HALL_E, hall, z0=-25.0, channels=both)
    blocker("Stair hall | Wall cap", HALL_W, HALL_E, HALL_S, HALL_N, WALL_TOP, WALL_TOP + 400.0)
    # Upstairs west wall section between the top landing and the gallery is part of build_upstairs_walls.

    # Mid landing (solid) and the stair spine between the flights.
    span("Stair hall | Mid landing", HALL_W + WALL_T, FLIGHT_W, FLIGHT_B[0], FLIGHT_A[1], 0.0,
         MID_LANDING_Z - 4, p["plaster"], collision="block", channels=both)
    span("Stair hall | Mid landing boards", HALL_W + WALL_T, FLIGHT_W, FLIGHT_B[0], FLIGHT_A[1],
         MID_LANDING_Z - 4, MID_LANDING_Z, p["oak"], collision="block", channels=both)
    span("Stair hall | Mid landing rug", HALL_W + 160, FLIGHT_W - 40, FLIGHT_B[0] + 80, FLIGHT_A[1] - 80,
         MID_LANDING_Z, MID_LANDING_Z + 1.5, p["runner"], channels=both, shadow=False)
    span("Stair hall | Spine wall", FLIGHT_W, FOYER_W, SPINE[0], SPINE[1], 0.0, FLOOR + 150.0, hall,
         collision="block", channels=both)
    span("Stair hall | Spine cap", FLIGHT_W - 6, FOYER_W + 6, SPINE[0] - 6, SPINE[1] + 6, FLOOR + 150.0,
         FLOOR + 162.0, p["oak"], collision="block", channels=both)

    # Lower flight rises west from the foyer; upper flight rises east to the top landing.
    flight("Stair hall | Lower flight", FLIGHT_A, FOYER_W, -1, 0.0, p)
    flight("Stair hall | Upper flight", FLIGHT_B, FLIGHT_W, 1, MID_LANDING_Z, p)
    # Under the upper flight: the cupboard (solid) and its closing face toward the foyer.
    span("Stair hall | Under-stair cupboard", FLIGHT_W, FOYER_W, FLIGHT_B[0], FLIGHT_B[1], 0.0, MID_LANDING_Z,
         p["plaster"], collision="block", channels=both)
    span("Stair hall | Cupboard face", FOYER_W - 12, FOYER_W, FLIGHT_B[0], FLIGHT_B[1], 0.0, FLOOR - 4, hall,
         collision="block", channels=both)
    span("Stair hall | Cupboard door", FOYER_W + 1, FOYER_W + 4, FLIGHT_B[0] + 70, FLIGHT_B[1] - 70, 0.0, 260.0,
         p["oak"], channels=both)
    span("Stair hall | Cupboard knob", FOYER_W + 4, FOYER_W + 10, FLIGHT_B[1] - 95, FLIGHT_B[1] - 85, 120.0,
         130.0, p["yellow"], channels=both, shadow=False)
    hiding_spot("Cupboard under the stairs", (FOYER_W + 22.0, (FLIGHT_B[0] + FLIGHT_B[1]) / 2, 74.0), 0.0,
                (22.0, 63.0, 65.0), (105.0, 0.0, -42.0), ue.HidingSpotArchetype.HINGED_DOOR, dusty=True)

    # Top landing over the foyer, opening east into the gallery.
    span("Stair hall | Top landing", FOYER_W, HALL_E, FLIGHT_B[0], FLIGHT_B[1], SLAB_BOTTOM, FLOOR, p["oak"],
         collision="block", channels=both)
    rail_y = FLIGHT_B[1] - 8
    span("Stair hall | Landing handrail", FOYER_W, HALL_E, rail_y - 7, rail_y + 7, FLOOR + 142, FLOOR + 154,
         p["oak"], channels=both)
    for i in range(1, 12):
        x = FOYER_W + (HALL_E - FOYER_W) * i / 12
        span("Stair hall | Landing baluster", x - 2.5, x + 2.5, rail_y - 2.5, rail_y + 2.5, FLOOR, FLOOR + 142,
             trim, channels=both, shadow=False)
    blocker("Stair hall | Landing guard", FOYER_W, HALL_E, rail_y - 8, rail_y + 8, FLOOR, WALL_TOP + 400.0)
    # Handrails on the walls beside each flight.
    for label, y, x_a, z_a, x_b, z_b in (
        ("Lower", FLIGHT_A[1] - 10, FOYER_W, 150.0, FLIGHT_W, MID_LANDING_Z + 150.0),
        ("Upper", FLIGHT_B[0] + 10, FLIGHT_W, MID_LANDING_Z + 150.0, FOYER_W, FLOOR + 150.0),
    ):
        length = math.hypot(x_b - x_a, z_b - z_a)
        pitch = math.degrees(math.atan2(z_b - z_a, abs(x_b - x_a)))
        box(f"Stair hall | {label} wall handrail", ((x_a + x_b) / 2, y, (z_a + z_b) / 2), (length, 9, 9), p["oak"],
            rotation=ue.Rotator(pitch=pitch, yaw=0.0 if x_b > x_a else 180.0), channels=both)

    # Family pictures climbing with the stairs.
    for i, (sub, x, z, h) in enumerate((("Decorations/SM_Picture_08", -2500.0, 330.0, 120.0),
                                        ("Decorations/SM_Picture_21", -2700.0, 420.0, 135.0))):
        cute(f"Stair hall | Lower family photo {i + 1}", sub, (x, FLIGHT_A[1] + 46.0), h, -90.0, floor=z,
             shadow=False, channels=both)
    for i, (sub, x, z, h) in enumerate((("Decorations/SM_Picture_17", -2760.0, 640.0, 125.0),
                                        ("Decorations/SM_Picture_21", -2560.0, 760.0, 140.0),
                                        ("Decorations/SM_Picture_08", -2380.0, 880.0, 115.0))):
        cute(f"Stair hall | Upper family photo {i + 1}", sub, (x, FLIGHT_B[0] - 46.0), h, 90.0, floor=z,
             shadow=False, channels=both)
    cute("Stair hall | Landing plant", "Plants/SM_Plants_05", (HALL_W + 190.0, FLIGHT_A[1] - 110.0), 150.0, 30.0,
         floor=MID_LANDING_Z, channels=both)
    kenney("Stair hall | Foyer rug", "rugRounded", ["rugRounded"], (-2190.0, 2170.0), 4.0, 0.0, floor=0.5,
           size=(220.0, 300.0, 4.0), channels=both)
    point_light("Stair hall | Fill", (-2780.0, 1940.0, 880.0), 2400.0, 900.0, 3600.0, channels=both)
    point_light("Stair hall | Foyer fill", (-2190.0, 2170.0, 420.0), 900.0, 560.0, 3300.0, channels=both)


# ---------------------------------------------------------------------------
# Rooms
# ---------------------------------------------------------------------------

def build_playroom(p):
    floor = FLOOR
    span("Playroom | Play rug", -1580.0, -900.0, 2900.0, 3600.0, floor, floor + 2.0, p["playrug"], shadow=False)
    # Mantleable twin bed (block collider under the pack mesh).
    span("Playroom bed | Collider", -1929.0, -1691.0, 2323.0, 2477.0, floor, floor + 127.0, None,
         collision="block", hidden=True, mantle=True)
    cute("Playroom twin bed", "Furniture/SM_Bed_07", (-1810.0, 2400.0), 127.0, 0.0)
    # Low study desk and chair.
    cute("Playroom study desk", "Furniture/SM_Work_Table_06", (-700.0, 2560.0), 128.0, 180.0, collision="block",
         mantle=True)
    cute("Playroom study chair", "Furniture/SM_Chair_PC_04", (-880.0, 2560.0), 146.0, 0.0)
    kenney("Playroom desk lamp", "lampRoundTable", ["lampRoundTable"], (-690.0, 2470.0), 52.0, 180.0,
           floor=floor + 128.0, shadow=False)
    cute("Playroom homework", "Decorations/SM_Paper_01", (-700.0, 2620.0), 3.0, 170.0, floor=floor + 128.0,
         shadow=False, cull=3000.0)
    kenney("Playroom bookshelf", "bookcaseOpen", ["bookcaseOpen"], (-1600.0, 4320.0), 290.0, -90.0,
           collision="block")
    # Beanbag.
    span("Playroom beanbag", -1400.0, -1240.0, 3820.0, 3980.0, floor, floor + 82.0, p["beanbag"], mesh=SPHERE,
         collision="block", mantle=True)
    # Wall posters.
    for name, x, color, h in (("Rocket poster", -1660.0, p["mint"], 120.0), ("Dinosaur poster", -880.0, p["yellow"], 110.0)):
        span(f"Playroom | {name}", x - h * 0.4, x + h * 0.4, 2101.0, 2104.0, floor + 260, floor + 260 + h, color,
             shadow=False)
        span(f"Playroom | {name} frame", x - h * 0.45, x + h * 0.45, 2099.0, 2102.0, floor + 255,
             floor + 265 + h, p["oak"], shadow=False)
    # Scattered blocks and a little plush teddy.
    for i, (x, y, color) in enumerate(((-1200, 3100, "red"), (-1160, 3140, "yellow"), (-1180, 3120, "mint"),
                                       (-980, 3420, "yellow"), (-1500, 3300, "mint"), (-1460, 3330, "red"))):
        span(f"Playroom | Toy block {i + 1}", x - 10, x + 10, y - 10, y + 10, floor, floor + 20, p[color],
             shadow=False, cull=3000.0)
    for name, center, size in (("body", (-1830, 3010, floor + 26), (46, 40, 52)), ("head", (-1830, 3010, floor + 68), (38, 36, 36)),
                               ("ear L", (-1846, 3010, floor + 86), (14, 10, 14)), ("ear R", (-1814, 3010, floor + 86), (14, 10, 14))):
        span(f"Playroom teddy | {name}", center[0] - size[0] / 2, center[0] + size[0] / 2, center[1] - size[1] / 2,
             center[1] + size[1] / 2, center[2] - size[2] / 2, center[2] + size[2] / 2, p["wood"], mesh=SPHERE,
             shadow=False, cull=3500.0)

    # Toy chest hiding spot (lift lid).
    span("Playroom toy chest | Body", -1180.0, -900.0, 4220.0, 4370.0, floor, floor + 100.0, p["mint"],
         collision="block", mantle=True)
    span("Playroom toy chest | Lid", -1186.0, -894.0, 4214.0, 4376.0, floor + 100.0, floor + 112.0, p["yellow"],
         collision="block", mantle=True)
    hiding_spot("Playroom toy chest", (-1040.0, 4195.0, floor + 58.0), 90.0, (22.0, 60.0, 48.0),
                (-105.0, 0.0, -42.0), ue.HidingSpotArchetype.LIFT_LID)
    # Window-seat nook behind curtains (sliding curtain).
    span("Playroom nook | Seat", -1940.0, -1800.0, 3640.0, 4110.0, floor, floor + 70.0, p["oak"],
         collision="block", mantle=True)
    span("Playroom nook | Cushion", -1935.0, -1805.0, 3650.0, 4100.0, floor + 70.0, floor + 84.0, p["playrug"],
         collision="block", mantle=True)
    span("Playroom nook | Curtain rod", -1790.0, -1780.0, 3600.0, 4150.0, floor + 520.0, floor + 530.0, p["wood"])
    for i, y in enumerate((3630.0, 3690.0, 3750.0, 4000.0, 4060.0, 4120.0)):
        box(f"Playroom nook | Curtain fold {i + 1}", (-1785.0 + (i % 2) * 6, y, floor + 260.0), (28.0, 54.0, 520.0),
            p["kids"] if i % 2 else p["drape"], mesh=CYLINDER, shadow=False)
    hiding_spot("Playroom curtains", (-1772.0, 3875.0, floor + 74.0), 0.0, (22.0, 60.0, 65.0),
                (110.0, 0.0, -42.0), ue.HidingSpotArchetype.SLIDING_CURTAIN)

    # YEET props.
    yeet_prop("the squishy plushie", SPHERE, (-1330.0, 3240.0), (44.0, 40.0, 46.0), p["red"])
    yeet_prop("the giant toy block", CUBE, (-1050.0, 3300.0), (40.0, 40.0, 40.0), p["yellow"])
    yeet_prop("the soccer ball", SPHERE, (-1450.0, 2760.0), (42.0, 42.0, 42.0), p["trim"])
    yeet_prop("the comic book", throwable_mesh(f"{CUTE}/Decorations/SM_Book_03"), (-860.0, 2780.0),
              (30.0, 22.0, 8.0))

    point_light("Playroom | Fill", (-1250.0, 3220.0, floor + 520.0), 2600.0, 780.0, 5200.0)
    point_light("Playroom | Desk lamp glow", (-690.0, 2470.0, floor + 175.0), 300.0, 300.0, 2800.0)


def build_bathroom(p):
    floor = FLOOR
    # Bathtub with shower curtain on the room side.
    span("Upstairs tub | Collider", -480.0, -140.0, 4190.0, 4370.0, floor, floor + 100.0, None, collision="block",
         hidden=True, mantle=True)
    cute("Upstairs bathtub", "Bathroom/SM_Bath_03", (-310.0, 4280.0), 300.0, -90.0, size=(330.0, 160.0, 300.0),
         movable=True)
    span("Shower curtain | Rod", -490.0, -130.0, 4176.0, 4184.0, floor + 470.0, floor + 478.0, p["trim"])
    for i in range(8):
        x = -470.0 + i * 46.0
        box(f"Shower curtain | Fold {i + 1}", (x, 4180.0 + (i % 2) * 6, floor + 255.0), (26.0, 30.0, 430.0),
            p["curtain"], mesh=CYLINDER, shadow=False, movable=True)
    hiding_spot("Behind the shower curtain", (-310.0, 4158.0, floor + 74.0), 90.0, (22.0, 60.0, 65.0),
                (-110.0, 0.0, -42.0), ue.HidingSpotArchetype.SLIDING_CURTAIN, voice=ue.HouseVoice.ECHO)
    # Vanity sink, mirror and vanity light.
    cute("Upstairs vanity sink", "Bathroom/SM_Wash_Basin_07", (520.0, 3000.0), 190.0, 180.0, collision="block")
    cute("Upstairs vanity mixer", "Bathroom/SM_Mixer_08", (540.0, 3000.0), 30.0, 180.0, floor=floor + 150.0,
         shadow=False)
    kenney("Upstairs vanity mirror", "bathroomMirror", ["bathroomMirror"], (585.0, 3000.0), 150.0, 180.0,
           floor=floor + 190.0, shadow=False)
    span("Upstairs vanity light", 580.0, 596.0, 2920.0, 3080.0, floor + 352.0, floor + 366.0, p["yellow"],
         shadow=False)
    cute("Upstairs toothbrush", "Bathroom/SM_Toothbrush_01", (505.0, 2945.0), 9.0, 160.0, floor=floor + 150.0,
         shadow=False, cull=2500.0)
    # Toilet and towel rack.
    prefab("Upstairs toilet", "AC_Toilet_03", (-400.0, 2700.0), 120.0, 0.0, collision="block")
    span("Towel rack | Bar", -496.0, -486.0, 3020.0, 3220.0, floor + 230.0, floor + 238.0, p["trim"])
    for i, (y, color) in enumerate(((3070.0, p["towel"]), (3170.0, p["drape"]))):
        span(f"Towel rack | Towel {i + 1}", -497.0, -483.0, y - 40, y + 40, floor + 140.0, floor + 238.0, color,
             shadow=False)
    span("Upstairs bathmat", -200.0, 120.0, 3880.0, 4080.0, floor, floor + 2.0, p["towel"], shadow=False)
    # Laundry hamper hiding spot (lift lid).
    box("Laundry hamper | Basket", (420.0, 4250.0, floor + 55.0), (150.0, 150.0, 110.0), p["wicker"],
        mesh=CYLINDER, collision="block", mantle=True)
    box("Laundry hamper | Lid", (420.0, 4250.0, floor + 115.0), (158.0, 158.0, 10.0), p["mat"], mesh=CYLINDER,
        collision="block", mantle=True)
    span("Laundry hamper | Sock", 392.0, 430.0, 4166.0, 4176.0, floor + 70.0, floor + 108.0, p["red"],
         shadow=False, cull=2500.0)
    hiding_spot("Laundry hamper", (420.0, 4160.0, floor + 60.0), 90.0, (22.0, 55.0, 48.0), (-100.0, 0.0, -42.0),
                ue.HidingSpotArchetype.LIFT_LID)
    kenney("Upstairs towel cabinet", "bathroomCabinet", ["bathroomCabinet_Clone_", "door"], (520.0, 2300.0),
           171.0, 180.0, collision="block")

    yeet_prop("the rubber ducky", SPHERE, (40.0, 3960.0), (30.0, 26.0, 28.0), p["yellow"])
    yeet_prop("the shampoo bottle", CYLINDER, (-150.0, 4140.0), (18.0, 18.0, 44.0), p["mint"])
    yeet_prop("the rolled towel", CYLINDER, (120.0, 2600.0), (28.0, 28.0, 64.0), p["towel"])

    point_light("Upstairs bathroom | Fill", (40.0, 3300.0, floor + 520.0), 2200.0, 720.0, 5600.0)
    point_light("Upstairs bathroom | Vanity light", (560.0, 3000.0, floor + 330.0), 650.0, 420.0, 3800.0)


def build_master(p):
    floor = FLOOR
    span("Master Suite | Plush rug", 900.0, 1700.0, 3200.0, 3950.0, floor, floor + 2.0, p["plush"], shadow=False)
    # Queen bed on legs: crouching kids fit underneath (crouched height 108), Mom does not.
    bx0, bx1, by0, by1 = 1080.0, 1560.0, 3720.0, 4370.0
    clearance = floor + 118.0
    span("Master bed | Platform", bx0, bx1, by0, by1, clearance, clearance + 22.0, p["walnut"], collision="block",
         mantle=True)
    for x, y in ((bx0 + 15, by0 + 15), (bx1 - 15, by0 + 15), (bx0 + 15, by1 - 15), (bx1 - 15, by1 - 15)):
        span("Master bed | Leg", x - 12, x + 12, y - 12, y + 12, floor, clearance, p["walnut"], collision="block")
    span("Master bed | Mattress", bx0 + 10, bx1 - 10, by0 + 10, by1 - 10, clearance + 22, clearance + 62,
         p["sheet"], collision="block", mantle=True)
    span("Master bed | Duvet", bx0 + 4, bx1 - 4, by0 + 4, by1 - 170, clearance + 52, clearance + 70, p["duvet"],
         mantle=True, collision="block")
    span("Master bed | Duvet drape", bx0 + 4, bx1 - 4, by0 - 6, by0 + 4, clearance - 10, clearance + 70,
         p["duvet"])
    for x in (bx0 + 115, bx1 - 115):
        box("Master bed | Pillow", (x, by1 - 95, clearance + 82), (190, 80, 34), p["sheet"], mesh=SPHERE)
    span("Master bed | Headboard", bx0 - 10, bx1 + 10, by1 - 4, by1 + 10, floor, floor + 330, p["walnut"],
         collision="block")
    span("Master bed | Headboard panel", bx0 + 20, bx1 - 20, by1 - 10, by1 - 4, clearance + 70, floor + 310,
         p["drape"])
    hiding_spot("Under the big bed", ((bx0 + bx1) / 2, by0 - 18.0, floor + 59.0), 90.0, (22.0, 65.0, 48.0),
                (-111.0, 0.0, -30.0), ue.HidingSpotArchetype.UNDER_COVER, dusty=True)
    # Nightstands and warm lamps.
    for side, x in (("Left", 935.0), ("Right", 1705.0)):
        prefab(f"Master nightstand {side}", "AC_Nightstand_02", (x, 4300.0), 96.0, -90.0, collision="block")
        kenney(f"Master bedside lamp {side}", "lampRoundTable", ["lampRoundTable"], (x, 4310.0), 63.0, -90.0,
               floor=floor + 96.0, shadow=False)
        point_light(f"Master Suite | Bedside glow {side}", (x, 4300.0, floor + 165.0), 340.0, 380.0, 2700.0)
    # Dresser with vanity mirror.
    span("Master dresser | Body", 1820.0, 1950.0, 2350.0, 2750.0, floor, floor + 120.0, p["walnut"],
         collision="block", mantle=True)
    for z in (floor + 22, floor + 60, floor + 98):
        span("Master dresser | Drawer", 1812.0, 1820.0, 2370.0, 2730.0, z - 15, z + 15, p["oak"], shadow=False)
        span("Master dresser | Knob", 1806.0, 1812.0, 2545.0, 2555.0, z - 4, z + 4, p["yellow"], shadow=False)
    span("Master dresser | Mirror frame", 1930.0, 1946.0, 2420.0, 2680.0, floor + 140.0, floor + 400.0, p["walnut"])
    span("Master dresser | Mirror", 1926.0, 1930.0, 2436.0, 2664.0, floor + 156.0, floor + 384.0, p["kids"],
         shadow=False)
    cute("Master dresser | Hairbrush", "Bathroom/SM_Toothbrush_01", (1885.0, 2440.0), 10.0, 90.0,
         floor=floor + 120.0, shadow=False, cull=2500.0)
    cute("Master accent chair", "Furniture/SM_Armchair_02", (1000.0, 2500.0), 145.0, 45.0, collision="block",
         mantle=True)
    cute("Master Suite | Fiddle fig", "Plants/SM_Plants_19", (1840.0, 3700.0), 175.0, 200.0)
    cute("Master Suite | Framed art", "Decorations/SM_Picture_17", (1320.0, 4378.0), 150.0, -90.0,
         floor=floor + 400.0, shadow=False)
    # East window curtains.
    span("Master Suite | Curtain rod", 1930.0, 1940.0, 2940.0, 3510.0, floor + 540.0, floor + 550.0, p["wood"])
    for i, y in enumerate((2960.0, 3010.0, 3440.0, 3490.0)):
        box(f"Master Suite | Drape {i + 1}", (1930.0 - (i % 2) * 6, y, floor + 275.0), (26.0, 50.0, 530.0),
            p["drape"], mesh=CYLINDER, shadow=False)
    # Walk-in wardrobe hiding spot.
    span("Master wardrobe | Collider", 700.0, 875.0, 3880.0, 4220.0, floor, floor + 328.0, None, collision="block",
         hidden=True, mantle=True)
    prefab("Mom's walk-in wardrobe", "AC_Closet_02", (787.0, 4050.0), 328.0, 0.0, size=(340.0, 175.0, 328.0),
           movable=True)
    hiding_spot("Mom's walk-in wardrobe", (897.0, 4050.0, floor + 91.0), 0.0, (22.0, 82.0, 76.0),
                (125.0, 0.0, -39.0), ue.HidingSpotArchetype.HINGED_DOOR)

    yeet_prop("the throw pillow", CUBE, (1450.0, 3500.0), (56.0, 56.0, 22.0), p["drape"])
    yeet_prop("the alarm clock", CUBE, (1705.0, 4255.0), (24.0, 14.0, 22.0), p["red"], floor=floor + 96.0)
    yeet_prop("Mom's bedside novel", throwable_mesh(f"{CUTE}/Decorations/SM_Book_08"), (960.0, 4260.0),
              (30.0, 22.0, 9.0), floor=floor + 96.0)
    yeet_prop("Mom's coffee mug", CYLINDER, (1860.0, 2700.0), (16.0, 16.0, 18.0), p["trim"], floor=floor + 120.0)

    point_light("Master Suite | Fill", (1320.0, 3220.0, floor + 520.0), 2500.0, 790.0, 4300.0)


# ---------------------------------------------------------------------------
# Instancing, lighting and verification
# ---------------------------------------------------------------------------

def instance_trim():
    """Merges repeated, collision-free trim (balusters, steps, baseboards, toy blocks) into ISM actors."""
    groups = {}
    for actor in ACTORS.get_all_level_actors():
        if not isinstance(actor, ue.StaticMeshActor) or not actor.actor_has_tag(TAG):
            continue
        label = actor.get_actor_label()
        if not any(token in label for token in ("Baluster", "Baseboard", "| Step", "| Tread", "| Runner",
                                                "Toy block", "Casing", "Curtain fold", "| Fold")):
            continue
        comp = actor.static_mesh_component
        if comp.get_collision_enabled() != ue.CollisionEnabled.NO_COLLISION or comp.mobility != ue.ComponentMobility.STATIC:
            continue
        channels = comp.get_editor_property("lighting_channels")
        key = (comp.static_mesh.get_path_name(), comp.get_material(0).get_path_name() if comp.get_material(0) else "",
               bool(comp.cast_shadow), float(comp.ld_max_draw_distance),
               tuple(bool(channels.get_editor_property(f"channel{i}")) for i in range(3)))
        groups.setdefault(key, []).append(actor)

    subobjects = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
    merged = 0
    for index, (key, members) in enumerate(groups.items()):
        if len(members) < 3:
            continue
        first = members[0].static_mesh_component
        holder = ACTORS.spawn_actor_from_class(ue.Actor, ue.Vector(), ue.Rotator())
        tag_actor(holder, f"SecondFloorISM_{index}_{members[0].get_actor_label().split('|')[-1].strip()}")
        handles = subobjects.k2_gather_subobject_data_for_instance(holder)
        params = ue.AddNewSubobjectParams(parent_handle=handles[0], new_class=ue.InstancedStaticMeshComponent)
        handle, _ = subobjects.add_new_subobject(params)
        ism = ue.SubobjectDataBlueprintFunctionLibrary.get_associated_object(
            ue.SubobjectDataBlueprintFunctionLibrary.get_data(handle))
        ism.set_mobility(ue.ComponentMobility.STATIC)
        ism.set_static_mesh(first.static_mesh)
        ism.set_material(0, first.get_material(0))
        ism.set_collision_profile_name("NoCollision")
        ism.set_editor_property("generate_overlap_events", False)
        ism.set_cast_shadow(key[2])
        if key[3] > 0.0:
            ism.set_editor_property("ld_max_draw_distance", key[3])
        set_channels(ism, key[4])
        for member in members:
            ism.add_instance(member.get_actor_transform(), True)
            ACTORS.destroy_actor(member)
        merged += len(members)
    ue.log(f"Second floor: merged {merged} trim pieces into instanced meshes")


def tune_shared_lights():
    """The sun lights every floor; each floor's practicals stay on that floor's channel."""
    for actor in ACTORS.get_all_level_actors():
        if isinstance(actor, ue.DirectionalLight):
            comp = actor.get_component_by_class(ue.DirectionalLightComponent)
            comp.set_editor_property("lighting_channels", lighting_channels(CHANNELS_ALL))


def verify():
    actors = ACTORS.get_all_level_actors()
    spots = [a for a in actors if isinstance(a, ue.HouseSpot) and a.actor_has_tag(TAG)]
    props = [a for a in actors if isinstance(a, ue.HouseProp) and a.actor_has_tag(TAG)]
    lights = [a for a in actors if isinstance(a, ue.PointLight) and a.actor_has_tag(TAG)]
    names = [str(s.get_editor_property("spot_name")) for s in actors if isinstance(s, ue.HouseSpot)]
    duplicates = {n for n in names if names.count(n) > 1}
    if duplicates:
        raise RuntimeError(f"Duplicate hiding spot names: {sorted(duplicates)}")
    if len(spots) != 8 or len(props) != 11:
        raise RuntimeError(f"Expected 8 upstairs spots and 11 props, got {len(spots)} and {len(props)}")
    for prop in props:
        _, extent = prop.get_actor_bounds(False)
        if max(extent.x, extent.y, extent.z) > 120.0:
            raise RuntimeError(f"Prop {prop.get_actor_label()} is too large to YEET")
    for spot in spots:
        exit_point = spot.get_actor_transform().transform_location(spot.get_editor_property("exit_offset"))
        ue.log(f"Second floor: spot '{spot.get_editor_property('spot_name')}' "
               f"exit=({exit_point.x:.0f},{exit_point.y:.0f},{exit_point.z:.0f})")
    count = sum(1 for a in actors if a.actor_has_tag(TAG))
    ue.log(f"Second floor: {count} actors, {len(spots)} hiding spots, {len(props)} props, {len(lights)} lights")


def main():
    if not LEVELS.load_level(MAP):
        raise RuntimeError(f"Could not open {MAP}")
    clear_previous()
    palette = build_palette()
    open_ground_doorway(palette)
    build_slab(palette)
    build_upstairs_walls(palette)
    build_gallery(palette)
    build_stair_hall(palette)
    build_playroom(palette)
    build_bathroom(palette)
    build_master(palette)
    instance_trim()
    tune_shared_lights()
    verify()
    # Footstep surfaces for the rebuilt floors, rugs and stair ramps.
    if str(Path(__file__).resolve().parent) not in sys.path:
        sys.path.insert(0, str(Path(__file__).resolve().parent))
    from tag_step_surfaces import tag_step_surfaces
    tag_step_surfaces(save=False)
    ACTORS.set_selected_level_actors([])
    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log("Second floor: saved L_House")


if __name__ == "__main__":
    main()
