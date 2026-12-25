r"""Import and standardize all staged CC0/OFL assets from Saved/AssetStaging into /Game/House/Imported/.

Run via:
    UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/import_and_standardize_assets.py -AllowCommandletRendering -unattended -nop4 -abslog="d:\hns\Saved\Logs\ImportAssets.log"
"""

from __future__ import annotations

from pathlib import Path
import sys

import unreal as ue

sys.path.insert(0, str(Path(__file__).resolve().parent))
import house_materials

ASSETS = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
NATIVE = ue.HouseEditorTools

PROJECT_DIR = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
STAGING = PROJECT_DIR / "Saved" / "AssetStaging"

IMPORTED_ROOT = "/Game/House/Imported"
TEX_ROOT = f"{IMPORTED_ROOT}/Textures"
MAT_ROOT = f"{IMPORTED_ROOT}/Materials"
MESH_ROOT = f"{IMPORTED_ROOT}/Meshes"
AUDIO_ROOT = f"{IMPORTED_ROOT}/Audio"
FONT_ROOT = f"{IMPORTED_ROOT}/Fonts"

HERO_TEX_IDS = {
    "laminate_floor_02",
    "oak_wood_planks",
    "floor_tiles_06",
    "blue_floor_tiles_01",
    "painted_plaster_wall",
}

SMALL_PROP_PACKS = {"cube-pets", "brick", "food"}

def make_dirs():
    for path in (
        TEX_ROOT,
        MAT_ROOT,
        f"{MESH_ROOT}/PolyHaven",
        f"{MESH_ROOT}/Kenney",
        f"{AUDIO_ROOT}/Footsteps",
        f"{AUDIO_ROOT}/Toys",
        f"{AUDIO_ROOT}/Doors",
        f"{AUDIO_ROOT}/Impacts",
        f"{AUDIO_ROOT}/Appliances",
        f"{AUDIO_ROOT}/Comedy",
        f"{AUDIO_ROOT}/UI",
        FONT_ROOT,
    ):
        if not ASSETS.does_directory_exist(path):
            ASSETS.make_directory(path)


def import_pbr_textures():
    tex_root = STAGING / "Textures"
    if not tex_root.exists():
        return
    tasks = []
    meta = []
    for folder in sorted(tex_root.iterdir()):
        if not folder.is_dir():
            continue
        tex_id = folder.name
        dest_pkg = f"{TEX_ROOT}/{tex_id}"
        if not ASSETS.does_directory_exist(dest_pkg):
            ASSETS.make_directory(dest_pkg)
        for img in sorted(folder.glob("*")):
            if img.suffix.lower() not in (".jpg", ".jpeg", ".png"):
                continue
            t = ue.AssetImportTask()
            t.set_editor_property("filename", str(img))
            t.set_editor_property("destination_path", dest_pkg)
            t.set_editor_property("destination_name", img.stem)
            t.set_editor_property("automated", True)
            t.set_editor_property("save", False)
            t.set_editor_property("replace_existing", True)
            tasks.append(t)
            meta.append((tex_id, img.stem))

    if tasks:
        TOOLS.import_asset_tasks(tasks)

    result = set()
    for tex_id, stem in meta:
        asset_path = f"{TEX_ROOT}/{tex_id}/{stem}"
        tex = ASSETS.load_asset(asset_path)
        if not isinstance(tex, ue.Texture2D):
            continue
        max_size = 2048 if tex_id in HERO_TEX_IDS else 1024
        tex.modify()
        tex.set_editor_property("max_texture_size", max_size)
        if stem.endswith("_Normal"):
            tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("lod_group", ue.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        elif stem.endswith("_Rough"):
            tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_GRAYSCALE)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("lod_group", ue.TextureGroup.TEXTUREGROUP_WORLD)
        else:
            tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("lod_group", ue.TextureGroup.TEXTUREGROUP_WORLD)
        ASSETS.save_loaded_asset(tex, only_if_is_dirty=False)
        result.add(tex_id)
    ue.log(f"ImportedAssets: imported {len(result)} PBR texture sets")


