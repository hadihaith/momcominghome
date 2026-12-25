"""Checks everything in /Game/House and the level itself, and fails loudly if anything is wrong. Changes nothing.

- Unreal's own Data Validation on every asset
- no empty material slots, and simple collision on every mesh the level uses to block players
- prop textures are capped at 1024, everything else at 2048

    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/validate_imported_assets.py -AllowCommandletRendering
"""

from collections import Counter

import unreal as ue

ASSETS = ue.EditorAssetLibrary
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
VALIDATOR = ue.get_editor_subsystem(ue.EditorValidatorSubsystem)
NATIVE = ue.HouseEditorTools

ROOT = "/Game/House"
MAP = "/Game/House/L_House"


def texture_problem(path, texture):
    size = max(texture.blueprint_get_size_x(), texture.blueprint_get_size_y())
    cap = texture.get_editor_property("max_texture_size") or size
    limit = 1024 if "/Meshes/" in path or "/Furniture/" in path else 2048
    return f"{path}: {min(size, cap)} texels, the limit is {limit}" if min(size, cap) > limit else None


def check_assets():
    problems, counts, found = [], Counter(), []
    for path in sorted(ASSETS.list_assets(ROOT, recursive=True)):
        data = ASSETS.find_asset_data(path)
        kind = str(data.asset_class_path.asset_name)
        if kind == "World":
            continue
        asset = data.get_asset()
        if not asset:
            problems.append(f"{path}: does not load")
            continue
        counts[kind] += 1
        found.append(data)
        if isinstance(asset, ue.StaticMesh):
            problems += [f"{path}: slot {n} is empty" for n, slot in enumerate(asset.static_materials) if not slot.material_interface]
        elif isinstance(asset, ue.Texture2D):
            problems += filter(None, [texture_problem(path, asset)])
    settings = ue.ValidateAssetsSettings()
    settings.set_editor_property("skip_excluded_directories", False)
    settings.set_editor_property("show_if_no_failures", False)
    _, results = VALIDATOR.validate_assets_with_settings(found, settings)
    if results.num_checked < len(found) or results.num_invalid:
        problems.append(f"Data Validation: {results.num_invalid} invalid, {results.num_checked} of {len(found)} checked (see the log)")
    return problems, counts, results


def check_level():
    if not LEVELS.load_level(MAP):
        return [f"Could not open {MAP}"], 0
    problems, blocking = [], 0
    for actor in ACTORS.get_all_level_actors():
        for component in actor.get_components_by_class(ue.StaticMeshComponent):
            mesh = component.static_mesh
            if not mesh:
                continue
            label = actor.get_actor_label()
            problems += [f"{label}: slot {n} has no material" for n in range(component.get_num_materials()) if not component.get_material(n)]
            if actor.get_actor_enable_collision() and component.get_collision_response_to_channel(ue.CollisionChannel.ECC_PAWN) == ue.CollisionResponseType.ECR_BLOCK \
                    and component.get_collision_enabled() != ue.CollisionEnabled.NO_COLLISION:
                blocking += 1
                if NATIVE.count_simple_collision(mesh) == 0:
                    problems.append(f"{label}: blocks players, but {mesh.get_name()} has no simple collision")
    return problems, blocking


def main():
    problems, counts, results = check_assets()
    more, blocking = check_level()
    problems += more
    for problem in problems:
        ue.log_error(f"VALIDATE: {problem}")
    ue.log_warning(f"VALIDATE: {sum(counts.values())} assets ({results.num_valid} valid, {results.num_invalid} invalid, {results.num_warnings} with warnings), "
                   f"{blocking} blocking meshes in the level, {len(problems)} problems. {dict(counts.most_common(9))}")


if __name__ == "__main__":
    main()
