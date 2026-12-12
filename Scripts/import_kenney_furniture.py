"""Download CC0 Kenney Furniture Kit .glb models and import them into /Game/KenneyFurniture."""

from pathlib import Path
import urllib.request
import unreal as ue


ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
STATIC_MESH_SUBSYS = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)

RAW_DIR = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "KenneyFurnitureRaw"
DEST_PATH = "/Game/KenneyFurniture"
BASE_URL = "https://raw.githubusercontent.com/shorepine/kenney/main/3d/furniture"

MODELS = [
    # Living Room / Entry
    "televisionModern.glb",
    "cabinetTelevisionDoors.glb",
    "speaker.glb",
    "bookcaseOpen.glb",
    "bookcaseClosedDoors.glb",
    "coatRackStanding.glb",
    "rugRounded.glb",
    "rugDoormat.glb",
    "lampRoundFloor.glb",
    "lampRoundTable.glb",
    "ceilingFan.glb",
    # Kitchen
    "kitchenStove.glb",
    "hoodModern.glb",
    "kitchenSink.glb",
    "kitchenCoffeeMachine.glb",
    "toaster.glb",
    "kitchenBlender.glb",
    "kitchenBar.glb",
    "stoolBar.glb",
    "trashcan.glb",
    # Bathroom
    "showerRound.glb",
    "bathroomMirror.glb",
    "bathroomCabinet.glb",
    "washerDryerStacked.glb",
    # Bedrooms
    "bedBunk.glb",
    "cardboardBoxClosed.glb",
    "cardboardBoxOpen.glb",
    "laptop.glb",
    "radio.glb",
]


def has_simple_collision(mesh) -> bool:
    if not mesh:
        return False
    try:
        if STATIC_MESH_SUBSYS and STATIC_MESH_SUBSYS.get_simple_collision_count(mesh) > 0:
            return True
    except Exception:
        pass
    try:
        bs = mesh.get_editor_property("body_setup")
        if bs:
            agg = bs.get_editor_property("agg_geom")
            total = (
                len(agg.get_editor_property("box_elems"))
                + len(agg.get_editor_property("sphere_elems"))
                + len(agg.get_editor_property("capsule_elems"))
                + len(agg.get_editor_property("convex_elems"))
            )
            return total > 0
    except Exception:
        pass
    return False


def ensure_simple_collision(mesh) -> bool:
    if has_simple_collision(mesh):
        return True
    if not mesh:
        return False

    if STATIC_MESH_SUBSYS:
        try:
            added = STATIC_MESH_SUBSYS.add_simple_collisions(mesh, ue.ScriptCollisionShapeType.BOX)
            if added > 0:
                ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False)
                return True
        except Exception:
            pass

    try:
        bs = mesh.get_editor_property("body_setup")
        if not bs:
            bs = ue.BodySetup(outer=mesh)
            mesh.set_editor_property("body_setup", bs)
        bounds = mesh.get_bounding_box()
        center = ue.Vector(
            0.5 * (bounds.min.x + bounds.max.x),
            0.5 * (bounds.min.y + bounds.max.y),
            0.5 * (bounds.min.z + bounds.max.z),
        )
        box = ue.KBoxElem()
        box.set_editor_property("center", center)
        box.set_editor_property("x", max(1.0, bounds.max.x - bounds.min.x))
        box.set_editor_property("y", max(1.0, bounds.max.y - bounds.min.y))
        box.set_editor_property("z", max(1.0, bounds.max.z - bounds.min.z))
        agg = bs.get_editor_property("agg_geom")
        elems = list(agg.get_editor_property("box_elems"))
        elems.append(box)
        agg.set_editor_property("box_elems", elems)
        bs.set_editor_property("agg_geom", agg)
        bs.set_editor_property("collision_trace_flag", ue.CollisionTraceFlag.CTF_USE_DEFAULT)
        mesh.set_editor_property("body_setup", bs)
        ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False)
        return has_simple_collision(mesh)
    except Exception as exc:
        ue.log_warning(f"MomsComingHome: KBoxElem failed for {mesh.get_name()}: {exc}")
    return False


def download_models() -> list[Path]:
    RAW_DIR.mkdir(parents=True, exist_ok=True)
    downloaded: list[Path] = []
    for name in MODELS:
        dest = RAW_DIR / name
        if dest.exists() and dest.stat().st_size > 0:
            downloaded.append(dest)
            continue
        url = f"{BASE_URL}/{name}"
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "MomsComingHome-UE5/1.0"})
            with urllib.request.urlopen(req, timeout=20) as resp:
                data = resp.read()
            if data:
                dest.write_bytes(data)
                downloaded.append(dest)
                ue.log(f"MomsComingHome: downloaded {name} ({len(data)} bytes)")
        except Exception as exc:
            ue.log_warning(f"MomsComingHome: download failed for {url}: {exc}")
    return downloaded


def main():
    files = download_models()
    ue.log(f"MomsComingHome: ready to import {len(files)}/{len(MODELS)} Kenney .glb files")

    tasks = []
    for fpath in files:
        stem = fpath.stem
        target_pkg = f"{DEST_PATH}/{stem}"
        # Skip already-imported assets if static mesh exists under /Game/KenneyFurniture
        task = ue.AssetImportTask()
        task.set_editor_property("filename", str(fpath))
        task.set_editor_property("destination_path", DEST_PATH)
        task.set_editor_property("destination_name", stem)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        task.set_editor_property("replace_existing", True)
        tasks.append(task)

    if tasks:
        TOOLS.import_asset_tasks(tasks)

    asset_paths = ASSETS.list_assets(DEST_PATH, recursive=True)
    mesh_count = 0
    for asset_path in sorted(asset_paths):
        obj = ASSETS.load_asset(asset_path)
        if isinstance(obj, ue.StaticMesh):
            mesh_count += 1
            ensure_simple_collision(obj)
            b = obj.get_bounding_box()
            sx = b.max.x - b.min.x
            sy = b.max.y - b.min.y
            sz = b.max.z - b.min.z
            cx = 0.5 * (b.min.x + b.max.x)
            cy = 0.5 * (b.min.y + b.max.y)
            cz = 0.5 * (b.min.z + b.max.z)
            ue.log(
                f"KENNEY_MESH {obj.get_path_name()}: "
                f"size=({sx:.1f}, {sy:.1f}, {sz:.1f}) "
                f"center=({cx:.1f}, {cy:.1f}, {cz:.1f}) minz={b.min.z:.1f}"
            )

    ue.log(f"MomsComingHome: Kenney import complete (total_assets={len(asset_paths)}, static_meshes={mesh_count})")


if __name__ == "__main__":
    main()
