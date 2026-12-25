"""Re-import Kenney GLBs now that Textures/colormap.png is present, cap textures to 512px, ensure collision."""

from pathlib import Path
import unreal as ue

ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
SM_SUBSYS = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)

PROJECT_DIR = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
K_ROOT = PROJECT_DIR / "Saved" / "AssetStaging" / "Meshes" / "Kenney"
DEST_BASE = "/Game/House/Imported/Meshes/Kenney"
SMALL_PACKS = {"cube-pets", "brick", "food"}


def main():
    tasks = []
    for glb in sorted(K_ROOT.rglob("*.glb")):
        pack = glb.parent.name
        if pack == "nature":
            continue
        dest = f"{DEST_BASE}/{pack}"
        if not ASSETS.does_directory_exist(dest):
            ASSETS.make_directory(dest)
        t = ue.AssetImportTask()
        t.set_editor_property("filename", str(glb))
        t.set_editor_property("destination_path", dest)
        t.set_editor_property("destination_name", glb.stem)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", True)
        t.set_editor_property("replace_existing", True)
        tasks.append(t)

    if tasks:
        TOOLS.import_asset_tasks(tasks)

    fallback = ASSETS.load_asset("/Game/House/Imported/Materials/MI_PBR_WarmPlasterWall")
    meshes = 0
    tex_capped = 0
    for p in sorted(ASSETS.list_assets(DEST_BASE, recursive=True)):
        obj = ASSETS.load_asset(p)
        if isinstance(obj, ue.Texture2D):
            cap = 512 if any(f"/{sp}/" in p for sp in SMALL_PACKS) else 1024
            obj.modify()
            obj.set_editor_property("max_texture_size", cap)
            ASSETS.save_loaded_asset(obj, only_if_is_dirty=False)
            tex_capped += 1
        elif isinstance(obj, ue.StaticMesh):
            meshes += 1
            if SM_SUBSYS.get_simple_collision_count(obj) == 0:
                SM_SUBSYS.add_simple_collisions(obj, ue.ScriptCollisionShapeType.BOX)
            for idx, sm_slot in enumerate(obj.get_editor_property("static_materials")):
                if sm_slot.material_interface is None and fallback:
                    obj.set_material(idx, fallback)
            ASSETS.save_loaded_asset(obj, only_if_is_dirty=False)

    ue.log(f"ReimportKenney: done (tasks={len(tasks)}, meshes={meshes}, textures_capped={tex_capped})")


if __name__ == "__main__":
    main()
