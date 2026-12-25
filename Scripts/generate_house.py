"""Author the editable prototype assets from an Unreal Editor Python session.

This is the first of the map scripts. It lays out the ground floor of /Game/House/L_House, and leaves a map that already
has one alone. To build the whole map from nothing, run the others after it, in this order: expand_house_map,
upgrade_house_furniture, refine_house_presentation, build_second_floor, dress_imported_assets, build_yard_and_basement,
place_mischief, enclose_house, upgrade_house_art, furnish_rooms, settle_house, optimize_house_performance, solidify_props,
place_detective_kit, place_midnight_snack, build_navigation. upgrade_house_furniture and the last four need the full editor (-ExecutePythonScript=, with -nullrhi).
The others can run in a commandlet with -AllowCommandletRendering.
"""

from pathlib import Path
import math
import random
import struct
import sys
import wave

import unreal as ue


ROOT = "/Game/House"
BLUEPRINTS = f"{ROOT}/Blueprints"
ANIMATION = f"{ROOT}/Animation"
MAP = f"{ROOT}/L_House"
ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
NATIVE = ue.HouseEditorTools
CUBE = ue.load_asset("/Engine/BasicShapes/Cube")
SPHERE = ue.load_asset("/Engine/BasicShapes/Sphere")
CYLINDER = ue.load_asset("/Engine/BasicShapes/Cylinder")


def create_asset(name, directory, asset_class, factory):
    path = f"{directory}/{name}"
    asset = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else (
        TOOLS.create_asset(name, directory, asset_class, factory)
    )
    if not asset:
        raise RuntimeError(f"Could not create {path}")
    return asset


def native_class(name):
    result = ue.load_class(None, f"/Script/MomsSlipper.{name}")
    if not result:
        raise RuntimeError(f"Native class {name} is unavailable. Build MomsSlipperEditor first.")
    return result


def spawn_height(role):
    cdo = ue.get_default_object(native_class(role))
    return cdo.get_editor_property("capsule_component").get_editor_property("capsule_half_height") + 3.0


def blueprint(name, parent):
    factory = ue.BlueprintFactory()
    factory.set_editor_property("parent_class", native_class(parent))
    return create_asset(name, BLUEPRINTS, ue.Blueprint, factory)


def save(asset):
    if not ASSETS.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def build_mantle():
    base = "/Game/Characters/Mannequins/Anims/Unarmed"
    anim_blueprint = ue.load_asset(f"{base}/ABP_Unarmed")
    if not anim_blueprint or not NATIVE.add_mantle_slot(anim_blueprint):
        raise RuntimeError("Could not connect the DefaultSlot to ABP_Unarmed's output")
    save(anim_blueprint)

    sequence_path = f"{ANIMATION}/A_Mantle"
    if ASSETS.does_asset_exist(sequence_path):
        sequence = ASSETS.load_asset(sequence_path)
    else:
        sequence = ASSETS.duplicate_asset(f"{base}/Jump/MM_Jump", sequence_path)
    if not sequence or not NATIVE.author_mantle_root(sequence):
        raise RuntimeError("Could not author mantle root motion")
    save(sequence)

    factory = ue.AnimMontageFactory()
    factory.set_editor_property("source_animation", sequence)
    factory.set_editor_property("target_skeleton", sequence.get_editor_property("skeleton"))
    montage = create_asset("AM_Mantle", ANIMATION, ue.AnimMontage, factory)
    if not NATIVE.add_mantle_window(montage):
        raise RuntimeError("Could not add a Motion Warping window to AM_Mantle")
    save(montage)
    return montage


def build_dodge_roll():
    path = f"{ANIMATION}/A_DodgeRoll"
    sequence = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else ASSETS.duplicate_asset(
        "/Game/FreeSampleAnimationSet/Animations/DashDodgeRollSet/Mannequin/RootMotion/Roll/A_Roll_IdleFwd", path
    )
    anim_blueprint = ue.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed")
    if not NATIVE.configure_dodge_roll(sequence, anim_blueprint):
        raise RuntimeError("Could not configure the dodge roll sequence and animation graph")
    save(sequence)
    save(anim_blueprint)
    return sequence


