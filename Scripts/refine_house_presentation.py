from pathlib import Path
import sys

import unreal as ue

sys.path.insert(0, str(Path(__file__).resolve().parent))
from house_furniture_layout import CAMERA_FOV, CAMERA_LOCATION, CAMERA_TARGET, apply as apply_furniture_layout

MAP = "/Game/House/L_House"
SURFACES = "/Game/House/Materials/Surfaces"
FURNITURE = "/Game/House/Furniture"

WALL_PATTERN = """
float wallU = abs(Normal.x) > abs(Normal.y) ? Position.y : Position.x;
float2 uv = float2(wallU, Position.z);
float cloud = sin(dot(uv, float2(0.031, 0.023))) * sin(dot(uv, float2(-0.017, 0.059)));
float grain = sin(dot(uv, float2(1.42, 2.13))) * cos(dot(uv, float2(2.64, -1.03)));
grain *= 1.0 - saturate(length(fwidth(uv)) * 0.70);
float stripe = smoothstep(0.65, 0.99, cos(wallU * 0.106));
float2 petal = frac(uv / float2(59, 74)) - 0.5;
float leaf = saturate(1.0 - 6.0 * abs(petal.x - 0.24 * sin(petal.y * 9.0)) - 2.5 * abs(petal.y));
float design = Pattern * (0.09 * stripe + 0.14 * leaf);
float3 paint = Tint.rgb * (0.94 + 0.056 * cloud + 0.042 * grain);
return paint * (1.0 - design);
"""

WOOD_PATTERN = """
float course = floor(Position.x / 44.0);
float stagger = frac(course * 0.381966) * 228.0;
float2 uv = float2(Position.x / 44.0, (Position.y + stagger) / 228.0);
float2 board = floor(uv);
float random = frac(52.9829189 * frac(dot(board, float2(0.06711056, 0.00583715))));
float2 edge = min(frac(uv), 1.0 - frac(uv)) * float2(44, 228);
float joint = smoothstep(0.28, max(1.15, length(fwidth(Position.xy))), min(edge.x, edge.y));
float grainPhase = Position.x * 1.15 + sin(Position.y * 0.017 + course) * 1.5;
float grain = 0.071 * sin(grainPhase) + 0.031 * sin(grainPhase * 2.23 + Position.y * 0.045);
grain *= 1.0 - saturate(length(fwidth(Position.xy)) * 0.38);
float shade = 0.84 + random * 0.24 + grain;
return Tint.rgb * shade * lerp(0.39, 1.0, joint);
"""

TILE_PATTERN = """
float wallU = abs(Normal.x) > abs(Normal.y) ? Position.y : Position.x;
float2 surface = abs(Normal.z) > 0.5 ? Position.xy : float2(wallU, Position.z);
float2 uv = surface / 92.0;
float2 cell = floor(uv);
float2 edge = min(frac(uv), 1.0 - frac(uv)) * 92.0;
float tile = smoothstep(1.1, max(2.4, length(fwidth(surface))), min(edge.x, edge.y));
float checker = fmod(abs(cell.x + cell.y), 2.0);
float cloud = sin(dot(surface, float2(0.071, 0.018))) * cos(dot(surface, float2(0.021, -0.045)));
float3 glaze = Tint.rgb * (0.91 + 0.04 * cloud - 0.15 * Pattern * checker);
return lerp(glaze * 0.39, glaze, tile);
"""

CARTON_PATTERN = """
float2 surface = float2(abs(Normal.x) > abs(Normal.y) ? Position.y : Position.x, Position.z);
float fibers = sin(dot(surface, float2(1.31, 1.83))) * cos(dot(surface, float2(2.13, -0.89)));
fibers *= 1.0 - saturate(length(fwidth(surface)) * 0.55);
return Tint.rgb * (0.93 + 0.055 * fibers);
"""

WEAVE_PATTERN = """
float2 uv = Position.xy;
float2 footprint = max(abs(ddx(uv)), abs(ddy(uv)));
float fibers = sin(uv.x * 2.9) * sin(uv.y * 2.75);
fibers *= 1.0 - saturate(max(footprint.x, footprint.y) * 0.48);
float2 chevron = frac(float2(uv.x + abs(frac(uv.y / 210.0) - 0.5) * 72.0, uv.y) / float2(160.0, 105.0));
float motif = smoothstep(0.39, 0.47, abs(chevron.x - 0.5));
return Tint.rgb * (0.87 + 0.055 * fibers + 0.12 * Pattern * motif);
"""