def import_meshes():
    # Poly Haven models (.gltf)
    ph_root = STAGING / "Meshes" / "PolyHaven"
    if ph_root.exists():
        for model_dir in sorted(ph_root.iterdir()):
            if not model_dir.is_dir():
                continue
            gltf_files = list(model_dir.glob("*.gltf"))
            if not gltf_files:
                continue
            dest = f"{MESH_ROOT}/PolyHaven/{model_dir.name}"
            if not ASSETS.does_directory_exist(dest):
                ASSETS.make_directory(dest)
            t = ue.AssetImportTask()
            t.set_editor_property("filename", str(gltf_files[0]))
            t.set_editor_property("destination_path", dest)
            t.set_editor_property("destination_name", model_dir.name)
            t.set_editor_property("automated", True)
            t.set_editor_property("save", True)
            t.set_editor_property("replace_existing", True)
            try:
                TOOLS.import_asset_tasks([t])
            except Exception as exc:
                ue.log_warning(f"ImportedAssets: PolyHaven import failed for {model_dir.name}: {exc}")

    # Kenney models (.glb)
    k_root = STAGING / "Meshes" / "Kenney"
    if k_root.exists():
        for glb in sorted(k_root.rglob("*.glb")):
            pack = glb.parent.name
            dest = f"{MESH_ROOT}/Kenney/{pack}"
            if not ASSETS.does_directory_exist(dest):
                ASSETS.make_directory(dest)
            t = ue.AssetImportTask()
            t.set_editor_property("filename", str(glb))
            t.set_editor_property("destination_path", dest)
            t.set_editor_property("destination_name", glb.stem)
            t.set_editor_property("automated", True)
            t.set_editor_property("save", True)
            t.set_editor_property("replace_existing", True)
            try:
                TOOLS.import_asset_tasks([t])
            except Exception as exc:
                ue.log_warning(f"ImportedAssets: Kenney import failed for {glb.name}: {exc}")

    # Standardize all imported meshes & cap embedded prop textures
    mesh_count = 0
    tex_capped = 0
    fallback_mat = ASSETS.load_asset(f"{MAT_ROOT}/MI_PBR_WarmPlasterWall") or ASSETS.load_asset("/Engine/BasicShapes/BasicShapeMaterial")
    for asset_path in sorted(ASSETS.list_assets(MESH_ROOT, recursive=True)):
        obj = ASSETS.load_asset(asset_path)
        if isinstance(obj, ue.Texture2D):
            is_small = any(f"/{p}/" in asset_path for p in SMALL_PROP_PACKS)
            cap = 512 if is_small else 1024
            if obj.get_editor_property("max_texture_size") == 0 or obj.get_editor_property("max_texture_size") > cap:
                obj.modify()
                obj.set_editor_property("max_texture_size", cap)
                ASSETS.save_loaded_asset(obj, only_if_is_dirty=False)
                tex_capped += 1
        elif isinstance(obj, ue.StaticMesh):
            mesh_count += 1
            # Ensure no empty material slots
            num_mats = obj.get_editor_property("static_materials")
            for idx, sm_slot in enumerate(num_mats):
                if sm_slot.material_interface is None and fallback_mat:
                    obj.set_material(idx, fallback_mat)
            # One tight hull, and lighter detail levels for the dense ones.
            if not NATIVE.standardize_static_mesh(obj, "hull", 2500):
                raise RuntimeError(f"Could not prepare {asset_path}")
            ASSETS.save_loaded_asset(obj, only_if_is_dirty=False)
            b = obj.get_bounding_box()
            ue.log(
                f"IMP_MESH {obj.get_path_name()} size=({b.max.x-b.min.x:.1f},{b.max.y-b.min.y:.1f},{b.max.z-b.min.z:.1f}) minz={b.min.z:.1f}"
            )
    ue.log(f"ImportedAssets: standardized {mesh_count} static meshes, capped {tex_capped} prop textures")