def make_sneeze():
    path = f"{ROOT}/Audio/S_Sneeze"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)

    scratch = Path(ue.Paths.project_saved_dir()).resolve() / "HouseGenerator"
    scratch.mkdir(parents=True, exist_ok=True)
    source = scratch / "S_Sneeze.wav"
    sample_rate = 44100
    rng = random.Random(198)
    pcm = bytearray()
    smoothed_noise = 0
    for index in range(int(sample_rate * .75)):
        t = index / sample_rate
        noise = rng.uniform(-1, 1)
        smoothed_noise += (noise - smoothed_noise) * .14
        inhale = math.exp(-((t - .136) / .057) ** 2) * .38 * smoothed_noise
        onset = t - .29
        burst = 0
        if onset > 0:
            attack = min(1, onset / .017) * math.exp(-onset * 7.5)
            frequency = 330 - 390 * onset
            growl = math.sin(2 * math.pi * frequency * onset)
            whistle = math.sin(2 * math.pi * frequency * onset * 2.05)
            burst = attack * (.5 * smoothed_noise + .23 * noise + .17 * growl + .10 * whistle)
        fade = min(1, t / .04, (.75 - t) / .055)
        pcm.extend(struct.pack("<h", int(30000 * fade * (inhale + burst))))

    with wave.open(str(source), "wb") as sound:
        sound.setnchannels(1)
        sound.setsampwidth(2)
        sound.setframerate(sample_rate)
        sound.writeframes(pcm)

    task = ue.AssetImportTask()
    task.filename = str(source)
    task.destination_path = f"{ROOT}/Audio"
    task.automated = True
    task.save = True
    TOOLS.import_asset_tasks([task])
    sound = ASSETS.load_asset(path)
    if not sound:
        raise RuntimeError("Could not import the sneeze cue")
    return sound


