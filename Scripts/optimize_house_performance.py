"""Makes L_House cheap to draw: lights, cull distances, instanced trim and Nanite. Also character LODs and textures.

Every number here is absolute, so the script can be run again. Run it after settle_house.py and before solidify_props.py:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/optimize_house_performance.py -unattended -nullrhi
MomsSlipper.Map.FloorGroundingAndLabelAudit and MomsSlipper.Performance.MeshesMaterialsAndPresets check what it leaves behind.
"""

import re

import unreal as ue

MAP = "/Game/House/L_House"
# One light with a shadow for the whole house, and one for the living room.
SHADOW_CASTERS = {"Warm overhead light", "Living window wash"}
# (what the label matches, attenuation radius or None to keep it, draw distance, fade range). The first match counts.
# A room's main light has to reach from one end of the house to the other.
LIGHTS = (
    (r"^(Living room|Kitchen) fill$", None, 5200.0, 1000.0),
    (r"^Hallway .*fill$|^Gallery \| \w+ sconce|Chandelier light|Lantern light|Dome light", None, 5600.0, 1000.0),
    (r"^Living window wash$", None, 5600.0, 1000.0),
    (r"^Garage \| Tube light", 1420.0, 4200.0, 800.0),
    (r"Bulb light", 940.0, 3800.0, 800.0),
    (r"^Living TV bounce$|^Television backwash$", None, 2000.0, 500.0),
    (r"glow|Vanity light|Desk lamp", None, 2400.0, 500.0),
    (r"sofa|accent", None, 3000.0, 600.0),
    (r"[Ff]ill", None, 3800.0, 800.0),
)

# The building itself never disappears, and neither does anything seen from the other end of the yard.
STRUCTURE = re.compile(
    r"\bfloor|wall\b|ceiling(?! fan)|roof|slab|lawn|deck|landing(?! plant)|ramp|tread|riser|\bstep|stair|lintel|\btrim|casing|jamb|partition|"
    r"\bseg |pier|above opening|below opening|siding|window|\bdoor\b|doorway|frame$|baseboard|skirting|wainscot|fascia|eave|"
    r"banister|baluster|handrail|railing|newel|rail\b|plank|fence|panel|sill|sash|mullion|glass|surround|boundary|bulkhead|treehouse|"
    r"pergola|balcony \|(?! coffee| bench| planter)|tree$|hedge|topiary|bush|imp backyard|imp west|beyond|joint|joist|coping|opener|"
    r"crawlspace|lining|garage door|track|tufts|house", re.I)
DECOR = re.compile(r"photo|art \||poster|picture|plant|lamp|vanity|knob|telescope|wall art|slat$|flower|^hung \|", re.I)
# (longest side up to, cull distance). The same on every quality preset, or Low would hide furniture others can see.
CULL = ((45.0, 1400.0), (170.0, 3000.0), (900.0, 5500.0))
SMALL_SHADOW = 45.0
# Repeated pieces that nothing looks up, bumps into or moves.
TRIM = re.compile(
    r"\| (Trim \w+|Casing.*|Sash|Mullion|Sill|Newel|Handrail|Shoe rail|Landing handrail|Fixed frame|Slid open frame|Fascia|Fence|Beam|"
    r"Ramp leg|Light pole|Wire|Bulb|Flowers|Tree|House|Ground|Driveway|Coping|Shingles)( \d+)?$|baseboard|skirting", re.I)
TRIM_BATCH = "TrimBatch"
NANITE_TRIANGLES = 1500


def is_translucent_mesh(static_mesh, component=None):
    mats = component.get_materials() if component else [sm.material_interface for sm in static_mesh.static_materials]
    for mat in mats:
        if not mat:
            continue
        try:
            base = mat.get_base_material()
            if base and base.get_editor_property("blend_mode") not in (
                ue.BlendMode.BLEND_OPAQUE, ue.BlendMode.BLEND_MASKED
            ):
                return True
        except Exception:
            pass
    return False


def tune_lights(actors):
    tuned = 0
    for actor in actors:
        if isinstance(actor, ue.PostProcessVolume):
            # The presets choose these.
            settings = actor.get_editor_property("settings")
            settings.set_editor_property("override_dynamic_global_illumination_method", False)
            settings.set_editor_property("override_reflection_method", False)
            actor.set_editor_property("settings", settings)
        if not isinstance(actor, ue.Light):
            continue
        label = actor.get_actor_label()
        light = actor.get_component_by_class(ue.LightComponent)
        light.modify()
        light.set_editor_property("cast_shadows", label in SHADOW_CASTERS)
        if isinstance(light, ue.DirectionalLightComponent):
            continue
        rule = next((rule for rule in LIGHTS if re.search(rule[0], label)), None)
        if not rule:
            raise RuntimeError(f"No rule for the light {label}")
        _, radius, distance, fade = rule
        if radius:
            light.set_editor_property("attenuation_radius", radius)
        light.set_editor_property("max_draw_distance", distance)
        light.set_editor_property("max_distance_fade_range", fade)
        tuned += 1
    ue.log_warning(f"OPT lights={tuned}")