def create_random_cue(cue_name: str, dest_dir: str, waves: list[object], sfx_class):
    if not waves:
        return
    path = f"{dest_dir}/{cue_name}"
    cue = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if not cue:
        cue = TOOLS.create_asset(cue_name, dest_dir, ue.SoundCue, ue.SoundCueFactoryNew())
    if not cue:
        return
    if sfx_class:
        cue.set_editor_property("sound_class_object", sfx_class)
    try:
        mod = ue.new_object(ue.SoundNodeModulator, outer=cue)
        mod.set_editor_property("pitch_min", 0.92)
        mod.set_editor_property("pitch_max", 1.08)
        mod.set_editor_property("volume_min", 0.92)
        mod.set_editor_property("volume_max", 1.05)

        rnd = ue.new_object(ue.SoundNodeRandom, outer=cue)
        children = []
        for w in waves:
            wp = ue.new_object(ue.SoundNodeWavePlayer, outer=cue)
            wp.set_editor_property("sound_wave_asset_ptr", w)
            children.append(wp)
        rnd.set_editor_property("child_nodes", children)
        mod.set_editor_property("child_nodes", [rnd])
        cue.set_editor_property("first_node", mod)
        if hasattr(cue, "link_graph_nodes_from_sound_nodes"):
            cue.link_graph_nodes_from_sound_nodes()
        ASSETS.save_loaded_asset(cue, only_if_is_dirty=False)
    except Exception as exc:
        ue.log_warning(f"ImportedAssets: SoundCue build skipped for {cue_name}: {exc}")


def import_audio():
    wav_root = STAGING / "AudioWav"
    if not wav_root.exists():
        return
    sfx_class = ASSETS.load_asset("/Game/House/Audio/Mix/SCL_HouseSFX")
    tasks = []
    imported_meta = []
    for wav in sorted(wav_root.rglob("*.wav")):
        sub = wav.parent.name
        dest = f"{AUDIO_ROOT}/{sub}"
        t = ue.AssetImportTask()
        t.set_editor_property("filename", str(wav))
        t.set_editor_property("destination_path", dest)
        t.set_editor_property("destination_name", wav.stem)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", True)
        t.set_editor_property("replace_existing", True)
        tasks.append(t)
        imported_meta.append((sub, f"{dest}/{wav.stem}"))

    if tasks:
        TOOLS.import_asset_tasks(tasks)

    by_group: dict[str, list[object]] = {}
    for sub, apath in imported_meta:
        w = ASSETS.load_asset(apath)
        if isinstance(w, ue.SoundWave):
            if sfx_class:
                w.set_editor_property("sound_class_object", sfx_class)
                ASSETS.save_loaded_asset(w, only_if_is_dirty=False)
            by_group.setdefault(sub, []).append(w)

    create_random_cue("SC_Imp_UiClick", f"{AUDIO_ROOT}/UI", by_group.get("UI", []), sfx_class)
    create_random_cue("SC_Imp_DoorCreak", f"{AUDIO_ROOT}/Doors", by_group.get("Doors", []), sfx_class)
    create_random_cue("SC_Imp_ImpactThud", f"{AUDIO_ROOT}/Impacts", by_group.get("Impacts", []), sfx_class)
    create_random_cue("SC_Imp_Footstep", f"{AUDIO_ROOT}/Footsteps", by_group.get("Footsteps", []), sfx_class)
    create_random_cue("SC_Imp_ToySqueak", f"{AUDIO_ROOT}/Toys", by_group.get("Toys", []), sfx_class)
    create_random_cue("SC_Imp_WaterSplash", f"{AUDIO_ROOT}/Appliances", by_group.get("Appliances", []), sfx_class)
    create_random_cue("SC_Imp_FartCC0", f"{AUDIO_ROOT}/Comedy", by_group.get("Comedy", []), sfx_class)
    ue.log(f"ImportedAssets: imported {sum(len(v) for v in by_group.values())} SoundWaves across {len(by_group)} audio groups")


def import_fonts():
    font_dir = STAGING / "Fonts"
    if not font_dir.exists():
        return
    count = 0
    for ttf in sorted(font_dir.glob("*.ttf")):
        stem = ttf.stem.replace("[wdth,wght]", "").replace("[wght]", "").replace("-", "_")
        dest_name = f"FF_{stem}"
        t = ue.AssetImportTask()
        t.set_editor_property("filename", str(ttf))
        t.set_editor_property("destination_path", FONT_ROOT)
        t.set_editor_property("destination_name", dest_name)
        t.set_editor_property("automated", True)
        t.set_editor_property("save", True)
        t.set_editor_property("replace_existing", True)
        TOOLS.import_asset_tasks([t])

        ff = ASSETS.load_asset(f"{FONT_ROOT}/{dest_name}")
        if ff:
            count += 1
    ue.log(f"ImportedAssets: imported {count} display font(s)")


def main():
    make_dirs()
    import_pbr_textures()
    house_materials.build_all()
    import_meshes()
    import_audio()
    import_fonts()
    ue.log("ImportedAssets: ALL DONE")


if __name__ == "__main__":
    main()
