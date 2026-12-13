"""Optimize L_House lighting, ISM batching, cull distances, furniture Nanite, character LODs, and textures."""

from collections import defaultdict
import unreal as ue

MAP = "/Game/House/L_House"
SHADOW_CASTERS = {"Warm overhead light", "Living window wash"}
PRACTICAL_MAX_DRAW = {
    "Living floor lamp glow": 2400.0,
    "Living table lamp glow": 2400.0,
    "Living TV bounce": 2200.0,
    "Living window bounce": 2800.0,
    "Living west bounce": 3000.0,
    "Living foreground fill": 3000.0,
    "Living sofa fill": 3200.0,
    "Master bedside glow": 2200.0,
    "Kitchen worktop glow": 2400.0,
    "Television backwash": 2000.0,
    "Playpen warm accent": 2800.0,
    "Kids room fill": 3200.0,
    "Bathroom fill": 3200.0,
    "Master room fill": 3200.0,
}

PROTECTED_LABEL_TOKENS = (
    "floor", "wall", "ceiling", "roof", "sofa", "couch", "table", "ottoman",
    "playpen", "cage", "curtain", "closet", "window", "door", "carpet", "rug",
    "mat", "bed", "bath", "toilet", "cabinet", "stair", "counter", "island"
)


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


def optimize_post_process_and_lights(actors):
    lights_adjusted = 0
    pp_cleared = 0
    for actor in actors:
        cls = actor.get_class().get_name()
        label = actor.get_actor_label()
        if cls == "PostProcessVolume":
            settings = actor.get_editor_property("settings")
            actor.modify()
            settings.set_editor_property("override_dynamic_global_illumination_method", False)
            settings.set_editor_property("override_reflection_method", False)
            actor.set_editor_property("settings", settings)
            pp_cleared += 1
        elif "Light" in cls and cls != "SkyLight":
            lc = actor.get_component_by_class(ue.LightComponent)
            if not lc:
                continue
            lc.modify()
            keep_shadow = label in SHADOW_CASTERS
            lc.set_editor_property("cast_shadows", keep_shadow)
            if cls != "DirectionalLight":
                try:
                    rad = float(lc.get_editor_property("attenuation_radius"))
                    if rad > 350.0:
                        lc.set_editor_property("attenuation_radius", round(rad * 0.88, 1))
                except Exception:
                    pass
                max_draw = PRACTICAL_MAX_DRAW.get(label, 0.0)
                if max_draw > 0.0:
                    lc.set_editor_property("max_draw_distance", max_draw)
                    lc.set_editor_property("max_distance_fade_range", 500.0)
            lights_adjusted += 1
    print(f"OPT_LIGHTS pp_cleared={pp_cleared} lights_tuned={lights_adjusted}")


