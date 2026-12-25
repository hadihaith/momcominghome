"""Place the house mischief and chaos event markers in /Game/House/L_House.

Creates M_Mischief (the painted-plastic material everything uses), M_HouseGlow (the glow laid over pajamas in a power
outage and over the slipper in Bedtime Overdrive), six AHouseAppliance actors, and TargetPoint
markers the game mode draws from every round: one bucket marker per room, and toy markers in doorways and hallways.
The chaos markers say where "The floor is Lego", the candy piñata and the ringing phone can turn up. Snack markers are the Sugar Rush stash and
decoy markers are where a loose plushie can lie. Five of the cookie jar markers are used in every Cookie Heist.
Everything placed is tagged `Mischief` and is rebuilt from scratch on every run. Run it after
build_yard_and_basement.py, create_comedy_audio.py and create_emotes.py:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/place_mischief.py -AllowCommandletRendering

The run fails if a bucket or appliance is so close to a hiding spot that E could mean either. Collision cannot be
traced from a commandlet, so the MomsSlipper.ListenServer.Round test checks that every marker has clear floor around it.
"""
import unreal as ue

MAP = "/Game/House/L_House"
TAG = "Mischief"
FOLDER = "House Mischief"
MATERIAL = "/Game/House/Materials/M_Mischief"
GLOW = "/Game/House/Materials/M_HouseGlow"
BABY_TEXTURE = "/Game/House/Characters/Baby/BabyDiapered/Textures/rig_basecolor"
UP, TREEHOUSE, BASEMENT = 700.0, 420.0, -640.0

# name, kind, location, yaw (the front faces +X), interact offset in the actor's own space
APPLIANCES = (
    ("TV", "TELEVISION", (-847.0, 1422.3, 221.0), -90.0, (163.0, 0.0, -88.0)),
    ("Blender", "BLENDER", (1450.0, -700.0, 128.0), -90.0, (0.0, 0.0, 100.0)),
    ("Bathroom Faucet", "FAUCET", (478.0, 2920.0, 205.0), 180.0, (75.0, 0.0, 0.0)),
    ("Boombox", "RADIO", (-560.0, 1955.0, UP + 100.0), -90.0, (50.0, 0.0, 20.0)),
    ("Vacuum", "VACUUM", (1860.0, 2800.0, UP), 180.0, (10.0, 0.0, 90.0)),
    ("Basement Washer", "WASHER", (1100.0, 3585.0, BASEMENT), -90.0, (95.0, 0.0, 85.0)),
)

BUCKETS = (
    ("Living room", -1200, -720, 0), ("Kitchen", 620, 1180, 0), ("Hallway", 1450, 1640, 0), ("Stair foyer", -2140, 2110, 0),
    ("Kids bedroom", -1650, 2540, 0), ("Bathroom", -150, 3150, 0), ("Master bedroom", 1080, 3280, 0),
    ("Playroom", -1350, 2650, UP), ("Upstairs bathroom", 150, 3300, UP), ("Master suite", 1250, 2800, UP), ("Gallery", 1650, 1650, UP),
    ("Backyard", 3500, 60, 0), ("Garage", 2680, 2960, 0), ("Laundry room", 1760, 2860, BASEMENT), ("Balcony", 3600, 1760, UP),
)

