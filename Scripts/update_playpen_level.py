from pathlib import Path
import sys

import unreal as ue

sys.path.insert(0, str(Path(__file__).resolve().parent))
from refine_house_presentation import MAP, get_or_spawn, tune_lighting
from house_furniture_layout import CAGE_LOCATION, apply as apply_furniture_layout


def main():
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    if not levels.load_level(MAP):
        raise RuntimeError(f"Could not load {MAP}")
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    by_label = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    location = ue.Vector(*CAGE_LOCATION)
    cage = get_or_spawn(actors, by_label, ue.HouseCage, "Time-Out Playpen", location, ue.Rotator())
    cage.set_folder_path("Living Room")
    ue.log(f"PLAYPEN: footprint {cage.get_actor_bounds(True)}")

    seat = location + ue.Vector(0, 0, 54)
    for endpoint in ((235, 0, 54), (-235, 0, 54), (0, 165, 54), (0, -165, 54), (0, 0, 220)):
        hit = ue.SystemLibrary.capsule_trace_single(
            world, seat, location + ue.Vector(*endpoint), 21, 48, ue.TraceTypeQuery.ECC_VISIBILITY,
            False, [], ue.DrawDebugTrace.NONE, True)
        details = hit.to_tuple() if hit else None
        if not details or not details[0] or details[1] or details[9].get_path_name() != cage.get_path_name():
            raise RuntimeError(f"Playpen barrier check failed toward {endpoint}: {details}")
    center = location + ue.Vector(270, 0, 145)
    floor = ue.SystemLibrary.line_trace_single(
        world, center, center - ue.Vector(0, 0, 155), ue.TraceTypeQuery.ECC_VISIBILITY,
        False, [], ue.DrawDebugTrace.NONE, True)
    if not floor or abs(floor.to_tuple()[5].z) > 5:
        raise RuntimeError("The playpen entrance needs a clear floor")

    tune_lighting(actors, by_label)
    apply_furniture_layout(actors, ue.get_editor_subsystem(ue.EditorAssetSubsystem))
    if not levels.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    ue.log("PLAYPEN: Saved brighter lighting and verified all four sides, the roof, and gate approach.")


if __name__ == "__main__":
    main()