ROUGHNESS_DETAIL = """
float2 uv = float2(Position.x + Position.y * 0.74, Position.z + Position.y * 0.26);
float grain = sin(dot(uv, float2(0.91, 1.13))) * cos(dot(uv, float2(1.71, -0.72)));
return saturate(Base + grain * 0.065 * (1.0 - saturate(length(fwidth(uv)) * 0.48)));
"""


def override(settings, **properties):
    for name, value in properties.items():
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)


def add_roughness_detail(material, roughness):
    edit = ue.MaterialEditingLibrary
    position = edit.create_material_expression(material, ue.MaterialExpressionWorldPosition, -450, 385)
    base = edit.create_material_expression(material, ue.MaterialExpressionConstant, -450, 515)
    base.set_editor_property("r", roughness)
    noise = edit.create_material_expression(material, ue.MaterialExpressionCustom, -140, 370)
    inputs = []
    for key in ("Position", "Base"):
        item = ue.CustomInput()
        item.set_editor_property("input_name", key)
        inputs.append(item)
    noise.set_editor_property("inputs", inputs)
    noise.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT1)
    noise.set_editor_property("code", ROUGHNESS_DETAIL.strip())
    if not (edit.connect_material_expressions(position, "", noise, "Position")
            and edit.connect_material_expressions(base, "", noise, "Base")
            and edit.connect_material_property(noise, "", ue.MaterialProperty.MP_ROUGHNESS)):
        raise RuntimeError(f"Could not connect roughness detail on {material.get_path_name()}")


