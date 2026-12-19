"""Furniture proportions and living-room layout shared by the level passes."""

import math

import unreal as ue

from expand_house_map import _compute_placement_transform

CAGE_LOCATION = (-1690, 740, 0)
# Close enough to read the faces in AHouseLobbyStage, with the sofa, coffee table and playpen right of the menu.
CAMERA_LOCATION = (-700, -620, 215)
CAMERA_TARGET = (-825, 573, 68)
CAMERA_FOV = 70.0
SOFA_SPOT = (-1050, 390, 57)

CUTE = "/Game/Cute_Furniture_Free/Static_Meshes"
CUBE = "/Engine/BasicShapes/Cube"
CYLINDER = "/Engine/BasicShapes/Cylinder"


def resize_group(items, xy, height, width=None, depth=None, floor=0.0):
    if not items:
        return
    bounds = [actor.get_actor_bounds(False) for actor in items]
    low = ue.Vector(*(min(getattr(c, k) - getattr(e, k) for c, e in bounds) for k in ("x", "y", "z")))
    high = ue.Vector(*(max(getattr(c, k) + getattr(e, k) for c, e in bounds) for k in ("x", "y", "z")))
    center = (low + high) * 0.5
    source = ue.Vector(center.x, center.y, low.z)
    destination = ue.Vector(*(xy or (center.x, center.y)), floor)
    size = high - low
    z = height / max(size.z, 0.01)
    x = width / size.x if width else z
    y = depth / size.y if depth else x
    for actor in items:
        actor.modify()
        delta = actor.get_actor_location() - source
        scale = actor.get_actor_scale3d()
        yaw = math.radians(actor.get_actor_rotation().yaw)
        cosine, sine = abs(math.cos(yaw)), abs(math.sin(yaw))
        actor.set_actor_scale3d(ue.Vector(
            scale.x * math.hypot(x * cosine, y * sine),
            scale.y * math.hypot(x * sine, y * cosine), scale.z * z))
        actor.set_actor_location(destination + ue.Vector(delta.x * x, delta.y * y, delta.z * z), False, True)