def tune_props(actors):
    """How far each thing can be seen, and whether it is worth a shadow."""
    tiers = {}
    for actor in actors:
        if not isinstance(actor, (ue.StaticMeshActor, ue.HouseProp)):
            continue
        part = actor.get_component_by_class(ue.StaticMeshComponent)
        if not part or not part.static_mesh or actor.get_editor_property("hidden"):
            continue
        label = actor.get_actor_label()
        _, half = actor.get_actor_bounds(False)
        size = 2.0 * max(half.x, half.y, half.z)
        prop = isinstance(actor, ue.HouseProp)
        distance = 0.0
        # settle_house.py tags whatever stands on a floor or a table.
        stands = any(str(tag).startswith("Stands.") for tag in actor.tags)
        if prop or stands or DECOR.search(label) or not STRUCTURE.search(label):
            distance = next((far for limit, far in CULL if size <= limit), 0.0)
        part.modify()
        part.set_editor_property("ld_max_draw_distance", distance)
        solid = part.get_collision_enabled() != ue.CollisionEnabled.NO_COLLISION
        if not prop:
            part.set_editor_property("generate_overlap_events", False)
        if not prop and not solid and (size <= SMALL_SHADOW or re.search(r"\| Trim |baseboard|skirting", label)):
            part.set_cast_shadow(False)
        tiers[distance] = tiers.get(distance, 0) + 1
        if distance:
            ue.log(f"OPT_CULL {distance:.0f} {size:.0f} {label}")
        elif size < 400.0:
            ue.log(f"OPT_KEEP {size:.0f} {label}")
    ue.log_warning(f"OPT cull distances={dict(sorted(tiers.items()))}")


def copy_look(source, target):
    target.set_static_mesh(source.static_mesh)
    for slot, material in enumerate(source.get_materials()):
        target.set_material(slot, material)
    target.set_collision_profile_name("NoCollision")
    target.set_editor_property("generate_overlap_events", False)
    target.set_cast_shadow(source.cast_shadow)
    for name in ("ld_max_draw_distance", "lighting_channels"):
        target.set_editor_property(name, source.get_editor_property(name))


def split_trim(actors_sub):
    """Undoes batch_trim. The scripts that place trim call this first, or a second run would lay new pieces over the merged ones."""
    for holder in actors_sub.get_all_level_actors():
        if not holder.actor_has_tag(TRIM_BATCH):
            continue
        many = holder.get_component_by_class(ue.InstancedStaticMeshComponent)
        for index, entry in enumerate(many.component_tags):
            label, folder, *tags = str(entry).split(";")
            piece = actors_sub.spawn_actor_from_class(ue.StaticMeshActor, ue.Vector(), ue.Rotator())
            piece.set_actor_label(label)
            piece.set_folder_path(folder)
            piece.tags = tags
            copy_look(many, piece.static_mesh_component)
            piece.set_actor_transform(many.get_instance_transform(index, True), False, True)
        actors_sub.destroy_actor(holder)


def batch_trim(actors_sub):
    """Repeated trim becomes one instanced mesh per look."""
    groups = {}
    for actor in actors_sub.get_all_level_actors():
        if not isinstance(actor, ue.StaticMeshActor) or not TRIM.search(actor.get_actor_label()) or actor.get_editor_property("hidden"):
            continue
        # enclose_house.py merges its own, and finds them again by their tags.
        if actor.actor_has_tag("HouseLid") or actor.actor_has_tag("HouseEnclosure"):
            continue
        part = actor.static_mesh_component
        # Some were replaced by better art and draw nothing any more.
        if not part.get_editor_property("visible") or part.get_editor_property("hidden_in_game"):
            continue
        if part.get_collision_enabled() != ue.CollisionEnabled.NO_COLLISION or part.mobility != ue.ComponentMobility.STATIC or not part.static_mesh:
            continue
        channels = part.get_editor_property("lighting_channels")
        key = (part.static_mesh.get_path_name(), tuple(m.get_path_name() if m else "" for m in part.get_materials()), bool(part.cast_shadow), float(part.ld_max_draw_distance),
               tuple(bool(channels.get_editor_property(f"channel{i}")) for i in range(3)))
        groups.setdefault(key, []).append(actor)

    subobjects = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
    library = ue.SubobjectDataBlueprintFunctionLibrary
    taken = {a.get_actor_label() for a in actors_sub.get_all_level_actors()}
    index = holders = merged = 0
    for members in groups.values():
        if len(members) < 3:
            continue
        first = members[0].static_mesh_component
        holder = actors_sub.spawn_actor_from_class(ue.Actor, ue.Vector(), ue.Rotator())
        while f"HouseISM_{index}" in taken:
            index += 1
        holder.set_actor_label(f"HouseISM_{index}")
        index += 1
        holder.set_folder_path("House/Instanced")
        holder.tags = [TRIM_BATCH]
        handles = subobjects.k2_gather_subobject_data_for_instance(holder)
        handle, _ = subobjects.add_new_subobject(ue.AddNewSubobjectParams(parent_handle=handles[0], new_class=ue.InstancedStaticMeshComponent))
        many = library.get_associated_object(library.get_data(handle))
        copy_look(first, many)
        many.component_tags = [";".join(map(str, (member.get_actor_label(), member.get_folder_path(), *member.tags))) for member in members]
        for member in members:
            many.add_instance(member.get_actor_transform(), True)
            ue.log(f"OPT_BATCH {holder.get_actor_label()} {member.get_actor_label()}")
            actors_sub.destroy_actor(member)
        # The root first: nothing static can hang from a movable parent.
        for part in (holder.root_component, many):
            part.set_mobility(ue.ComponentMobility.STATIC)
        holders += 1
        merged += len(members)
    ue.log_warning(f"OPT batched {merged} pieces of trim into {holders} instanced meshes")