TOYS = (
    ("Kitchen hall door", 560, 1480, 0), ("Living hall door", -170, 1480, 0), ("Hallway west", -900, 1720, 0),
    ("Kids bedroom door", -1190, 2070, 0), ("Bathroom door", 110, 2060, 0), ("Master door", 1240, 2060, 0),
    ("Stair hall door", -1990, 1850, 0), ("Living and kitchen opening", 60, -480, 0),
    ("Stair landing", -3060, 1940, 350), ("Gallery west", -1900, 1750, UP), ("Playroom door", -1310, 2070, UP),
    ("Playroom and bathroom door", -550, 3610, UP), ("Upstairs bathroom door", -10, 2070, UP),
    ("Bathroom and suite door", 650, 3610, UP), ("Master suite door", 1360, 2070, UP), ("Gallery middle", 300, 1700, UP),
    ("Back door", 1880, 800, 0), ("Garage hall door", 2140, 1750, 0), ("Garage side door", 2690, 1390, 0), ("Balcony door", 2140, 1750, UP),
    ("Top of the treehouse ramp", 4680, 330, TREEHOUSE), ("Laundry and storage door", 2050, 2390, BASEMENT),
)
# The stair landing always gets a patch; the rest are drawn from the hallways.
CHAOS_LANDING = (("Stair landing", -3060, 1940, 350),)
CHAOS_LEGO = (
    ("Hallway west", -1500, 1740, 0), ("Hallway middle", -420, 1760, 0), ("Hallway center", 420, 1740, 0), ("Hallway east", 1500, 1740, 0),
    ("Stair foyer", -2200, 1800, 0), ("Gallery west", -1450, 1720, UP), ("Gallery middle", -200, 1720, UP), ("Gallery east", 1050, 1700, UP),
    ("Patio", 2330, 900, 0), ("Garage", 2500, 1780, 0), ("Laundry room", 1500, 2400, BASEMENT),
)
CHAOS_CANDY = (("By the playpen", -1330, 470, 0),)
CHAOS_PHONE = (
    ("Living room", -1050, -980, 0), ("Kitchen", 620, 1010, 0), ("Hallway", 1620, 1640, 0), ("Kids bedroom", -1480, 2480, 0),
    ("Bathroom", -150, 3330, 0), ("Master bedroom", 1080, 3100, 0), ("Playroom", -1180, 2650, UP), ("Upstairs bathroom", 150, 3480, UP),
    ("Master suite", 1250, 2980, UP), ("Gallery", -1100, 1650, UP),
    ("Patio", 2330, 650, 0), ("Garage", 3950, 3050, 0), ("Storage room", 2650, 2080, BASEMENT), ("Balcony", 2400, 1650, UP),
)
# Snack markers sit on the surface itself. Every one is close enough to grab from the floor.
SNACKS = (
    ("Kitchen counter", 1290, 238, 149), ("Living room coffee table", -850, 160, 73), ("Living room side table", -1190, 1325, 99),
    ("Kids bedroom desk", -745, 2818, 130), ("Master bedroom coffee table", 1210, 2682, 72),
    ("Playroom desk", -705, 2620, UP + 128), ("Master suite dresser", 1865, 2620, UP + 120), ("Upstairs bathroom floor", 250, 2950, UP + 1),
    ("Patio table", 2765, 975, 129), ("Garage workbench", 3720, 3575, 125), ("Balcony coffee table", 2900, 1825, UP + 59),
)
DECOYS = (
    ("Living room", -620, -1050, 0), ("Kids bedroom", -1600, 2960, 0), ("Master bedroom", 1400, 3200, 0),
    ("Playroom", -1480, 2940, UP), ("Master suite", 1500, 2960, UP),
    ("Backyard", 3050, -900, 0), ("Garage", 2400, 2850, 0), ("Storage room", 2420, 2900, BASEMENT),
)
COOKIE_JARS = (
    ("Living room", -550, 805, 0), ("Kitchen", 1185, -500, 0), ("Hallway", 170, 1770, 0), ("Kids bedroom", -1355, 3000, 0),
    ("Bathroom", 200, 3045, 0), ("Master bedroom", 1420, 2325, 0),
    ("Playroom", -1315, 3630, UP), ("Upstairs bathroom", -210, 2505, UP), ("Master suite", 1710, 3135, UP),
    ("Backyard", 2600, -600, 0), ("Garage", 4050, 2620, 0), ("Laundry room", 1780, 2330, BASEMENT),
)
# Reach of a hiding spot (245) and a bucket (200), with a little room for both prompts to be unambiguous.
SPOT_CLEARANCE = 260.0

ASSETS = ue.EditorAssetLibrary
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)