def make_material(assets, tools, name, code, roughness):
    path = f"{SURFACES}/{name}"
    material = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if not material:
        material = tools.create_asset(name, SURFACES, ue.Material, ue.MaterialFactoryNew())
    if not material:
        raise RuntimeError(f"Could not create {path}")

    edit = ue.MaterialEditingLibrary
    edit.delete_all_material_expressions(material)
    position = edit.create_material_expression(material, ue.MaterialExpressionWorldPosition, -450, -100)
    normal = edit.create_material_expression(material, ue.MaterialExpressionVertexNormalWS, -450, 0)
    tint = edit.create_material_expression(material, ue.MaterialExpressionVectorParameter, -450, 100)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", ue.LinearColor(0.35, 0.27, 0.20, 1))
    pattern = edit.create_material_expression(material, ue.MaterialExpressionScalarParameter, -450, 230)
    pattern.set_editor_property("parameter_name", "Pattern")
    detail = edit.create_material_expression(material, ue.MaterialExpressionCustom, -140, 0)
    names = ("Position", "Normal", "Tint", "Pattern")
    inputs = []
    for key in names:
        item = ue.CustomInput()
        item.set_editor_property("input_name", key)
        inputs.append(item)
    detail.set_editor_property("inputs", inputs)
    detail.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT3)
    detail.set_editor_property("code", code.strip())
    for expression, key in zip((position, normal, tint, pattern), names):
        if not edit.connect_material_expressions(expression, "", detail, key):
            raise RuntimeError(f"Could not connect {key} on {path}")

    if not edit.connect_material_property(detail, "", ue.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError(f"Could not connect Base Color on {path}")
    add_roughness_detail(material, roughness)
    edit.recompile_material(material)
    return material


def make_finish(assets, tools, parent, name, tint, pattern=0.0):
    path = f"{SURFACES}/{name}"
    instance = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if not instance:
        instance = tools.create_asset(name, SURFACES, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    if not instance:
        raise RuntimeError(f"Could not create {path}")
    edit = ue.MaterialEditingLibrary
    edit.set_material_instance_parent(instance, parent)
    edit.set_material_instance_vector_parameter_value(instance, "Tint", ue.LinearColor(*tint, 1))
    edit.set_material_instance_scalar_parameter_value(instance, "Pattern", pattern)
    edit.update_material_instance(instance)
    return instance


def apply_surfaces(assets, tools, mesh_actors):
    wall = make_material(assets, tools, "M_HousePaint", WALL_PATTERN, 0.88)
    wood = make_material(assets, tools, "M_HouseBoards", WOOD_PATTERN, 0.69)
    tile = make_material(assets, tools, "M_HouseTile", TILE_PATTERN, 0.60)
    carton = make_material(assets, tools, "M_CartonPaper", CARTON_PATTERN, 0.96)
    specs = {
        "M_Wall": (wall, "MI_WarmPlaster", (0.44, 0.36, 0.28), 0.0),
        "M_HallWall": (wall, "MI_SageWallpaper", (0.28, 0.32, 0.25), 1.0),
        "M_KidsWall": (wall, "MI_BlueWallpaper", (0.24, 0.36, 0.45), 1.1),
        "M_MasterWall": (wall, "MI_RoseWallpaper", (0.36, 0.25, 0.26), 0.86),
        "M_BathWall": (tile, "MI_BathWallTile", (0.40, 0.50, 0.46), 0.3),
        "M_Wood": (wood, "MI_HoneyOak", (0.30, 0.17, 0.075), 0.0),
        "M_KidsFloor": (wood, "MI_LightOak", (0.34, 0.22, 0.12), 0.0),
        "M_MasterFloor": (wood, "MI_WalnutBoards", (0.20, 0.104, 0.062), 0.0),
        "M_Tile": (tile, "MI_KitchenCeramic", (0.38, 0.41, 0.38), 0.65),
        "M_BathTile": (tile, "MI_BathCeramic", (0.27, 0.38, 0.37), 0.75),
        "Cereal box": (carton, "MI_CerealCarton", (0.30, 0.13, 0.048), 0.0),
        "Cereal box | stripe": (carton, "MI_CerealInk", (0.20, 0.044, 0.055), 0.0),
    }
    finishes = {
        key: make_finish(assets, tools, *spec) for key, spec in specs.items()
    }
    replacement_names = {spec[1] for spec in specs.values()}
    updated = 0
    for actor in mesh_actors:
        component = actor.static_mesh_component
        existing = component.get_material(0)
        label = actor.get_actor_label()
        key = existing.get_name() if existing else ""
        if label in ("Cereal box", "Cereal box | stripe"):
            key = label
        elif key in ("M_Wood", "M_Tile", "M_BathTile") and not label.lower().endswith("| floor"):
            continue
        if key in finishes:
            component.modify()
            component.set_material(0, finishes[key])
            updated += 1
        elif key in replacement_names:
            updated += 1
    if updated < 15:
        raise RuntimeError(f"Only {updated} house surfaces were identified")
    ue.log(f"House presentation: assigned {updated} wall, floor and carton finishes")
    return [wall, wood, tile, carton, *finishes.values()]


def static_couch_collision(assets, actor):
    component = actor.static_mesh_component
    mesh = component.static_mesh
    mesh_name = mesh.get_name().removesuffix("_House")
    path = f"{FURNITURE}/{mesh_name}_House"
    house_mesh = assets.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(mesh.get_path_name(), path)
    if not house_mesh:
        raise RuntimeError(f"Could not prepare couch geometry for {actor.get_actor_label()}")
    if not ue.HouseEditorTools.build_static_furniture_collision(house_mesh):
        raise RuntimeError(f"Could not build collision for {path}")
    actor.modify()
    component.modify()
    component.set_mobility(ue.ComponentMobility.STATIC)
    component.set_static_mesh(house_mesh)
    component.set_collision_profile_name("BlockAll")
    actor.set_actor_enable_collision(True)
    tags = list(actor.tags)
    if ue.Name("MantleSurface") not in tags:
        actor.tags = [*tags, ue.Name("MantleSurface")]
    return house_mesh


def fix_glass_nanite(actors):
    adjusted = {}
    for actor in actors:
        component = actor.static_mesh_component
        mesh = component.static_mesh
        if not mesh or not mesh.get_path_name().startswith("/Game/KenneyFurniture/"):
            continue
        if not any(m and m.get_name().lower() == "glass" for m in component.get_materials()):
            continue
        settings = mesh.get_editor_property("nanite_settings")
        if settings.get_editor_property("enabled"):
            settings.set_editor_property("enabled", False)
            mesh.modify()
            mesh.set_editor_property("nanite_settings", settings)
            adjusted[mesh.get_path_name()] = mesh
    ue.log(f"House presentation: switched {len(adjusted)} translucent meshes to conventional rendering")
    return list(adjusted.values())


def get_or_spawn(actors, by_label, cls, label, location, rotation):
    actor = by_label.get(label)
    if actor is None:
        actor = actors.spawn_actor_from_class(cls, location, rotation)
    if actor is None:
        raise RuntimeError(f"Could not create {label}")
    actor.modify()
    actor.set_actor_label(label)
    actor.set_actor_location_and_rotation(location, rotation, False, True)
    return actor


def tune_lighting(actors, by_label):
    sun = get_or_spawn(actors, by_label, ue.DirectionalLight, "Warm overhead light", ue.Vector(0, 0, 680),
                       ue.Rotator(pitch=-34.0, yaw=17.0))
    main_light = sun.get_component_by_class(ue.DirectionalLightComponent)
    main_light.modify()
    main_light.set_mobility(ue.ComponentMobility.MOVABLE)
    main_light.set_intensity(3.8)
    main_light.set_light_color(ue.LinearColor(1.0, 1.0, 1.0, 1.0))
    main_light.set_editor_property("use_temperature", True)
    main_light.set_temperature(5550.0)
    main_light.set_editor_property("light_source_angle", 4.4)
    main_light.set_editor_property("atmosphere_sun_light", True)
    main_light.set_editor_property("indirect_lighting_intensity", 1.24)

    sky = get_or_spawn(actors, by_label, ue.SkyLight, "Cool daylight skylight", ue.Vector(), ue.Rotator())
    sky_light = sky.get_component_by_class(ue.SkyLightComponent)
    sky_light.modify()
    sky_light.set_mobility(ue.ComponentMobility.MOVABLE)
    sky_light.set_editor_property("source_type", ue.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    daylight = ue.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap")
    sky_light.set_cubemap(daylight)
    sky_light.set_intensity(1.05)
    sky_light.set_light_color(ue.LinearColor(0.76, 0.87, 1.0, 1.0))
    sky_light.set_editor_property("cast_shadows", False)
    sky_atmosphere = get_or_spawn(actors, by_label, ue.SkyAtmosphere, "Afternoon sky", ue.Vector(), ue.Rotator())
    atmosphere = sky_atmosphere.get_component_by_class(ue.SkyAtmosphereComponent)
    atmosphere.modify()
    atmosphere.set_editor_property("sky_luminance_factor", ue.LinearColor(1.5, 1.65, 1.9, 1.0))

    def practical(cls, component_type, name, loc, target, lumens, reach, kelvin, shadows=False, max_draw=0.0):
        point = ue.Vector(*loc)
        rotation = ue.MathLibrary.find_look_at_rotation(point, ue.Vector(*target)) if target else ue.Rotator()
        item = get_or_spawn(actors, by_label, cls, name, point, rotation)
        light = item.get_component_by_class(component_type)
        light.modify()
        light.set_mobility(ue.ComponentMobility.MOVABLE)
        light.set_editor_property("intensity_units", ue.LightUnits.LUMENS)
        light.set_attenuation_radius(reach)
        light.set_intensity(lumens)
        light.set_editor_property("use_temperature", True)
        light.set_temperature(kelvin)
        light.set_editor_property("cast_shadows", shadows)
        light.set_editor_property("indirect_lighting_intensity", 1.10)
        if max_draw > 0.0:
            light.set_editor_property("max_draw_distance", max_draw)
            light.set_editor_property("max_distance_fade_range", 500.0)
        return light

    for name, loc, lumens, reach, kelvin, max_draw in (
        ("Living room fill", (-940, 190, 575), 3700, 1040, 3850, 0.0),
        ("Kitchen fill", (900, 210, 610), 3200, 1080, 4500, 0.0),
        ("Hallway fill", (100, 1740, 490), 2250, 920, 3600, 0.0),
        ("Hallway west sconce fill", (-1220, 1740, 373), 2350, 1000, 4450, 0.0),
        ("Hallway east sconce fill", (1320, 1735, 397), 2150, 940, 4250, 0.0),
        ("Kids room fill", (-1240, 2970, 500), 2950, 1040, 4050, 3200.0),
        ("Bathroom fill", (10, 3220, 520), 2450, 900, 4350, 3200.0),
        ("Master room fill", (1260, 3180, 505), 2900, 1100, 3700, 3200.0),
        ("Living floor lamp glow", (-1790, 660, 301), 720, 440, 2850, 2400.0),
        ("Living foreground fill", (-660, -400, 275), 560, 720, 6400, 3000.0),
        ("Living sofa fill", (-795, 680, 360), 1850, 980, 6200, 3200.0),
        ("Master bedside glow", (1770, 4150, 244), 390, 400, 2750, 2200.0),
    ):
        point = practical(ue.PointLight, ue.PointLightComponent, name, loc, None, lumens, reach, kelvin, False, max_draw)
        point.set_editor_property("source_radius", 42.0)
        point.set_editor_property("use_inverse_squared_falloff", True)

    for name, loc, target, lumens, reach, kelvin, width, height, shadows, max_draw in (
        ("Living window wash", (-1932, -520, 408), (-930, -425, 12), 3800, 1280, 5550, 280, 160, True, 0.0),
        ("Kitchen worktop glow", (1360, 435, 235), (1280, 325, 152), 620, 390, 3650, 235, 26, False, 2400.0),
        ("Television backwash", (-847, 1363, 210), (-847, 1420, 224), 38, 280, 7900, 215, 82, False, 2000.0),
    ):
        rect = practical(ue.RectLight, ue.RectLightComponent, name, loc, target, lumens, reach, kelvin, shadows, max_draw)
        rect.set_editor_property("source_width", width)
        rect.set_editor_property("source_height", height)

    spot = practical(ue.SpotLight, ue.SpotLightComponent, "Playpen warm accent", (-1350, 120, 505),
                     (-1730, 405, 105), 1150, 740, 3150, False, 2800.0)
    spot.set_inner_cone_angle(22.0)
    spot.set_outer_cone_angle(44.0)

    fog = get_or_spawn(actors, by_label, ue.ExponentialHeightFog, "House afternoon haze", ue.Vector(), ue.Rotator())
    haze = fog.get_component_by_class(ue.ExponentialHeightFogComponent)
    haze.modify()
    haze.set_editor_property("fog_density", 0.006)
    haze.set_editor_property("start_distance", 850.0)
    haze.set_editor_property("fog_max_opacity", 0.13)
    haze.set_editor_property("fog_inscattering_luminance", ue.LinearColor(0.42, 0.52, 0.68, 1.0))
    haze.set_editor_property("enable_volumetric_fog", False)

    grade = get_or_spawn(actors, by_label, ue.PostProcessVolume, "House Exposure and Contrast", ue.Vector(), ue.Rotator())
    grade.set_editor_property("unbound", True)
    settings = grade.get_editor_property("settings")
    settings.set_editor_property("override_dynamic_global_illumination_method", False)
    settings.set_editor_property("override_reflection_method", False)
    override(settings, auto_exposure_method=ue.AutoExposureMethod.AEM_HISTOGRAM,
             auto_exposure_min_brightness=-0.15, auto_exposure_max_brightness=0.95,
             auto_exposure_bias=0.40, auto_exposure_low_percent=55.0, auto_exposure_high_percent=82.0,
             auto_exposure_speed_up=2.4, auto_exposure_speed_down=1.4,
             lumen_scene_view_distance=8500.0,
             indirect_lighting_intensity=1.12, lumen_diffuse_color_boost=1.12, lumen_skylight_leaking=0.14,
             lumen_skylight_leaking_tint=ue.LinearColor(0.74, 0.85, 1.0, 1.0),
             ambient_cubemap_intensity=0.27, ambient_cubemap_tint=ue.LinearColor(0.80, 0.89, 1.0, 1.0),
             color_saturation=ue.Vector4(1.035, 1.025, 1.01, 1.0),
             bloom_intensity=0.18, lens_flare_intensity=0.0, vignette_intensity=0.045,
             ambient_occlusion_intensity=0.32, motion_blur_amount=0.0)
    settings.set_editor_property("ambient_cubemap", daylight)
    grade.set_editor_property("settings", settings)


def tune_menu_camera(actors, by_label):
    location = ue.Vector(*CAMERA_LOCATION)
    center = ue.Vector(*CAMERA_TARGET)
    rotation = ue.MathLibrary.find_look_at_rotation(location, center)
    camera = get_or_spawn(actors, by_label, ue.CameraActor, "Lobby Camera", location, rotation)
    camera.tags = [ue.Name("LobbyCamera")]
    component = camera.get_component_by_class(ue.CameraComponent)
    component.modify()
    component.set_editor_property("field_of_view", CAMERA_FOV)
    component.set_editor_property("constrain_aspect_ratio", False)
    component.set_editor_property("post_process_blend_weight", 1.0)
    settings = component.get_editor_property("post_process_settings")
    # Golden hour, for the menus only: the house keeps its own sun and grade in a round.
    override(settings, depth_of_field_enabled=True, depth_of_field_sensor_width=36.0,
             depth_of_field_focal_distance=900.0, depth_of_field_fstop=3.6,
             depth_of_field_min_fstop=1.2, vignette_intensity=0.16,
             white_temp=7300.0, color_saturation=ue.Vector4(1.16, 1.14, 1.12, 1.0),
             color_contrast=ue.Vector4(1.05, 1.05, 1.05, 1.0), color_gain=ue.Vector4(1.06, 1.01, 0.95, 1.0),
             color_offset_shadows=ue.Vector4(0.006, 0.0, 0.011, 0.0),
             bloom_intensity=0.32, lens_flare_intensity=0.0, motion_blur_amount=0.0)
    component.set_editor_property("post_process_settings", settings)


def dress_house(actors, by_label, assets, tools):
    scripts = str(Path(__file__).resolve().parent)
    if scripts not in sys.path:
        sys.path.insert(0, scripts)
    from expand_house_map import _compute_placement_transform

    def require_asset(path):
        asset = assets.load_asset(path)
        if not asset:
            raise RuntimeError(f"Missing house dressing asset {path}")
        return asset

    def decorative_mesh(label, mesh, location, rotation, scale, finish=None):
        item = get_or_spawn(actors, by_label, ue.StaticMeshActor, label, location, rotation)
        component = item.static_mesh_component
        component.modify()
        component.set_mobility(ue.ComponentMobility.STATIC)
        component.set_static_mesh(mesh)
        component.set_collision_profile_name("NoCollision")
        item.set_actor_enable_collision(False)
        item.set_actor_scale3d(scale)
        if finish:
            component.set_material(0, finish)
        return item

    cube = require_asset("/Engine/BasicShapes/Cube")
    trim = require_asset("/Game/House/Materials/Surfaces/MI_WarmPlaster")
    wood = require_asset("/Game/House/Materials/Surfaces/MI_HoneyOak")
    cold = require_asset("/Game/House/Materials/Surfaces/MI_BlueWallpaper")
    ink = require_asset("/Game/House/Materials/M_Ink")
    textile = make_material(assets, tools, "M_HouseTextile", WEAVE_PATTERN, 0.91)
    rug = make_finish(assets, tools, textile, "MI_LivingWovenRug", (0.31, 0.087, 0.109), 1.0)
    mat = make_finish(assets, tools, textile, "MI_KitchenWovenMat", (0.095, 0.24, 0.23), 0.8)
    for label, finish in (("Living room | rug", rug), ("Kitchen | mat", mat)):
        component = by_label[label].static_mesh_component
        component.modify()
        component.set_material(0, finish)

    upholstery_path = f"{SURFACES}/M_HouseUpholstery"
    upholstery = assets.load_asset(upholstery_path) if assets.does_asset_exist(upholstery_path) else None
    if not upholstery:
        sofa = by_label.get("Cute Couch") or by_label["Couch | frame"]
        original = sofa.static_mesh_component.get_material(0)
        upholstery = assets.duplicate_asset(original.get_path_name(), upholstery_path)
        if not upholstery:
            raise RuntimeError("Could not preserve the couch's color atlas for its upholstery finish")
        add_roughness_detail(upholstery, 0.84)
        ue.MaterialEditingLibrary.recompile_material(upholstery)
    for label in ("Cute Couch", "Master Love Seat"):
        if label not in by_label:
            continue
        component = by_label[label].static_mesh_component
        component.modify()
        component.set_material(0, upholstery)

    def trim_box(label, location, size, material):
        return decorative_mesh(label, cube, ue.Vector(*location), ue.Rotator(), ue.Vector(*size) / 100.0, material)

    for side, x, inward, center_y in (("Living", -1938, 1, -520), ("Kitchen", 1948, -1, -460)):
        trim_box(f"{side} window | surround", (x, center_y, 404), (9, 430, 257), trim)
        px = x + inward * 6
        trim_box(f"{side} window | blue glass", (px, center_y, 404), (5, 392, 217), cold)
        for rise in (-1, 1):
            trim_box(f"{side} window | mullion {rise}", (px + inward * 4, center_y + rise * 65, 404), (8, 10, 218), wood)
        trim_box(f"{side} window | sash", (px + inward * 4, center_y, 390), (8, 392, 10), wood)
        trim_box(f"{side} window | sill", (px + inward * 9, center_y, 281), (36, 454, 13), wood)

    for name, loc, size in (
        ("Living baseboard west", (-1932, 0, 17), (17, 2815, 34)),
        ("Kitchen baseboard east", (1942, 0, 17), (17, 2815, 34)),
        ("Living baseboard rear", (-1210, 1425, 17), (1370, 17, 34)),
        ("Kitchen baseboard rear", (1300, 1425, 17), (1140, 17, 34)),
        ("Hall pictures shelf", (-1280, 1988, 274), (780, 40, 14)),
        ("Counter lamp valance", (1380, 520, 622), (338, 28, 25)),
    ):
        trim_box(name, loc, size, wood)

    for name, loc in (("Living hall switch", (-472, 1425, 244)), ("Kitchen hall switch", (728, 1425, 244)),
                      ("Kids room switch", (-1496, 1995, 244)), ("Master room switch", (1549, 1995, 244))):
        trim_box(name + " | plate", loc, (24, 8, 37), trim)
        trim_box(name + " | rocker", (loc[0], loc[1] - 6, loc[2]), (12, 5, 17), ink)

    cute = "/Game/Cute_Furniture_Free/Static_Meshes"
    for label, path, xy, bottom, height, yaw in (
        ("Kitchen recipe sheet", "Decorations/SM_Paper_02", (1095, 260), 451, 8, 19),
        ("Kitchen wall cabinet", "Kitchen/SM_Kitchen_D_06", (1636, 534), 602, 178, -90),
        ("Kids half-built airplane", "Decorations/SM_Toy_02", (-820, 2678), 212, 47, -32),
        ("Kids toy-bin surprise", "Decorations/SM_Toy_03", (-1786, 3380), 92, 41, 4),
        ("Kids homework pages", "Decorations/SM_Paper_02", (-765, 2815), 212, 7, 158),
        ("Kids guitar corner", "Decorations/SM_Guitar_01", (-1890, 4045), 0, 162, 90),
        ("Master reading book", "Decorations/SM_Book_08", (1150, 2650), 165, 31, 37),
    ):
        mesh = require_asset(f"{cute}/{path}")
        bounds = mesh.get_bounding_box()
        placement = _compute_placement_transform(
            (bounds.min.x, bounds.min.y, bounds.min.z), (bounds.max.x, bounds.max.y, bounds.max.z),
            xy, bottom, height, yaw)
        decorative_mesh(label, mesh, *placement)

    ue.log("House presentation: woven rugs, upholstery, window trim, switches and reused room props")
    return [textile, rug, mat, upholstery]


def main(camera_only=False):
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    tools = ue.AssetToolsHelpers.get_asset_tools()
    if not levels.load_level(MAP):
        raise RuntimeError(f"Could not open {MAP}")
    level_actors = actors.get_all_level_actors()
    by_label = {actor.get_actor_label(): actor for actor in level_actors}
    if camera_only:
        tune_menu_camera(actors, by_label)
        if not levels.save_current_level():
            raise RuntimeError(f"Could not save lobby camera in {MAP}")
        ue.log("House presentation: saved low-eye-level lobby camera")
        return
    mesh_actors = [actor for actor in level_actors if isinstance(actor, ue.StaticMeshActor)]
    new_assets = apply_surfaces(assets, tools, mesh_actors)
    new_assets.extend(fix_glass_nanite(mesh_actors))
    for actor in mesh_actors:
        if actor.get_actor_label().startswith("Couch | "):
            actor.modify()
            actor.set_actor_enable_collision(False)
            actor.static_mesh_component.set_collision_profile_name("NoCollision")
    for label in ("Cute Couch", "Master Love Seat"):
        if label in by_label:
            new_assets.append(static_couch_collision(assets, by_label[label]))
    tune_lighting(actors, by_label)
    tune_menu_camera(actors, by_label)
    new_assets.extend(dress_house(actors, by_label, assets, tools))
    apply_furniture_layout(actors, assets)
    for asset in new_assets:
        if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {asset.get_path_name()}")
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log("House presentation: saved map, couch collision and material assets")


if __name__ == "__main__":
    main()