def enable_nanite(actors, assets):
    """Every dense opaque mesh, and never glass."""
    meshes = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
    see_through, dense = set(), {}
    for actor in actors:
        if not isinstance(actor, (ue.StaticMeshActor, ue.HouseProp, ue.HouseTrampoline)):
            continue
        for part in actor.get_components_by_class(ue.StaticMeshComponent):
            mesh = part.static_mesh
            if not mesh or mesh.get_path_name().startswith("/Engine/"):
                continue
            if is_translucent_mesh(mesh, part):
                see_through.add(mesh.get_path_name())
            elif mesh.get_num_triangles(0) >= NANITE_TRIANGLES:
                dense.setdefault(mesh, []).append(part)
    changed = []
    for mesh, parts in dense.items():
        settings = meshes.get_nanite_settings(mesh)
        if mesh.get_path_name() in see_through or settings.get_editor_property("enabled"):
            continue
        bases = {m.get_base_material() for part in parts for m in part.get_materials() if m}
        if any(not base.get_editor_property("used_with_nanite") and not base.get_path_name().startswith("/Game/") for base in bases):
            continue
        for base in bases:
            if not base.get_editor_property("used_with_nanite"):
                base.modify()
                base.set_editor_property("used_with_nanite", True)
                assets.save_loaded_asset(base, only_if_is_dirty=False)
        settings.set_editor_property("enabled", True)
        meshes.set_nanite_settings(mesh, settings, True)
        assets.save_loaded_asset(mesh, only_if_is_dirty=False)
        changed.append(mesh.get_name())
    ue.log_warning(f"OPT nanite dense={len(dense)} changed={changed}")


def optimize_character_lods_and_textures(assets):
    skel_sub = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
    lod_updated = 0
    for path in (
        "/Game/House/Characters/Baby/BabyDiapered/SkeletalMeshes/BabyDiapered",
        "/Game/House/Characters/Mom/Mom/SkeletalMeshes/Mom",
    ):
        sk = ue.load_asset(path)
        if not sk or not skel_sub:
            continue
        before_lods = sk.get_lod_count() if hasattr(sk, "get_lod_count") else 1
        if before_lods < 3:
            ok = skel_sub.regenerate_lod(sk, 4, True)
            after_lods = sk.get_lod_count() if hasattr(sk, "get_lod_count") else before_lods
            print(f"OPT_SKEL {sk.get_name()} regenerate={ok} lods {before_lods}->{after_lods}")
            if ok and after_lods >= 3:
                assets.save_loaded_asset(sk, only_if_is_dirty=False)
                lod_updated += 1

    ar = ue.AssetRegistryHelpers.get_asset_registry()
    capped = 0
    for ad in ar.get_assets_by_path("/Game", recursive=True):
        if str(ad.asset_class_path.asset_name) != "Texture2D":
            continue
        p = str(ad.package_name)
        target_cap = None
        if "/Mannequins/Textures/" in p:
            target_cap = 1024
        elif "teeth_teeth_base" in p or "tongue_tongue" in p:
            target_cap = 512
        if target_cap is None:
            continue
        tex = ad.get_asset()
        if not tex:
            continue
        w = tex.blueprint_get_size_x()
        h = tex.blueprint_get_size_y()
        cur = int(tex.get_editor_property("max_texture_size"))
        if max(w, h) > target_cap and (cur == 0 or cur > target_cap):
            tex.modify()
            tex.set_editor_property("max_texture_size", target_cap)
            assets.save_loaded_asset(tex, only_if_is_dirty=False)
            capped += 1
    print(f"OPT_ASSETS skel_lods={lod_updated} textures_capped={capped}")


def main():
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    actors_sub = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    if not levels.load_level(MAP):
        raise RuntimeError(f"Could not open {MAP}")
    actors = actors_sub.get_all_level_actors()
    tune_lights(actors)
    tune_props(actors)
    enable_nanite(actors, assets)
    batch_trim(actors_sub)
    optimize_character_lods_and_textures(assets)
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    print("OPT_DONE Saved L_House and optimized assets cleanly")


if __name__ == "__main__":
    try:
        main()
    finally:
        ue.SystemLibrary.quit_editor()