def apply(actors, assets):
    by_label = {}
    for actor in actors.get_all_level_actors():
        by_label.setdefault(actor.get_actor_label(), []).append(actor)

    def group(*names):
        return [actor for name in names for label, entries in by_label.items()
                if label == name or label.startswith(name + " | Part ")
                for actor in entries if isinstance(actor, ue.StaticMeshActor)]

    def only(label, cls):
        return next((actor for actor in by_label.get(label, ()) if isinstance(actor, cls)), None)

    def relocate(label, cls, point):
        actor = only(label, cls)
        if actor:
            actor.modify()
            actor.set_actor_location(ue.Vector(*point), False, True)
        return actor

    def spawn(label, cls, point, rotation):
        actor = only(label, cls)
        if not actor:
            actor = actors.spawn_actor_from_class(cls, point, rotation)
            if not actor:
                raise RuntimeError(f"Could not place {label}")
            actor.set_actor_label(label)
            actor.set_folder_path("Living Room")
            by_label.setdefault(label, []).append(actor)
        actor.modify()
        actor.set_actor_location_and_rotation(point, rotation, False, True)
        return actor

    def load(path):
        asset = assets.load_asset(path)
        if not asset:
            raise RuntimeError(f"Missing furniture asset {path}")
        return asset

    def material(name):
        path = f"/Game/House/Materials/{name}"
        return assets.load_asset(path) if assets.does_asset_exist(path) else load(f"/Game/House/Materials/Surfaces/{name}")

    def profile(item, collision):
        item.static_mesh_component.modify()
        item.static_mesh_component.set_collision_profile_name("BlockAll" if collision else "NoCollision")
        item.set_actor_enable_collision(collision)

    def throwable_mesh(source):
        directory = "/Game/House/Furniture/Throwables"
        path = f"{directory}/{source.get_name()}_Throwable"
        if assets.does_asset_exist(path):
            return load(path)
        assets.make_directory(directory)
        mesh = assets.duplicate_asset(source.get_path_name(), path)
        if not mesh:
            raise RuntimeError(f"Could not create simple physics mesh {path}")
        editor = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
        if editor.get_simple_collision_count(mesh) == 0:
            editor.add_simple_collisions(mesh, ue.ScriptCollisionShapeType.BOX)
        if editor.get_simple_collision_count(mesh) == 0:
            raise RuntimeError(f"No simple physics shape for {path}")
        body = mesh.get_editor_property("body_setup")
        body.set_editor_property("collision_trace_flag", ue.CollisionTraceFlag.CTF_USE_SIMPLE_AND_COMPLEX)
        if not assets.save_loaded_asset(mesh, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save physics mesh {path}")
        return mesh

    def box(label, pos, size, finish=None, *, blocking=False, mantle=False, shape=CUBE):
        item = spawn(label, ue.StaticMeshActor, ue.Vector(*pos), ue.Rotator())
        item.static_mesh_component.set_static_mesh(load(shape))
        item.set_actor_scale3d(ue.Vector(*size) / 100.0)
        profile(item, blocking)
        item.set_actor_hidden_in_game(finish is None)
        item.tags = [ue.Name("MantleSurface")] if mantle else []
        if finish:
            item.static_mesh_component.set_material(0, material(finish))
        return item

    def prop(label, mesh_path, xy, floor, height, yaw=0, dimensions=None, throwable=False):
        mesh = load(f"{CUTE}/{mesh_path}")
        if throwable:
            mesh = throwable_mesh(mesh)
        bounds = mesh.get_bounding_box()
        location, rotation, scale = _compute_placement_transform(
            (bounds.min.x, bounds.min.y, bounds.min.z), (bounds.max.x, bounds.max.y, bounds.max.z),
            xy, floor, height, yaw, dimensions)
        item = spawn(label, ue.HouseProp if throwable else ue.StaticMeshActor, location, rotation)
        component = item.get_editor_property("mesh") if throwable else item.static_mesh_component
        component.modify()
        component.set_static_mesh(mesh)
        if component.get_num_materials() and mesh.get_material(0):
            component.set_material(0, mesh.get_material(0))
        item.set_actor_scale3d(scale)
        if throwable:
            item.set_editor_property("prop_name", label)
            if not item.actor_has_tag("SmallThrowable"):
                item.tags = [*item.tags, ue.Name("SmallThrowable")]
        else:
            profile(item, False)
        return item

    def spot(label, point, yaw, extent, exit_offset):
        item = only(label, ue.HouseSpot)
        existing = item is not None
        item = spawn(label, ue.HouseSpot, ue.Vector(*point), ue.Rotator(yaw=yaw))
        item.set_editor_property("exit_offset", ue.Vector(*exit_offset))
        item.get_editor_property("hit_box").set_editor_property("box_extent", ue.Vector(*extent))
        if not existing:
            item.set_editor_property("spot_name", label)
            item.set_editor_property("voice", ue.HouseVoice.MUFFLED)

    def retire(*labels):
        for label in labels:
            for item in group(label):
                item.modify()
                item.set_is_temporarily_hidden_in_editor(True)
                item.set_actor_hidden_in_game(True)
                profile(item, False)
                item.tags = [tag for tag in item.tags if str(tag) != "MantleSurface"]

    def furniture(labels, height, xy=None, width=None, depth=None, floor=0):
        resize_group(group(*labels), xy, height, width, depth, floor)

    # The seating island leaves the playpen gate and the hall approach outside its chase loop.
    furniture(("Living room | rug",), 3, (-858, 338), 830, 830, 0.35)
    for item in group("Living room | rug", "Kitchen | mat", "Kids Bedroom | Play Rug", "Master Bedroom | Rug"):
        profile(item, False)
    couch = group("Cute Couch")
    if couch:
        resize_group(couch, (-870, 520), 150, 470, 174)
        for item in couch:
            profile(item, False)
            item.tags = [tag for tag in item.tags if str(tag) != "MantleSurface"]
        retire("Living sofa | upholstery", "Living sofa | upholstery back")
    else:
        box("Living sofa | upholstery", (-870, 517, 38), (470, 170, 76), "M_Ink")
        box("Living sofa | upholstery back", (-870, 583, 111), (470, 40, 78), "M_Ink")
    retire("Couch | frame", "Couch | apron", "Couch | cushion", "Couch | back", "Couch | arm")
    box("Living sofa | seat collision", (-870, 513, 37), (460, 150, 74), blocking=True, mantle=True)
    box("Living sofa | back collision", (-870, 583, 75), (460, 42, 150), blocking=True, mantle=True)
    for side, x in (("west", -1080), ("east", -660)):
        box(f"Living sofa | {side} arm collision", (x, 514, 50), (38, 147, 100), blocking=True, mantle=True)

    coffee = group("Cute Coffee Table")
    resize_group(coffee, (-880, 185), 72, 316, 157)
    for item in coffee:
        profile(item, False)
    retire("Coffee table | top", "Coffee table | leg", "Coffee table | step", "Book stack")
    box("Living coffee table | top", (-880, 185, 52), (315, 155, 40),
        None if coffee else "M_Wood", blocking=True, mantle=True, shape=CYLINDER)
    if coffee:
        box("Living coffee table | apron", (-880, 185, 48), (287, 134, 27), "M_Wood", shape=CYLINDER)
    for i, (x, y) in enumerate(((-1013, 130), (-747, 130), (-1013, 240), (-747, 240)), 1):
        box(f"Living coffee table | leg {i}", (x, y, 30), (15, 15, 60),
            None if coffee else "M_Wood", blocking=True)
    retire("Cute Books", "Cute Console")
    furniture(("Cute Armchair",), 145, (-492, 365), 205, 205)
    if not group("Cute Armchair"):
        box("Living accent chair | upholstery", (-492, 365, 38), (193, 184, 76), "M_Mint")
        box("Living accent chair | upholstery back", (-492, 445, 111), (193, 25, 78), "M_Mint")
    else:
        retire("Living accent chair | upholstery", "Living accent chair | upholstery back")
    for item in group("Cute Armchair"):
        profile(item, False)
        item.static_mesh_component.set_material(0, material("M_Mint"))
    box("Living armchair | seat collision", (-492, 365, 38), (160, 157, 76), blocking=True, mantle=True)
    box("Living armchair | back collision", (-460, 445, 69), (126, 26, 138), blocking=True)

    retire("Toy chest", "Cute Toy Chest", "Teddy | body", "Teddy | head", "Teddy | ear", "Teddy | foot",
           "Teddy | eye", "Teddy | muzzle")
    ottoman = group("Ottoman")
    resize_group(ottoman, (-1660, 230), 73, 205, 154)
    spot("Under the couch", SOFA_SPOT, 90, (27, 55, 45), (-112, 0, -38))
    spot("Toy chest", (-1648, 143, 58), 90, (23, 58, 48), (-105, 0, -42))
    spot("Teddy bear", (-1800, -430, 74), 0, (25, 48, 65), (113, 0, -45))
    curtain = only("Teddy bear", ue.HouseSpot)
    if curtain:
        curtain.set_editor_property("spot_name", "Behind the curtains")
    storage = only("Toy chest", ue.HouseSpot)
    if storage:
        storage.set_editor_property("spot_name", "Storage ottoman")

    spawn("Time-Out Playpen", ue.HouseCage, ue.Vector(*CAGE_LOCATION), ue.Rotator())
    box("Playpen | woven play mat", (-1694, 740, 1.7), (455, 340, 3), "M_Mint")
    prop("Playpen toy plane", "Decorations/SM_Toy_02", (-1820, 565), 3.2, 29, 24)
    prop("Playpen toy car", "Decorations/SM_Toy_03", (-1810, 894), 3.2, 26, -26)
    for i, (x, y, color) in enumerate(((-1808, 550, "M_Rug"), (-1770, 551, "M_Yellow"), (-1742, 554, "M_Mint")), 1):
        box(f"Playpen | wood block {i}", (x, y, 12), (18, 17, 18), color)

    # Reuse actual physics props, keeping decoration off the playable collision channels.
    prop("the yellow lamp", "Decorations/SM_Book_08", (-908, 220), 73, 12, -15, throwable=True)
    prop("the red toy", "Decorations/SM_Toy_03", (-1792, 568), 4, 29, 32, throwable=True)
    prop("the floor lamp", "Decorations/SM_Toy_02", (-724, 492), 75, 31, -40, throwable=True)
    prop("the blue tin", "Decorations/SM_Book_03", (-989, 475), 75, 10, 34, throwable=True)
    for internal, display in (("the yellow lamp", "the coffee-table paperback"), ("the red toy", "the playpen toy car"),
                              ("the floor lamp", "the sofa toy plane"), ("the blue tin", "the sofa picture book")):
        only(internal, ue.HouseProp).set_editor_property("prop_name", display)
    box("Living coffee table | coaster", (-772, 167, 73), (19, 19, 2), "M_Mint", shape=CYLINDER)
    box("Living coffee table | remote", (-791, 194, 74), (14, 34, 4), "M_Ink")
    prop("Living coffee table | magazine", "Decorations/SM_Paper_02", (-982, 174), 72.6, 2.5, 35)

    television = group("Living TV Stand")
    for actor in television:
        actor.modify()
        # Set the same world orientation on every run; the original actors faced north.
        if not actor.actor_has_tag("LivingEntertainment"):
            center = ue.Vector(200, -1332, 0)
            delta = actor.get_actor_location() - center
            rotation = actor.get_actor_rotation()
            actor.set_actor_location(center + ue.Vector(-delta.x, -delta.y, delta.z), False, True)
            actor.set_actor_rotation(ue.Rotator(rotation.roll, rotation.pitch, rotation.yaw + 180), False)
            actor.tags = [*actor.tags, ue.Name("LivingEntertainment")]
    resize_group(television, (-847, 1355), 96, 318, 102)
    for actor in television:
        profile(actor, False)
    if not television:
        box("Living media | console", (-847, 1355, 48), (318, 102, 96), "M_Wood")
    else:
        retire("Living media | console")
    retire("Living Modern TV")
    box("Living media | television chassis", (-847, 1401, 220), (278, 30, 151), "M_Wood")
    box("Living media | television screen", (-847, 1384, 221), (260, 5, 131), "M_Ink")
    box("Living media | standby indicator", (-725, 1382, 149), (5, 2, 3), "M_Mint")
    box("Living media | console collision", (-847, 1355, 47), (305, 94, 94), blocking=True, mantle=True)
    for label, x in (("Living Speaker Left", -1047), ("Living Speaker Right", -650)):
        resize_group(group(label), (x, 1359), 117)
    for index, (x, height) in enumerate(((-1005, 92), (-835, 115), (-668, 74)), 1):
        box(f"Living gallery | frame {index}", (x, 1420, 335 + (index % 2) * 31),
            (height * 0.82, 10, height), "M_Wood")
        box(f"Living gallery | print {index}", (x, 1414, 335 + (index % 2) * 31),
            (height * 0.67, 4, height - 13), ("M_Mint", "M_Yellow", "M_Rug")[index - 1])
    for old_frame in group("Living gallery frame"):
        actors.destroy_actor(old_frame)
    for i, x in enumerate((-1462, -1280), 1):
        box(f"Living bookshelf | upright {i}", (x, 1368, 154), (12, 102, 308), "M_Wood")
    for i, z in enumerate((8, 92, 173, 243, 303), 1):
        box(f"Living bookshelf | shelf {i}", (-1371, 1368, z), (182, 102, 10), "M_Wood")
    box("Living bookshelf | collision", (-1371, 1368, 153), (192, 99, 306), blocking=True)
    for i, (x, z) in enumerate(((-1430, 13), (-1348, 97), (-1400, 178), (-1331, 248)), 1):
        prop(f"Living bookshelf | books {i}", "Decorations/SM_Book_03", (x, 1352), z, 22, i * 11)
    prop("Living | rubber plant", "Plants/SM_Plants_19", (-1699, 1295), 0, 165, 33)
    prop("Living | media plant", "Plants/SM_Plants_15", (-604, 1347), 0, 125, -20)
    for i, y in enumerate((-760, -705, -650, -400, -355, -310), 1):
        box(f"Living curtains | fold {i}", (-1914 + i % 2 * 6, y, 279), (29, 52, 440), "M_Rug", shape=CYLINDER)
    box("Living curtains | rod", (-1906, -533, 509), (14, 508, 14), "M_Wood")
    canopy = box("Living room | ceiling finish", (-970, 0, 613), (1938, 2858, 16), "M_Wall")
    canopy.static_mesh_component.set_editor_property("cast_shadow", False)
    canopy.tags = [ue.Name("LobbyScenery")]
    canopy.set_actor_hidden_in_game(True)
    box("Living lamp | floor base", (-196, 660, 6), (55, 55, 12), "M_Ink", shape=CYLINDER)
    box("Living lamp | floor stem", (-196, 660, 101), (10, 10, 180), "M_Wood", shape=CYLINDER)
    box("Living lamp | floor shade", (-196, 660, 199), (70, 70, 52), "M_Yellow", shape=CYLINDER)
    box("Living side table | top", (-1153, 1353, 93), (118, 94, 12), "M_Wood", blocking=True, mantle=True)
    box("Living side table | pedestal", (-1153, 1353, 43), (28, 28, 86), "M_Wood")
    box("Living lamp | table base", (-1153, 1353, 121), (25, 25, 44), "M_Ink", shape=CYLINDER)
    box("Living lamp | table shade", (-1153, 1353, 151), (55, 55, 32), "M_Yellow", shape=CYLINDER)

    # The larger body scale puts ordinary counters around 150 uu. Keep the parkour
    # ledges distinct from the cabinet, and leave 114 uu below the dining tabletop.
    furniture(("Kitchen counter", "Kitchen counter | top", "Cute Kitchen Counter Left",
               "Cute Kitchen Counter Right"), 150, (1280, 360), 576, 295)
    furniture(("Cereal box", "Cereal box | stripe"), 56, (1300, 378), 45, 33, 150)
    for item in group("Cereal box", "Cereal box | stripe"):
        profile(item, False)
    for label, height, xy in (("Counter step | low", 52, (1040, -230)),
                              ("Counter step | mid", 100, (1050, -35))):
        furniture((label,), height, xy, 142, 114)
    retire("Counter step | high", "Counter step | landing")
    furniture(("Fridge", "Fridge | door", "Fridge | handle", "Cute Fridge"), 330, (1500, 1110), 206, 226)
    furniture(("Washing machine", "Washing machine | porthole", "Cute Washer"), 150, (1000, 1170), 192, 174)
    furniture(("Cabinet", "Cute Kitchen Cabinet"), 150, (1740, 240), 168, 185)
    furniture(("Kitchen Stove",), 150, (1825, -240), 151, 150)
    furniture(("Cute Dining Table",), 128, (1450, -678), 305, 161)
    for item in group("Cute Dining Table"):
        profile(item, False)
    if group("Cute Dining Table"):
        box("Kitchen dining | tabletop collision", (1450, -678, 121), (300, 158, 14), blocking=True, mantle=True)
        for i, (x, y) in enumerate(((1321, -736), (1579, -736), (1321, -620), (1579, -620)), 1):
            box(f"Kitchen dining | leg collision {i}", (x, y, 57), (15, 15, 114), blocking=True)
    furniture(("Cute Dining Chair South",), 145, (1450, -836))
    furniture(("Cute Dining Chair North",), 145, (1450, -516))
    furniture(("Cute Desk",), 128, (-1740, -932), 151, 233)
    furniture(("Cute Gaming Chair",), 154, (-1575, -932))
    furniture(("Cute Exercise Bike",), 176, (-1800, 1115))
    furniture(("Cute Plant NW",), 155)
    furniture(("Cute Grandfather Clock",), 298)
    furniture(("Kitchen Sink Station",), 150, (1825, -487), 145, 154)
    furniture(("Kitchen Range Hood",), 125, (1830, -240), 87, 137, 255)
    furniture(("Bathroom Washer Dryer",), 230)
    furniture(("Kitchen recipe sheet",), 4.5, (1180, 351), None, None, 150.2)
    furniture(("Kitchen wall cabinet",), 123, (1628, 539), 145, 145, 239)
    furniture(("Counter lamp valance",), 17, (1568, 470), 232, 18, 228)
    furniture(("Wall vent | shelf", "Wall vent | grill", "Wall vent | slat"), 114,
              (1710, 491), 203, 159, 151)
    spot("Fridge", (1500, 975, 82), 90, (24, 64, 68), (-110, 0, -52))
    spot("Washing machine", (1000, 1065, 71), 90, (23, 62, 63), (-105, 0, -35))
    spot("Cereal box", (1300, 352, 184), 90, (23, 45, 29), (-82, 0, 0))
    spot("Kitchen cabinet", (1740, 136, 72), 90, (23, 59, 62), (-105, 0, -37))
    spot("Wall vent", (1728, 417, 225), 90, (22, 52, 52), (-100, 0, -32))

    for label, height in (("Kids Single Bed", 127), ("Kids Study Desk", 128), ("Kids Study Chair", 146),
                          ("Hallway Lounge Chair", 147), ("Master Reading Chair", 151),
                          ("Master Coffee Table", 72), ("Master Love Seat", 150), ("Kids Floor Lamp", 193),
                          ("Bathroom Towel Cabinet", 171), ("Hallway Bookcase", 310),
                          ("Kids Toy Bookcase", 290), ("Kids Wardrobe", 324),
                          ("Master Double Wardrobe", 328), ("Master Bookcase", 310)):
        furniture((label,), height)
    furniture(("Kids Bunk Bed", "Kids Bunk Bed | Collider"), 244, (-1660, 3920), 225, 366)
    furniture(("Kids Box Step Low",), 58, (-1375, 3695))
    furniture(("Kids Box Step Mid",), 112, (-1375, 3825))
    furniture(("Mom King Bed", "Master Bed | Collider"), 154, (1320, 3960), 351, 371)
    furniture(("Hallway Linen Cabinet", "Hallway Cabinet | Collider"), 195, (820, 1927), 190, 114)
    spot("Hallway cabinet", (820, 1859, 74), 90, (23, 63, 65), (-105, 0, -42))
    spot("Under the bunk bed", (-1527, 3920, 60), 0, (23, 65, 48), (108, 0, -30))
    spot("Under Mom's bed", (1320, 3764, 59), 90, (23, 65, 48), (-111, 0, -30))
    for label in ("Master Nightstand Left", "Master Nightstand Right"):
        furniture((label,), 96)
    for label, xy, z, height in (
        ("Master Lamp Left", (870, 4178), 96, 63), ("Master Lamp Right", (1770, 4178), 96, 63),
        ("Master reading book", (1180, 2650), 72, 12),
        ("Master Radio", (1745, 4153), 96, 29), ("Kids Laptop", (-750, 2740), 128, 36),
        ("Kids Homework", (-763, 2833), 128, 3),
        ("Kids Book Stack", (-770, 2605), 128, 19), ("Kids half-built airplane", (-770, 2690), 128, 30),
        ("Kids homework pages", (-766, 2800), 128, 3),
        ("Cute PC", (-1780, -925), 128, 84), ("Cute Keyboard", (-1713, -926), 128, 7),
        ("Cute Mouse", (-1713, -880), 128, 5),
        ("Cute Microwave", (1478, 423), 150, 66), ("Cute Cutting Board", (1108, 394), 150, 4.5),
        ("Cute Utensils", (1196, 432), 150, 15), ("Kitchen Coffee Machine", (1370, 452), 150, 44),
        ("Kitchen Toaster", (1195, 302), 150, 27), ("Kitchen Blender", (1435, 302), 150, 25),
    ):
        furniture((label,), height, xy, floor=z)
        for item in group(label):
            profile(item, False)
    prop("Master bedside photo", "Decorations/SM_Book_08", (916, 4185), 96, 13, 45)

    for label, position, radius, intensity, color in (
        ("Living floor lamp glow", (-196, 660, 203), 560, 640, (255, 192, 119)),
        ("Living table lamp glow", (-1153, 1353, 154), 480, 510, (255, 186, 102)),
        ("Living TV bounce", (-848, 1322, 219), 385, 42, (139, 173, 232)),
        ("Living window bounce", (-1750, -525, 406), 765, 640, (180, 210, 255)),
        ("Living west bounce", (-1670, 10, 397), 990, 810, (255, 217, 179)),
        ("Master bedside glow", (1770, 4178, 163), 420, 325, (255, 196, 130)),
    ):
        light = spawn(label, ue.PointLight, ue.Vector(*position), ue.Rotator())
        component = light.get_component_by_class(ue.PointLightComponent)
        component.set_mobility(ue.ComponentMobility.MOVABLE)
        component.set_editor_property("intensity_units", ue.LightUnits.LUMENS)
        component.set_editor_property("cast_shadows", False)
        # By name: ue.Color takes its positional arguments blue first.
        component.set_editor_property("light_color", ue.Color(r=color[0], g=color[1], b=color[2], a=255))
        component.set_attenuation_radius(radius)
        component.set_intensity(intensity)
    light = relocate("Playpen warm accent", ue.SpotLight, (-1570, 640, 494))
    if light:
        light.set_actor_rotation(
            ue.MathLibrary.find_look_at_rotation(light.get_actor_location(), ue.Vector(-1690, 740, 105)), False)

    ue.log("House furniture: fitted furniture, living-room chase island and playpen rescue layout.")