def optimize_static_meshes_and_ism(actors_sub, assets):
    static_mesh_sub = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
    all_actors = actors_sub.get_all_level_actors()
    for actor in list(all_actors):
        if actor.get_actor_label().startswith("HouseISM_"):
            actors_sub.destroy_actor(actor)

    all_actors = actors_sub.get_all_level_actors()
    prop_meshes = set()
    groups = defaultdict(list)
    clutter_culled = 0
    nanite_enabled = []

    for actor in all_actors:
        if actor.get_class().get_name() == "HouseProp":
            smc = actor.get_component_by_class(ue.StaticMeshComponent)
            if smc and smc.static_mesh:
                prop_meshes.add(smc.static_mesh.get_path_name())

    def materials_support_nanite(mats):
        for mat in mats:
            if not mat:
                continue
            base_mat = mat.get_base_material() if hasattr(mat, "get_base_material") else mat
            if not base_mat or not isinstance(base_mat, ue.Material):
                continue
            if not bool(base_mat.get_editor_property("used_with_nanite")):
                if not base_mat.get_path_name().startswith("/Game/"):
                    return False
        return True

    nanite_checked = set()
    for actor in all_actors:
        if not isinstance(actor, ue.StaticMeshActor):
            continue
        smc = actor.static_mesh_component
        sm = smc.static_mesh if smc else None
        if not sm:
            continue
        sm_path = sm.get_path_name()

        if (sm_path not in nanite_checked and smc.mobility == ue.ComponentMobility.STATIC and
                not sm_path.startswith("/Engine/BasicShapes/") and sm_path not in prop_meshes):
            nanite_checked.add(sm_path)
            if not is_translucent_mesh(sm, smc) and materials_support_nanite(smc.get_materials()):
                verts = static_mesh_sub.get_number_verts(sm, 0) if static_mesh_sub else 0
                ns = sm.get_editor_property("nanite_settings")
                if verts >= 450 and ns and not ns.get_editor_property("enabled"):
                    ns.set_editor_property("enabled", True)
                    sm.modify()
                    if static_mesh_sub and hasattr(static_mesh_sub, "set_nanite_settings"):
                        static_mesh_sub.set_nanite_settings(sm, ns, True)
                    else:
                        sm.set_editor_property("nanite_settings", ns)
                    nanite_enabled.append(sm)

        if smc.mobility != ue.ComponentMobility.STATIC or len(actor.tags) > 0:
            continue

        collision_enabled = smc.get_collision_enabled()
        if collision_enabled != ue.CollisionEnabled.NO_COLLISION:
            continue

        smc.modify()
        smc.set_editor_property("generate_overlap_events", False)

        bounds = sm.get_bounds()
        world_radius = float(bounds.sphere_radius) * max(
            abs(float(actor.get_actor_scale3d().x)),
            abs(float(actor.get_actor_scale3d().y)),
            abs(float(actor.get_actor_scale3d().z)),
        )
        label_lower = actor.get_actor_label().lower()
        is_protected = any(tok in label_lower for tok in PROTECTED_LABEL_TOKENS)

        cast_shadow = bool(smc.cast_shadow)
        draw_dist = float(smc.ld_max_draw_distance)
        if not is_protected and world_radius < 75.0:
            new_dist = 1800.0 if world_radius < 35.0 else 2500.0
            if draw_dist <= 0.0 or draw_dist > new_dist:
                smc.set_editor_property("ld_max_draw_distance", new_dist)
                draw_dist = new_dist
                clutter_culled += 1
        if not is_protected and world_radius < 45.0 and cast_shadow:
            smc.set_cast_shadow(False)
            cast_shadow = False

        if not is_protected and len(smc.get_materials()) <= 2:
            mat_key = tuple(m.get_path_name() if m else "" for m in smc.get_materials())
            groups[(sm_path, mat_key, cast_shadow, draw_dist)].append(actor)

    sds = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
    ism_actors_created = 0
    ism_instances_merged = 0
    for idx, ((sm_path, mat_key, cast_shadow, draw_dist), group) in enumerate(groups.items()):
        if len(group) < 2:
            continue
        mesh = group[0].static_mesh_component.static_mesh
        mats = group[0].static_mesh_component.get_materials()
        ism_actor = actors_sub.spawn_actor_from_class(ue.Actor, ue.Vector.ZERO, ue.Rotator())
        if not ism_actor:
            continue
        ism_actor.modify()
        ism_actor.set_actor_label(f"HouseISM_{mesh.get_name()}_{idx}")
        if ism_actor.root_component:
            ism_actor.root_component.set_mobility(ue.ComponentMobility.STATIC)
        hs = sds.k2_gather_subobject_data_for_instance(ism_actor)
        if not hs:
            actors_sub.destroy_actor(ism_actor)
            continue
        params = ue.AddNewSubobjectParams(
            parent_handle=hs[0],
            new_class=ue.InstancedStaticMeshComponent,
        )
        new_handle, _fail = sds.add_new_subobject(params)
        if not ue.SubobjectDataBlueprintFunctionLibrary.is_handle_valid(new_handle):
            actors_sub.destroy_actor(ism_actor)
            continue
        data = ue.SubobjectDataBlueprintFunctionLibrary.get_data(new_handle)
        ism_comp = ue.SubobjectDataBlueprintFunctionLibrary.get_associated_object(data)
        if not ism_comp:
            actors_sub.destroy_actor(ism_actor)
            continue
        ism_comp.set_mobility(ue.ComponentMobility.STATIC)
        ism_comp.set_static_mesh(mesh)
        ism_comp.set_collision_profile_name("NoCollision")
        ism_comp.set_editor_property("generate_overlap_events", False)
        ism_comp.set_cast_shadow(cast_shadow)
        if draw_dist > 0.0:
            ism_comp.set_editor_property("ld_max_draw_distance", draw_dist)
        for slot_idx, mat in enumerate(mats):
            if mat:
                ism_comp.set_material(slot_idx, mat)
        for src in group:
            ism_comp.add_instance(src.get_actor_transform(), True)
            actors_sub.destroy_actor(src)
        ism_actors_created += 1
        ism_instances_merged += len(group)

    for sm in nanite_enabled:
        assets.save_loaded_asset(sm, only_if_is_dirty=False)

    nanite_mats_fixed = 0
    nanite_reverted = 0
    seen_mats = set()
    seen_nanite_meshes = set()
    for actor in actors_sub.get_all_level_actors():
        for comp in actor.get_components_by_class(ue.StaticMeshComponent):
            sm = comp.static_mesh
            if not sm:
                continue
            sm_path = sm.get_path_name()
            if sm_path in seen_nanite_meshes:
                continue
            seen_nanite_meshes.add(sm_path)
            ns = static_mesh_sub.get_nanite_settings(sm)
            if not ns or not ns.enabled:
                continue
            mats = list(comp.get_materials())
            if not materials_support_nanite(mats):
                ns.set_editor_property("enabled", False)
                sm.modify()
                static_mesh_sub.set_nanite_settings(sm, ns, True)
                assets.save_loaded_asset(sm, only_if_is_dirty=False)
                nanite_reverted += 1
                continue
            for mat in mats:
                if not mat:
                    continue
                base_mat = mat.get_base_material() if hasattr(mat, "get_base_material") else mat
                if not base_mat or not isinstance(base_mat, ue.Material):
                    continue
                mpath = base_mat.get_path_name()
                if mpath in seen_mats or not mpath.startswith("/Game/"):
                    continue
                seen_mats.add(mpath)
                if not bool(base_mat.get_editor_property("used_with_nanite")):
                    base_mat.modify()
                    base_mat.set_editor_property("used_with_nanite", True)
                    assets.save_loaded_asset(base_mat, only_if_is_dirty=False)
                    nanite_mats_fixed += 1

    print(
        f"OPT_MESHES clutter_culled={clutter_culled} nanite_enabled={len(nanite_enabled)} "
        f"ism_actors={ism_actors_created} ism_merged={ism_instances_merged} "
        f"nanite_mats_fixed={nanite_mats_fixed} nanite_reverted={nanite_reverted}"
    )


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
    optimize_post_process_and_lights(actors)
    optimize_static_meshes_and_ism(actors_sub, assets)
    optimize_character_lods_and_textures(assets)
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    print("OPT_DONE Saved L_House and optimized assets cleanly")


if __name__ == "__main__":
    main()