def material(name, color):
    path = f"{ROOT}/Materials/M_{name}"
    if ASSETS.does_asset_exist(path):
        return ASSETS.load_asset(path)

    result = create_asset(f"M_{name}", f"{ROOT}/Materials", ue.Material, ue.MaterialFactoryNew())
    edit = ue.MaterialEditingLibrary
    base_color = edit.create_material_expression(result, ue.MaterialExpressionConstant3Vector, -310, 0)
    base_color.set_editor_property("constant", ue.LinearColor(*color, 1))
    edit.connect_material_property(base_color, "", ue.MaterialProperty.MP_BASE_COLOR)
    roughness = edit.create_material_expression(result, ue.MaterialExpressionConstant, -310, 170)
    roughness.set_editor_property("r", .82)
    edit.connect_material_property(roughness, "", ue.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(result)
    save(result)
    return result


def spawn(actor_class, label, location, yaw=0, rotation=None):
    actor = ACTORS.spawn_actor_from_class(
        actor_class, ue.Vector(*location), rotation if rotation else ue.Rotator(yaw=yaw)
    )
    if not actor:
        raise RuntimeError(f"Could not place {label}")
    actor.set_actor_label(label)
    return actor


def mesh_actor(name, loc, size, color, *, mesh=CUBE, rot=None, mantle=False, collision=True):
    actor = spawn(ue.StaticMeshActor, name, loc, rotation=rot)
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_material(0, color)
    if not collision:
        component.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
    actor.set_actor_scale3d(ue.Vector(*(extent / 100 for extent in size)))
    if mantle:
        actor.set_editor_property("tags", ["MantleSurface"])
    return actor


def hiding_spot(name, loc, yaw, extent, exit_offset, voice, dusty=False):
    actor = spawn(native_class("HouseSpot"), name, loc, yaw)
    actor.set_editor_property("spot_name", name)
    actor.set_editor_property("dusty", dusty)
    actor.set_editor_property("voice", voice)
    actor.set_editor_property("exit_offset", ue.Vector(*exit_offset))
    hit_box = actor.get_editor_property("hit_box")
    hit_box.set_editor_property("box_extent", ue.Vector(*extent))
    return actor


def movable_prop(name, loc, size, color, mesh=CUBE):
    actor = spawn(native_class("HouseProp"), name, loc)
    actor.set_editor_property("prop_name", name)
    component = actor.get_editor_property("mesh")
    component.set_static_mesh(mesh)
    component.set_material(0, color)
    actor.set_actor_scale3d(ue.Vector(*(extent / 100 for extent in size)))
    return actor


def camera(name, loc, look_at, fov):
    rotation = ue.MathLibrary.find_look_at_rotation(ue.Vector(*loc), ue.Vector(*look_at))
    actor = spawn(ue.CameraActor, name, loc, rotation=rotation)
    actor.set_editor_property("tags", [name])
    actor.get_component_by_class(ue.CameraComponent).set_editor_property("field_of_view", fov)
    return actor


def build_level(palette):
    if ASSETS.does_asset_exist(MAP):
        if not LEVELS.load_level(MAP):
            raise RuntimeError(f"Could not load {MAP}")
        existing_actors = ACTORS.get_all_level_actors()
        if any(actor.actor_has_tag("GlanceCamera") for actor in existing_actors):
            ue.log(f"Keeping existing map {MAP}")
            return
        if any(isinstance(actor, ue.StaticMeshActor) for actor in existing_actors):
            raise RuntimeError(f"{MAP} already contains placed geometry")
    elif not LEVELS.new_level(MAP):
        raise RuntimeError(f"Could not create {MAP}")

    p = palette

    def box(name, pos, size, color, **kwargs):
        return mesh_actor(name, pos, size, p[color], **kwargs)

    box("Living room | floor", (-970, 0, -35), (1940, 2860, 70), "Wood")
    box("Kitchen | floor", (975, 0, -35), (1950, 2860, 70), "Tile")
    box("Living room | rug", (-1040, 60, 1), (1220, 990, 3), "Rug", collision=False)
    box("Kitchen | mat", (1010, 815, 1), (670, 450, 3), "Ink", collision=False)
    box("West wall", (-1990, 0, 300), (100, 2960, 650), "Wall")
    box("East wall", (2000, 0, 300), (100, 2960, 650), "Wall")
    box("Back wall", (0, 1480, 300), (4100, 100, 650), "Wall")
    box("Room divider", (90, 1130, 215), (100, 690, 430), "Wall")
    box("Front door", (1180, -1430, 206), (380, 30, 410), "Wood", collision=False)
    box("Door knob", (1310, -1407, 204), (20, 25, 25), "Yellow", mesh=SPHERE, collision=False)

    box("Couch | frame", (-1130, 950, 152), (765, 275, 220), "Ink", mantle=True)
    box("Couch | apron", (-1130, 797, 116), (710, 30, 150), "Rug")
    for x in (-1390, -1130, -870):
        box("Couch | cushion", (x, 940, 281), (252, 282, 40), "Rug", mantle=True)
    box("Couch | back", (-1130, 1090, 332), (785, 84, 182), "Ink", mantle=True)
    for x in (-1510, -750):
        box("Couch | arm", (x, 943, 227), (74, 331, 190), "Rug", mantle=True)
    box("Ottoman", (-1120, 535, 59), (304, 244, 118), "Yellow", mantle=True)

    box("Coffee table | top", (-1030, 36, 230), (630, 304, 64), "Wood", mantle=True)
    for x in (-1295, -765):
        for y in (-75, 147):
            box("Coffee table | leg", (x, y, 100), (46, 46, 202), "Wood")
    box("Book stack", (-925, -340, 55), (190, 155, 110), "Yellow", mantle=True)
    box("Coffee table | step", (-905, -204, 94), (180, 134, 173), "Rug", mantle=True)

    box("Toy chest", (-1670, 30, 93), (265, 250, 186), "Mint", mantle=True)
    box("Teddy | body", (-1590, -790, 132), (283, 230, 265), "Wood", mesh=SPHERE)
    box("Teddy | head", (-1590, -790, 320), (206, 205, 197), "Wood", mesh=SPHERE)
    for x in (-1664, -1515):
        box("Teddy | ear", (x, -790, 397), (79, 78, 85), "Wood", mesh=SPHERE)
        box("Teddy | foot", (x, -923, 46), (102, 148, 91), "Rug", mesh=SPHERE)
        box("Teddy | eye", (x + (25 if x < -1590 else -25), -878, 339), (23, 19, 23), "Ink", mesh=SPHERE, collision=False)
    box("Teddy | muzzle", (-1590, -883, 304), (92, 62, 60), "Rug", mesh=SPHERE, collision=False)

    box("Fridge", (1500, 1081, 222), (345, 310, 444), "Mint")
    box("Fridge | door", (1500, 915, 208), (325, 30, 392), "Tile")
    box("Fridge | handle", (1605, 891, 255), (22, 22, 170), "Ink", collision=False)
    box("Washing machine", (992, 1175, 104), (309, 282, 208), "Tile", mantle=True)
    box("Washing machine | porthole", (992, 1027, 98), (156, 30, 156), "Ink",
        mesh=CYLINDER, rot=ue.Rotator(roll=90), collision=False)

    box("Kitchen counter", (1280, 360, 209), (714, 360, 418), "Mint")
    box("Kitchen counter | top", (1280, 360, 425), (756, 396, 50), "Tile", mantle=True)
    box("Counter step | low", (1020, -325, 53), (215, 175, 106), "Yellow", mantle=True)
    box("Counter step | mid", (1050, -148, 104), (225, 175, 208), "Wood", mantle=True)
    box("Counter step | high", (1060, 31, 158), (230, 176, 316), "Rug", mantle=True)
    box("Counter step | landing", (1060, 147, 204), (228, 90, 408), "Mint", mantle=True)
    box("Cereal box", (1300, 420, 581), (205, 137, 262), "Yellow")
    box("Cereal box | stripe", (1300, 346, 650), (182, 14, 32), "Rug", collision=False)
    box("Cabinet", (1640, 190, 126), (273, 330, 252), "Wood")
    box("Wall vent | shelf", (1730, 465, 470), (276, 190, 40), "Ink", mantle=True)
    box("Wall vent | grill", (1784, 565, 540), (138, 62, 120), "Ink")
    for z in (518, 540, 562):
        box("Wall vent | slat", (1784, 531, z), (123, 12, 6), "Tile", collision=False)

    muffled, echo = ue.HouseVoice.MUFFLED, ue.HouseVoice.ECHO
    hiding_spot("Under the couch", (-1200, 759, 66), 90, (26, 80, 52), (-90, 114, -14), muffled, True)
    hiding_spot("Toy chest", (-1670, -103, 66), 90, (23, 85, 60), (-105, 0, -14), muffled)
    hiding_spot("Teddy bear", (-1590, -920, 121), 90, (28, 77, 55), (-160, 0, -69), muffled)
    hiding_spot("Fridge", (1500, 876, 105), 90, (26, 95, 91), (-124, 0, -53), muffled)
    hiding_spot("Washing machine", (992, 1016, 94), 90, (24, 82, 80), (-116, 0, -42), muffled)
    hiding_spot("Cereal box", (1300, 338, 520), 90, (24, 77, 59), (-100, 0, -18), muffled)
    hiding_spot("Kitchen cabinet", (1660, 15, 91), 90, (23, 82, 76), (-130, 0, -39), muffled)
    hiding_spot("Wall vent", (1784, 518, 553), 90, (24, 75, 56), (-105, 0, -11), echo, True)

    movable_prop("the yellow lamp", (-1185, 85, 318), (70, 68, 108), p["Yellow"], mesh=CYLINDER)
    movable_prop("the kitchen stool", (553, 761, 66), (120, 108, 132), p["Rug"])
    movable_prop("the cereal tin", (1180, -818, 77), (91, 83, 154), p["Yellow"], mesh=CYLINDER)
    movable_prop("the red toy", (-511, -844, 53), (131, 102, 106), p["Rug"])
    movable_prop("the floor lamp", (-1820, 660, 137), (75, 76, 274), p["Yellow"], mesh=CYLINDER)
    movable_prop("the green footstool", (518, -358, 63), (126, 112, 126), p["Mint"])
    movable_prop("the blue tin", (-531, 1100, 56), (101, 85, 112), p["Ink"], mesh=CYLINDER)

    for index in range(7):
        start = spawn(ue.PlayerStart, f"Kid {index + 1}", (-1430 + index * 188, -1130, spawn_height("HouseHider")), 90)
        start.set_editor_property("player_start_tag", "Kid")
    mom = spawn(ue.PlayerStart, "Mom at the front door", (1160, -1140, spawn_height("HouseSeeker")), 90)
    mom.set_editor_property("player_start_tag", "Mom")

    camera("GlanceCamera", (60, -2195, 1890), (40, 220, 90), 61)
    camera("SpectatorCamera", (-1800, -1300, 728), (-330, 480, 75), 83)
    camera("BlackoutCamera", (0, -7200, 1000), (0, 0, 100), 70)

    sun = spawn(ue.DirectionalLight, "Warm overhead light", (0, 0, 680), rotation=ue.Rotator(pitch=-52, yaw=-36))
    sun.get_component_by_class(ue.DirectionalLightComponent).set_intensity(3.2)
    for name, loc, color in (
        ("Living room fill", (-940, 190, 900), ue.Color(255, 205, 170)),
        ("Kitchen fill", (1160, 220, 900), ue.Color(175, 223, 255)),
    ):
        light = spawn(ue.PointLight, name, loc)
        component = light.get_component_by_class(ue.PointLightComponent)
        component.set_attenuation_radius(2350)
        component.set_intensity(9500)
        component.set_editor_property("light_color", color)
        component.set_editor_property("cast_shadows", False)

    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from house_furniture_layout import apply as apply_furniture_layout
    from house_grounding import settle
    from refine_house_presentation import tune_menu_camera
    apply_furniture_layout(ACTORS, ASSETS)
    tune_menu_camera(ACTORS, {})
    settle(ACTORS.get_all_level_actors())
    from enclose_house import close_house
    close_house()
    from furnish_rooms import furnish
    furnish()

    ACTORS.set_selected_level_actors([])
    if not LEVELS.save_current_level():
        raise RuntimeError("Could not save L_House")
    ue.log("MomsSlipper: saved L_House")


def main():
    palette = {
        key: material(key, value)
        for key, value in {
            "Wall": (.42, .43, .46),
            "Wood": (.25, .139, .075),
            "Tile": (.56, .60, .60),
            "Rug": (.43, .092, .12),
            "Ink": (.090, .105, .18),
            "Mint": (.15, .36, .33),
            "Yellow": (.69, .38, .088),
        }.items()
    }

    slipper = blueprint("BP_Slipper", "HouseSlipper")
    slipper_cdo = ue.get_default_object(slipper.generated_class())
    slipper_cdo.get_editor_property("sole").set_material(0, palette["Rug"])
    slipper_cdo.get_editor_property("strap").set_material(0, palette["Yellow"])
    save(slipper)

    hider = blueprint("BP_Hider", "HouseHider")
    hider_cdo = ue.get_default_object(hider.generated_class())
    hider_cdo.set_editor_property("mantle_montage", build_mantle())
    hider_cdo.set_editor_property("dodge_roll_anim", build_dodge_roll())
    hider_cdo.set_editor_property("sneeze_sound", make_sneeze())
    save(hider)

    seeker = blueprint("BP_Seeker", "HouseSeeker")
    ue.get_default_object(seeker.generated_class()).set_editor_property("slipper_class", slipper.generated_class())
    save(seeker)

    mode = blueprint("GM_HideAndSeek", "HouseGameMode")
    mode_cdo = ue.get_default_object(mode.generated_class())
    mode_cdo.set_editor_property("hider_class", hider.generated_class())
    mode_cdo.set_editor_property("seeker_class", seeker.generated_class())
    save(mode)

    for asset in (seeker, mode, slipper):
        if not NATIVE.compile_house_blueprint(asset):
            raise RuntimeError(f"Blueprint compilation failed for {asset.get_name()}")
        save(asset)

    build_level(palette)
    ue.log("MomsSlipper: generation complete")


if __name__ == "__main__":
    main()