def build_material():
    """Glossy toy plastic with a Color and a Glow, usable on instanced meshes.

    Left alone once it exists: the mischief classes load it at startup, and the engine will not clear a material
    that native code holds. Delete the asset to rebuild it.
    """
    if ASSETS.does_asset_exist(MATERIAL):
        return
    edit = ue.MaterialEditingLibrary
    folder, name = MATERIAL.rsplit("/", 1)
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    color = edit.create_material_expression(material, ue.MaterialExpressionVectorParameter, -520, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", ue.LinearColor(1.0, 1.0, 1.0, 1.0))
    edit.connect_material_property(color, "", ue.MaterialProperty.MP_BASE_COLOR)
    glow = edit.create_material_expression(material, ue.MaterialExpressionScalarParameter, -520, 260)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.0)
    emissive = edit.create_material_expression(material, ue.MaterialExpressionMultiply, -240, 180)
    edit.connect_material_expressions(color, "", emissive, "A")
    edit.connect_material_expressions(glow, "", emissive, "B")
    edit.connect_material_property(emissive, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    for value, target, y in ((0.28, ue.MaterialProperty.MP_ROUGHNESS, 420), (0.5, ue.MaterialProperty.MP_SPECULAR, 520)):
        scalar = edit.create_material_expression(material, ue.MaterialExpressionConstant, -240, y)
        scalar.set_editor_property("r", value)
        edit.connect_material_property(scalar, "", target)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    edit.recompile_material(material)
    if not ASSETS.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {MATERIAL}")


def build_glow():
    """Additive glow with a soft rim. ClothOnly keeps it to the pajamas, the only part of the baby greener than it is red."""
    if ASSETS.does_asset_exist(GLOW):
        return
    edit = ue.MaterialEditingLibrary
    folder, name = GLOW.rsplit("/", 1)
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("used_with_skeletal_mesh", True)

    def node(kind, x, y, **properties):
        made = edit.create_material_expression(material, kind, x, y)
        for key, value in properties.items():
            made.set_editor_property(key, value)
        return made

    def link(a, output, b, socket):
        edit.connect_material_expressions(a, output, b, socket)

    color = node(ue.MaterialExpressionVectorParameter, -700, 0, parameter_name="Color", default_value=ue.LinearColor(1, 1, 1, 1))
    strength = node(ue.MaterialExpressionScalarParameter, -700, 200, parameter_name="Strength", default_value=1.0)
    cloth_only = node(ue.MaterialExpressionScalarParameter, -700, 600, parameter_name="ClothOnly", default_value=0.0)
    cloth = node(ue.MaterialExpressionTextureSampleParameter2D, -1300, 400, parameter_name="Cloth", texture=ASSETS.load_asset(BABY_TEXTURE))
    greener = node(ue.MaterialExpressionSubtract, -1080, 400)
    link(cloth, "G", greener, "A")
    link(cloth, "R", greener, "B")
    steep = node(ue.MaterialExpressionMultiply, -900, 400, const_b=12.0)
    link(greener, "", steep, "A")
    mask = node(ue.MaterialExpressionSaturate, -700, 400)
    link(steep, "", mask, "")
    chosen = node(ue.MaterialExpressionLinearInterpolate, -520, 400, const_a=1.0)
    link(mask, "", chosen, "B")
    link(cloth_only, "", chosen, "Alpha")
    rim = node(ue.MaterialExpressionFresnel, -700, 800, exponent=2.2, base_reflect_fraction=0.28)
    total = color
    for index, factor in enumerate((strength, chosen, rim)):
        product = node(ue.MaterialExpressionMultiply, -340 + 110 * index, 100)
        link(total, "", product, "A")
        link(factor, "", product, "B")
        total = product
    edit.connect_material_property(total, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(material)
    if not ASSETS.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {GLOW}")


def distance(a, b):
    return ((a.x - b.x) ** 2 + (a.y - b.y) ** 2 + (a.z - b.z) ** 2) ** 0.5


def tag(actor, label, *extra):
    actor.set_actor_label(label)
    actor.set_folder_path(FOLDER)
    actor.tags = [ue.Name(TAG), *(ue.Name(t) for t in extra)]
    return actor


def main():
    build_material()
    build_glow()
    if not LEVELS.load_level(MAP):
        raise RuntimeError(f"Could not load {MAP}")
    spots = []
    for actor in ACTORS.get_all_level_actors():
        if actor.actor_has_tag(TAG):
            ACTORS.destroy_actor(actor)
        elif isinstance(actor, ue.HouseSpot):
            spots.append((actor.get_editor_property("spot_name"), actor.get_actor_location(),
                          actor.get_actor_transform().transform_location(actor.get_editor_property("exit_offset"))))

    def check_spots(name, point):
        for spot, inside, outside in spots:
            nearest = min(distance(point, inside), distance(point, outside))
            if nearest < SPOT_CLEARANCE:
                raise RuntimeError(f"Mischief: '{name}' is {nearest:.0f} cm from the hiding spot '{spot}'")

    for name, kind, location, yaw, offset in APPLIANCES:
        appliance = tag(ACTORS.spawn_actor_from_class(ue.HouseAppliance, ue.Vector(*location), ue.Rotator(yaw=yaw)), f"Noisy {name}")
        appliance.set_editor_property("kind", getattr(ue.HouseApplianceKind, kind))
        appliance.set_editor_property("appliance_name", name)
        appliance.set_editor_property("interact_offset", ue.Vector(*offset))
        check_spots(name, appliance.get_actor_transform().transform_location(ue.Vector(*offset)))

    for group, marker in ((BUCKETS, "MischiefBucket"), (TOYS, "MischiefToy"), (CHAOS_LANDING, "ChaosLanding"), (CHAOS_LEGO, "ChaosLego"),
                          (CHAOS_CANDY, "ChaosCandy"), (CHAOS_PHONE, "ChaosPhone"),
                          (SNACKS, "SnackStash"), (DECOYS, "DecoyPlushie"), (COOKIE_JARS, "CookieJar")):
        for name, x, y, z in group:
            floor = ue.Vector(x, y, z)
            if marker in ("MischiefBucket", "ChaosPhone", "CookieJar"):
                check_spots(name, floor + ue.Vector(0, 0, 24.0))
            tag(ACTORS.spawn_actor_from_class(ue.TargetPoint, floor, ue.Rotator()), f"{marker} | {name}", marker)

    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log_warning(f"MISCHIEF: {len(APPLIANCES)} appliances, {len(BUCKETS)} bucket points, {len(TOYS)} toy points, "
                   f"{len(CHAOS_LANDING) + len(CHAOS_LEGO)} Lego floor points, {len(CHAOS_PHONE)} phone points, "
                   f"{len(SNACKS)} snack points, {len(DECOYS)} decoy points, {len(COOKIE_JARS)} cookie jar points")


if __name__ == "__main__":
    main()
