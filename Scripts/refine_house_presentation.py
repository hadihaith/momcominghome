import unreal as ue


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


def override(settings, **properties):
    for name, value in properties.items():
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)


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

    matte = edit.create_material_expression(material, ue.MaterialExpressionConstant, -140, 220)
    matte.set_editor_property("r", roughness)
    if not edit.connect_material_property(detail, "", ue.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError(f"Could not connect Base Color on {path}")
    if not edit.connect_material_property(matte, "", ue.MaterialProperty.MP_ROUGHNESS):
        raise RuntimeError(f"Could not connect Roughness on {path}")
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
        "M_Wall": (wall, "MI_WarmPlaster", (0.38, 0.28, 0.20), 0.0),
        "M_HallWall": (wall, "MI_SageWallpaper", (0.28, 0.32, 0.25), 1.0),
        "M_KidsWall": (wall, "MI_BlueWallpaper", (0.24, 0.36, 0.45), 1.1),
        "M_MasterWall": (wall, "MI_RoseWallpaper", (0.36, 0.25, 0.26), 0.86),
        "M_BathWall": (tile, "MI_BathWallTile", (0.40, 0.50, 0.46), 0.3),
        "M_Wood": (wood, "MI_HoneyOak", (0.24, 0.13, 0.066), 0.0),
        "M_KidsFloor": (wood, "MI_LightOak", (0.34, 0.22, 0.12), 0.0),
        "M_MasterFloor": (wood, "MI_WalnutBoards", (0.20, 0.104, 0.062), 0.0),
        "M_Tile": (tile, "MI_KitchenCeramic", (0.29, 0.33, 0.31), 1.0),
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
    main_light = by_label["Warm overhead light"].get_component_by_class(ue.DirectionalLightComponent)
    main_light.modify()
    main_light.set_mobility(ue.ComponentMobility.MOVABLE)
    main_light.set_intensity(2.05)
    main_light.set_light_color(ue.LinearColor(1.0, 0.92, 0.81))
    main_light.set_editor_property("light_source_angle", 3.2)
    main_light.set_editor_property("contact_shadow_length", 0.055)

    rooms = {
        "Living room fill": ((-1050, -190, 755), 318, 1840, (1.0, 0.83, 0.68)),
        "Kitchen fill": ((1120, 800, 812), 188, 1630, (0.85, 0.91, 1.0)),
        "Hallway fill": ((-70, 1735, 570), 146, 1220, (1.0, 0.89, 0.76)),
        "Kids room fill": ((-1240, 2900, 610), 215, 1540, (0.80, 0.93, 1.0)),
        "Bathroom fill": ((75, 3220, 580), 135, 1280, (0.86, 0.96, 1.0)),
        "Master room fill": ((1350, 3000, 610), 212, 1620, (1.0, 0.83, 0.72)),
    }
    for label, (loc, intensity, reach, color) in rooms.items():
        actor = by_label[label]
        actor.modify()
        light = actor.get_component_by_class(ue.PointLightComponent)
        light.modify()
        light.set_mobility(ue.ComponentMobility.MOVABLE)
        actor.set_actor_location(ue.Vector(*loc), False, True)
        light.set_editor_property("attenuation_radius", reach)
        light.set_editor_property("source_radius", 38.0)
        light.set_editor_property("cast_shadows", True)
        light.set_intensity(intensity)
        light.set_light_color(ue.LinearColor(*color))

    grade = get_or_spawn(actors, by_label, ue.PostProcessVolume, "House Exposure and Contrast", ue.Vector(), ue.Rotator())
    grade.set_editor_property("unbound", True)
    settings = grade.get_editor_property("settings")
    override(settings, auto_exposure_method=ue.AutoExposureMethod.AEM_MANUAL,
             auto_exposure_apply_physical_camera_exposure=False, auto_exposure_bias=-0.33,
             bloom_intensity=0.10, lens_flare_intensity=0.0, vignette_intensity=0.10,
             ambient_occlusion_intensity=0.65, motion_blur_amount=0.12)
    grade.set_editor_property("settings", settings)


def tune_menu_camera(actors, by_label):
    location = ue.Vector(-206, -850, 197)
    center = ue.Vector(-510, 925, 192)
    rotation = ue.MathLibrary.find_look_at_rotation(location, center)
    camera = get_or_spawn(actors, by_label, ue.CameraActor, "Lobby Camera", location, rotation)
    camera.tags = [ue.Name("LobbyCamera")]
    component = camera.get_component_by_class(ue.CameraComponent)
    component.modify()
    component.set_editor_property("field_of_view", 64.0)
    component.set_editor_property("constrain_aspect_ratio", False)
    component.set_editor_property("post_process_blend_weight", 1.0)
    settings = component.get_editor_property("post_process_settings")
    override(settings, depth_of_field_enabled=True, depth_of_field_sensor_width=36.0,
             depth_of_field_focal_distance=1375.0, depth_of_field_fstop=1.6,
             depth_of_field_min_fstop=1.2, vignette_intensity=0.11,
             bloom_intensity=0.13, lens_flare_intensity=0.0, motion_blur_amount=0.0)
    component.set_editor_property("post_process_settings", settings)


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
    for actor in mesh_actors:
        if actor.get_actor_label().startswith("Couch | "):
            actor.modify()
            actor.set_actor_enable_collision(False)
            actor.static_mesh_component.set_collision_profile_name("NoCollision")
    for label in ("Cute Couch", "Master Love Seat"):
        new_assets.append(static_couch_collision(assets, by_label[label]))
    tune_lighting(actors, by_label)
    tune_menu_camera(actors, by_label)
    for asset in new_assets:
        if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {asset.get_path_name()}")
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log("House presentation: saved map, couch collision and material assets")


if __name__ == "__main__":
    main()
