"""Rebuild the baby's detail levels from the source mesh: light enough for eight kids, and with no stray vertices.

The asset is modelled 0.85 units tall, where the engine's own reduction throws vertices far outside the body, so
this one reduces a copy 100 times that size. Level 0 keeps the full 300,000-triangle mesh as the source for the
others. The minimum level is 1, so the game never draws it and a packaged build does not contain it.
Run with -EnablePlugins=GeometryScripting.
"""

import unreal as ue

PATH = "/Game/House/Characters/Baby/BabyDiapered/SkeletalMeshes/BabyDiapered"
SCALE = 100.0
TRIANGLES = (36000, 14000, 5500)
SCREEN_SIZES = (1.0, 0.99, 0.32, 0.13)

assets = ue.GeometryScript_AssetUtils
queries = ue.GeometryScript_MeshQueries


def bounds(mesh):
    box = queries.get_mesh_bounding_box(mesh)
    return [getattr(corner, axis) for corner in (box.min, box.max) for axis in "xyz"]


def read(asset, kind, index):
    mesh = ue.new_object(ue.DynamicMesh)
    _, outcome = assets.copy_mesh_from_skeletal_mesh(
        asset, mesh, ue.GeometryScriptCopyMeshFromAssetOptions(), ue.GeometryScriptMeshReadLOD(kind, index))
    if outcome != ue.GeometryScriptOutcomePins.SUCCESS:
        raise RuntimeError(f"Could not read level {index} of the baby mesh")
    return mesh


def check(mesh, limits, name):
    """Every vertex must stay within a millimetre or so of the original body."""
    box = bounds(mesh)
    slack = 0.02 * (limits[5] - limits[2])
    if any(value < limit - slack for value, limit in zip(box[:3], limits[:3])) or \
            any(value > limit + slack for value, limit in zip(box[3:], limits[3:])):
        raise RuntimeError(f"{name} has vertices outside the body: {box}")


def main():
    baby = ue.load_asset(PATH)
    editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
    full = read(baby, ue.GeometryScriptLODType.SOURCE_MODEL, 0)
    limits = bounds(full)
    weld = ue.GeometryScriptWeldEdgesOptions()
    weld.set_editor_property("tolerance", 0.001)
    work = read(baby, ue.GeometryScriptLODType.SOURCE_MODEL, 0)
    ue.GeometryScript_MeshTransforms.scale_mesh(work, ue.Vector(SCALE, SCALE, SCALE))
    ue.GeometryScript_MeshRepair.weld_mesh_edges(work, weld)
    ue.log_warning(f"BABY source {full.get_triangle_count()} triangles, welded to {queries.get_vertex_count(work)} vertices")

    for index, triangles in enumerate(TRIANGLES, 1):
        ue.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(work, triangles, ue.GeometryScriptSimplifyMeshOptions())
        level = ue.new_object(ue.DynamicMesh)
        ue.GeometryScript_MeshEdits.append_mesh(level, work, ue.Transform(scale=[1 / SCALE] * 3))
        check(level, limits, f"Level {index}")
        ue.GeometryScript_BoneWeights.transfer_bone_weights_from_mesh(full, level, ue.GeometryScriptTransferBoneWeightsOptions())
        options = ue.GeometryScriptCopyMeshToAssetOptions()
        options.set_editor_property("enable_recompute_tangents", True)
        target = ue.GeometryScriptMeshWriteLOD()
        target.set_editor_property("lod_index", index)
        _, outcome = assets.copy_mesh_to_skeletal_mesh(level, baby, options, target)
        if outcome != ue.GeometryScriptOutcomePins.SUCCESS:
            raise RuntimeError(f"Could not write level {index}")

    if not ue.HouseEditorTools.set_lod_range(baby, SCREEN_SIZES, 1):
        raise RuntimeError("Could not set the detail range")
    for index in range(1, editor.get_lod_count(baby)):
        built = read(baby, ue.GeometryScriptLODType.RENDER_DATA, index)
        check(built, limits, f"Built level {index}")
        ue.log_warning(f"BABY level {index}: {built.get_triangle_count()} triangles, {editor.get_num_verts(baby, index)} vertices")
    ue.EditorAssetLibrary.save_loaded_asset(baby, only_if_is_dirty=False)


main()
