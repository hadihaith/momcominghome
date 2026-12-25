"""Download verified 100% Steam-commercial-safe (CC0 / SIL OFL 1.1) assets into Saved/AssetStaging
and write CREDITS_AND_LICENSES.md at the repository root.

Run with system Python:
    python Scripts/download_commercial_assets.py
"""

from __future__ import annotations

import json
import re
import shutil
import subprocess
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STAGING = ROOT / "Saved" / "AssetStaging"
MANIFEST_PATH = STAGING / "manifest.json"
CREDITS_PATH = ROOT / "CREDITS_AND_LICENSES.md"

HEADERS = {"User-Agent": "MomsComingHome-AssetPipeline/1.0"}

POLYHAVEN_MODELS = [
    ("rubber_duck_toy", "Toy / Bathroom"),
    ("throw_pillows_01", "Living / Bedroom"),
    ("potted_plant_01", "Plant / Corner"),
    ("potted_plant_02", "Plant / Corner"),
    ("alarm_clock_01", "Bedroom / Hallway"),
    ("standing_picture_frame_01", "Hallway / Decor"),
    ("standing_picture_frame_02", "Hallway / Decor"),
    ("decorative_book_set_01", "Living / Shelf"),
    ("pot_enamel_01", "Kitchen"),
    ("brass_pan_01", "Kitchen"),
    ("football", "Kids Toy"),
    ("cardboard_box_01", "Storage / Foyer"),
    ("shrub_01", "Backyard"),
    ("painted_wooden_bench", "Backyard"),
]

KENNEY_MODELS = [
    ("cube-pets", "animal-bunny.glb", "Kids Plushie"),
    ("cube-pets", "animal-cat.glb", "Kids Plushie"),
    ("cube-pets", "animal-dog.glb", "Kids Plushie"),
    ("cube-pets", "animal-elephant.glb", "Kids Plushie"),
    ("cube-pets", "animal-fox.glb", "Kids Plushie"),
    ("brick", "bevel-hq-brick-2x4.glb", "Playpen / LEGO Brick"),
    ("brick", "bevel-hq-brick-2x2.glb", "Playpen / LEGO Brick"),
    ("brick", "bevel-hq-brick-1x4.glb", "Playpen / LEGO Brick"),
    ("brick", "bevel-hq-brick-slope-2x2.glb", "Playpen / LEGO Brick"),
    ("food", "bowl-cereal.glb", "Kitchen / Dining"),
    ("food", "cookie-chocolate.glb", "Kitchen / Dining"),
    ("food", "cupcake.glb", "Kitchen / Dining"),
    ("food", "donut-sprinkles.glb", "Kitchen / Dining"),
    ("food", "cup-coffee.glb", "Kitchen / Living"),
    ("food", "apple.glb", "Kitchen / Dining"),
    ("food", "cake-birthday.glb", "Kitchen / Dining"),
    ("city-suburban", "fence-1x4.glb", "Backyard"),
    ("city-suburban", "tree-small.glb", "Backyard"),
    ("nature", "flower_redA.glb", "Backyard"),
    ("nature", "flower_yellowA.glb", "Backyard"),
]

POLYHAVEN_TEXTURES = [
    ("laminate_floor_02", "2k", "Floor PBR (Living Room)"),
    ("oak_wood_planks", "2k", "Floor PBR (Bedrooms)"),
    ("floor_tiles_06", "2k", "Floor PBR (Kitchen)"),
    ("blue_floor_tiles_01", "2k", "Floor/Wall PBR (Bathroom)"),
    ("painted_plaster_wall", "2k", "Wall PBR (Interior)"),
    ("fabric_pattern_07", "1k", "Textile PBR (Rugs/Mats)"),
    ("denim_fabric_04", "1k", "Textile PBR (Upholstery)"),
    ("concrete_floor_02", "1k", "Floor PBR (Patio/Concrete)"),
    ("leafy_grass", "1k", "Ground PBR (Backyard)"),
    ("brown_planks_03", "1k", "Wood PBR (Stairs/Fence)"),
]

GOOGLE_FONTS = [
    ("LilitaOne-Regular.ttf", "https://raw.githubusercontent.com/google/fonts/main/ofl/lilitaone/LilitaOne-Regular.ttf",
     "https://raw.githubusercontent.com/google/fonts/main/ofl/lilitaone/OFL.txt", "Juan Montoreano"),
    ("Bungee-Regular.ttf", "https://raw.githubusercontent.com/google/fonts/main/ofl/bungee/Bungee-Regular.ttf",
     "https://raw.githubusercontent.com/google/fonts/main/ofl/bungee/OFL.txt", "David Jonathan Ross"),
    ("Fredoka-Variable.ttf", "https://raw.githubusercontent.com/google/fonts/main/ofl/fredoka/Fredoka%5Bwdth%2Cwght%5D.ttf",
     "https://raw.githubusercontent.com/google/fonts/main/ofl/fredoka/OFL.txt", "Milena Brandao, Hafontia"),
    ("Rubik-Variable.ttf", "https://raw.githubusercontent.com/google/fonts/main/ofl/rubik/Rubik%5Bwght%5D.ttf",
     "https://raw.githubusercontent.com/google/fonts/main/ofl/rubik/OFL.txt", "Hubert & Fischer, Meir Sadan, Cyreal"),
]

AUDIO_SOURCES = [
    {
        "name": "UI SFX Set (Kenney)",
        "url": "https://opengameart.org/sites/default/files/UI_SFX_Set.zip",
        "page": "https://opengameart.org/content/51-ui-sound-effects-buttons-switches-and-clicks",
        "author": "Kenney",
        "license": "CC0 1.0",
        "kind": "zip",
        "filename": "UI_SFX_Set.zip",
    },
    {
        "name": "50 RPG Sound Effects (Kenney)",
        "url": "https://opengameart.org/sites/default/files/RPGsounds_Kenney.zip",
        "page": "https://opengameart.org/content/50-rpg-sound-effects",
        "author": "Kenney",
        "license": "CC0 1.0",
        "kind": "zip",
        "filename": "RPGsounds_Kenney.zip",
    },
    {
        "name": "Footsteps (TinyWorlds)",
        "url": "https://opengameart.org/sites/default/files/footsteps.zip",
        "page": "https://opengameart.org/content/footsteps-leather-cloth-armor",
        "author": "TinyWorlds",
        "license": "CC0 1.0",
        "kind": "zip",
        "filename": "footsteps.zip",
    },
    {
        "name": "Squeak Toy Sounds",
        "url": "https://opengameart.org/sites/default/files/squeak_toy.zip",
        "page": "https://opengameart.org/content/squeak-toy-sounds",
        "author": "bart",
        "license": "CC0 1.0",
        "kind": "zip",
        "filename": "squeak_toy.zip",
    },
    {
        "name": "Gastric Distress (CC0 Comedy Fart)",
        "url": "https://opengameart.org/sites/default/files/gastricdistress_bylfa_0.wav",
        "page": "https://opengameart.org/content/gastric-distress",
        "author": "LFA",
        "license": "CC0 1.0",
        "kind": "wav",
        "filename": "gastricdistress_bylfa_0.wav",
    },
    {
        "name": "40 CC0 Water / Splash / Slime SFX",
        "url": None,
        "page": "https://opengameart.org/content/40-cc0-water-splash-slime-sfx",
        "author": "rubberduck",
        "license": "CC0 1.0",
        "kind": "scrape_oga",
        "filename": "water_splash_slime",
    },
]


def fetch_bytes(url: str, timeout: int = 30) -> bytes:
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.read()


def fetch_json(url: str) -> dict:
    return json.loads(fetch_bytes(url).decode("utf-8"))


def download_file(url: str, dest: Path, force: bool = False) -> Path:
    dest.parent.mkdir(parents=True, exist_ok=True)
    if not force and dest.exists() and dest.stat().st_size > 0:
        return dest
    data = fetch_bytes(url, timeout=60)
    dest.write_bytes(data)
    return dest


def get_polyhaven_authors(asset_id: str) -> str:
    try:
        info = fetch_json(f"https://api.polyhaven.com/info/{asset_id}")
        authors = info.get("authors", {})
        if isinstance(authors, dict) and authors:
            return ", ".join(authors.keys())
    except Exception:
        pass
    return "Poly Haven Contributors"


def download_polyhaven_models(manifest: list[dict]) -> None:
    for model_id, subcat in POLYHAVEN_MODELS:
        out_dir = STAGING / "Meshes" / "PolyHaven" / model_id
        out_dir.mkdir(parents=True, exist_ok=True)
        try:
            files = fetch_json(f"https://api.polyhaven.com/files/{model_id}")
            gltf_1k = files.get("gltf", {}).get("1k", {}).get("gltf", {})
            main_url = gltf_1k.get("url")
            if not main_url:
                raise RuntimeError("Missing 1k gltf entry")
            main_name = Path(urllib.parse.urlparse(main_url).path).name
            main_dest = download_file(main_url, out_dir / main_name)
            for rel_path, meta in gltf_1k.get("include", {}).items():
                inc_url = meta.get("url")
                if inc_url:
                    download_file(inc_url, out_dir / rel_path)
            authors = get_polyhaven_authors(model_id)
            manifest.append({
                "name": model_id,
                "category": f"3D Model ({subcat})",
                "source": "Poly Haven",
                "url": f"https://polyhaven.com/a/{model_id}",
                "author": authors,
                "license": "CC0 1.0",
                "local_path": str(main_dest.relative_to(ROOT)),
                "ue_path": f"/Game/House/Imported/Meshes/PolyHaven/{model_id}",
            })
            print(f"[OK] PolyHaven model: {model_id} -> {main_name}")
        except Exception as exc:
            print(f"[FAIL] PolyHaven model {model_id}: {exc}")


def download_kenney_models(manifest: list[dict]) -> None:
    base = "https://raw.githubusercontent.com/shorepine/kenney/main/3d"
    for pack, fname, subcat in KENNEY_MODELS:
        url = f"{base}/{pack}/{fname}"
        dest = STAGING / "Meshes" / "Kenney" / pack / fname
        try:
            download_file(url, dest)
            stem = Path(fname).stem
            manifest.append({
                "name": stem,
                "category": f"3D Model ({subcat})",
                "source": f"Kenney ({pack})",
                "url": "https://kenney.nl/assets",
                "author": "Kenney",
                "license": "CC0 1.0",
                "local_path": str(dest.relative_to(ROOT)),
                "ue_path": f"/Game/House/Imported/Meshes/Kenney/{stem}",
            })
            print(f"[OK] Kenney model: {pack}/{fname}")
        except Exception as exc:
            print(f"[FAIL] Kenney model {pack}/{fname}: {exc}")


def download_polyhaven_textures(manifest: list[dict]) -> None:
    for tex_id, res, subcat in POLYHAVEN_TEXTURES:
        out_dir = STAGING / "Textures" / tex_id
        out_dir.mkdir(parents=True, exist_ok=True)
        try:
            files = fetch_json(f"https://api.polyhaven.com/files/{tex_id}")
            saved_maps = []
            for map_key, suffix in (("Diffuse", "Color"), ("nor_dx", "Normal"), ("Rough", "Rough")):
                entry = files.get(map_key, {}).get(res, {})
                fmt = "jpg" if "jpg" in entry else ("png" if "png" in entry else None)
                if not fmt:
                    continue
                url = entry[fmt]["url"]
                dest = out_dir / f"T_{tex_id}_{suffix}.{fmt}"
                download_file(url, dest)
                saved_maps.append(dest.name)
            if len(saved_maps) < 2:
                raise RuntimeError(f"Incomplete PBR maps: {saved_maps}")
            authors = get_polyhaven_authors(tex_id)
            manifest.append({
                "name": tex_id,
                "category": f"PBR Texture {res} ({subcat})",
                "source": "Poly Haven",
                "url": f"https://polyhaven.com/a/{tex_id}",
                "author": authors,
                "license": "CC0 1.0",
                "local_path": str(out_dir.relative_to(ROOT)),
                "ue_path": f"/Game/House/Imported/Textures/{tex_id}",
            })
            print(f"[OK] PolyHaven texture: {tex_id} ({res}) -> {saved_maps}")
        except Exception as exc:
            print(f"[FAIL] PolyHaven texture {tex_id}: {exc}")


def find_ffmpeg() -> str:
    exe = shutil.which("ffmpeg")
    if exe:
        return exe
    fallback = Path.home() / "AppData/Local/Microsoft/WinGet/Packages"
    for p in fallback.rglob("ffmpeg.exe"):
        return str(p)
    raise RuntimeError("ffmpeg not found on PATH")


def convert_to_wav(ffmpeg: str, src: Path, dst: Path) -> bool:
    dst.parent.mkdir(parents=True, exist_ok=True)
    if dst.exists() and dst.stat().st_size > 0:
        return True
    res = subprocess.run(
        [ffmpeg, "-y", "-i", str(src), "-ar", "44100", "-ac", "1", "-c:a", "pcm_s16le", str(dst)],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        check=False,
    )
    return res.returncode == 0 and dst.exists() and dst.stat().st_size > 44


def sanitize_stem(name: str) -> str:
    s = re.sub(r"[^A-Za-z0-9]+", "_", name).strip("_")
    return s[:40] if s else "sfx"


def download_audio(manifest: list[dict]) -> None:
    raw_dir = STAGING / "AudioRaw"
    ext_dir = STAGING / "AudioExtracted"
    wav_dir = STAGING / "AudioWav"
    raw_dir.mkdir(parents=True, exist_ok=True)
    ext_dir.mkdir(parents=True, exist_ok=True)
    wav_dir.mkdir(parents=True, exist_ok=True)
    ffmpeg = find_ffmpeg()

    for src in AUDIO_SOURCES:
        url = src["url"]
        try:
            if src["kind"] == "scrape_oga":
                html = fetch_bytes(src["page"]).decode("utf-8", errors="ignore")
                zip_matches = re.findall(r'https://opengameart\.org/sites/default/files/[^"\'\s]+\.(?:zip|7z|wav|ogg)', html)
                # Prefer real archive over audio_preview
                non_prev = [m for m in zip_matches if "audio_preview" not in m and m.lower().endswith((".zip", ".wav", ".ogg"))]
                pick = next((m for m in non_prev if m.lower().endswith(".zip")), None) or (non_prev[0] if non_prev else None)
                if not pick:
                    pick = next((m for m in zip_matches if m.lower().endswith((".ogg", ".wav"))), None)
                if not pick:
                    raise RuntimeError("No downloadable audio file found on page")
                url = pick
                src_ext = Path(urllib.parse.urlparse(url).path).suffix.lower()
                dest = raw_dir / f"{src['filename']}{src_ext}"
            else:
                dest = raw_dir / src["filename"]

            download_file(url, dest)
            print(f"[OK] Audio raw: {src['name']} -> {dest.name} ({dest.stat().st_size} bytes)")

            extracted_files: list[Path] = []
            if dest.suffix.lower() == ".zip":
                target = ext_dir / dest.stem
                target.mkdir(parents=True, exist_ok=True)
                with zipfile.ZipFile(dest, "r") as zf:
                    zf.extractall(target)
                extracted_files = [p for p in target.rglob("*") if p.is_file() and p.suffix.lower() in (".wav", ".ogg", ".mp3", ".flac")]
            else:
                extracted_files = [dest]

            converted_count = 0
            if "UI_SFX_Set" in dest.name:
                picks = sorted([p for p in extracted_files if re.search(r"click|switch|rollover|mouse|back", p.name, re.I)])[:8]
                for idx, p in enumerate(picks, 1):
                    out = wav_dir / "UI" / f"S_Imp_UI_{idx}_{sanitize_stem(p.stem)}.wav"
                    if convert_to_wav(ffmpeg, p, out):
                        converted_count += 1
            elif "RPGsounds_Kenney" in dest.name:
                doors = sorted([p for p in extracted_files if re.search(r"door|creak|latch", p.name, re.I)])[:5]
                impacts = sorted([p for p in extracted_files if re.search(r"cloth|leather|chop|wood|drop|handle", p.name, re.I)])[:5]
                steps = sorted([p for p in extracted_files if re.search(r"footstep", p.name, re.I)])[:6]
                for idx, p in enumerate(doors, 1):
                    if convert_to_wav(ffmpeg, p, wav_dir / "Doors" / f"S_Imp_Door_{idx}_{sanitize_stem(p.stem)}.wav"):
                        converted_count += 1
                for idx, p in enumerate(impacts, 1):
                    if convert_to_wav(ffmpeg, p, wav_dir / "Impacts" / f"S_Imp_Impact_{idx}_{sanitize_stem(p.stem)}.wav"):
                        converted_count += 1
                for idx, p in enumerate(steps, 1):
                    if convert_to_wav(ffmpeg, p, wav_dir / "Footsteps" / f"S_Imp_StepWood_{idx}_{sanitize_stem(p.stem)}.wav"):
                        converted_count += 1
            elif "footsteps.zip" in dest.name:
                picks = sorted(extracted_files)[:8]
                for idx, p in enumerate(picks, 1):
                    if convert_to_wav(ffmpeg, p, wav_dir / "Footsteps" / f"S_Imp_StepSurface_{idx}_{sanitize_stem(p.stem)}.wav"):
                        converted_count += 1
            elif "squeak_toy" in dest.name:
                picks = sorted(extracted_files)[:5]
                for idx, p in enumerate(picks, 1):
                    if convert_to_wav(ffmpeg, p, wav_dir / "Toys" / f"S_Imp_Squeak_{idx}_{sanitize_stem(p.stem)}.wav"):
                        converted_count += 1
            elif "gastricdistress" in dest.name:
                if convert_to_wav(ffmpeg, dest, wav_dir / "Comedy" / "S_Imp_FartCC0_1.wav"):
                    converted_count += 1
            elif "water_splash_slime" in dest.name:
                water_picks = sorted([p for p in extracted_files if re.search(r"splash|water|pour|drip", p.name, re.I)])
                if not water_picks:
                    water_picks = sorted(extracted_files)
                for idx, p in enumerate(water_picks[:6], 1):
                    if convert_to_wav(ffmpeg, p, wav_dir / "Appliances" / f"S_Imp_Water_{idx}_{sanitize_stem(p.stem)}.wav"):
                        converted_count += 1

            print(f"     -> converted {converted_count} wav file(s) from {src['name']}")
            manifest.append({
                "name": src["name"],
                "category": f"Audio SFX ({converted_count} WAVs)",
                "source": "OpenGameArt",
                "url": src["page"],
                "author": src["author"],
                "license": src["license"],
                "local_path": str(dest.relative_to(ROOT)),
                "ue_path": "/Game/House/Imported/Audio",
            })
        except Exception as exc:
            print(f"[FAIL] Audio {src['name']}: {exc}")


def download_fonts(manifest: list[dict]) -> None:
    out_dir = STAGING / "Fonts"
    out_dir.mkdir(parents=True, exist_ok=True)
    for fname, ttf_url, ofl_url, author in GOOGLE_FONTS:
        try:
            dest = download_file(ttf_url, out_dir / fname)
            stem = Path(fname).stem
            download_file(ofl_url, out_dir / f"{stem}_OFL.txt")
            manifest.append({
                "name": fname,
                "category": "Display Font",
                "source": "Google Fonts",
                "url": ttf_url,
                "author": author,
                "license": "SIL OFL 1.1",
                "local_path": str(dest.relative_to(ROOT)),
                "ue_path": f"/Game/House/Imported/Fonts/{stem}",
            })
            print(f"[OK] Font: {fname} ({dest.stat().st_size} bytes)")
        except Exception as exc:
            print(f"[FAIL] Font {fname}: {exc}")


def write_credits(manifest: list[dict]) -> None:
    lines = [
        "# Credits and Licenses — Mom's Coming Home",
        "",
        "Everything in the table below is `CC0 1.0 Public Domain` or `SIL Open Font License 1.1`, so it can ship in a commercial game on Steam.",
        "Existing project audio licenses (including the CC BY 4.0 field recording attribution) remain documented in [Content/House/Audio/AUDIO_LICENSES.md](Content/House/Audio/AUDIO_LICENSES.md).",
        "",
        "## Existing Project Attributions (Required for Steam Credits)",
        "- **Fart recordings:** \"Farts // pieruja\" by YleArkisto (https://freesound.org/s/425594/), **CC BY 4.0** (edited).",
        "- **Existing UI/Body Font (`Content/Slate/Fonts/`):** Barlow / Barlow Condensed — **SIL OFL 1.1**.",
        "- **Kenney Furniture Kit (`Content/KenneyFurniture/`):** Kenney (https://kenney.nl/assets/furniture-kit) — **CC0 1.0**.",
        "- **Mom and Kid (`Content/House/Characters/`):** made with Ara 3D Gen from MakeHuman assets — **CC0 1.0**. The license is in the packages in `ArtSource/Characters/`.",
        "",
        "## Made for this game",
        "- **`Content/House/Furniture/Crafted/` and `Content/House/Yard/`:** original models written as code in `Scripts/create_house_meshes.py`, `Scripts/create_yard_meshes.py` and `Scripts/create_room_meshes.py`.",
        "- **`Content/House/Materials/Finishes/`:** original materials from `Scripts/house_materials.py`.",
        "",
        "## Check before release",
        "Nothing in this project records the license of these. Look each one up in your Fab library and note it here.",
        "- `Content/Cute_Furniture_Free/`, `Content/DeadBodies_Poses_nikoff/`, `Content/FreeAnimationLibrary/`, `Content/FreeAnimationsPack/`, `Content/FreeSampleAnimationSet/`, `Content/Free_Sounds_Pack/`",
        "- `Content/House/Characters/Baby/BabyDiapered/`: imported from a GLB whose source was not written down.",
        "",
        "## Imported Commercial-Safe Assets (`Content/House/Imported/`)",
        "",
        "| Asset Name | Category | Source | Author | License | UE Path |",
        "| --- | --- | --- | --- | --- | --- |",
    ]
    for item in manifest:
        lines.append(
            f"| `{item['name']}` | {item['category']} | [{item['source']}]({item['url']}) | {item['author']} | **{item['license']}** | `{item['ue_path']}` |"
        )
    lines.extend([
        "",
        "## Where to get more",
        "Swap new models in through `SWAPS` in `Scripts/upgrade_house_art.py`, and add a line to this file.",
        "- **Quaternius Ultimate House Interior Pack:** CC0, https://quaternius.com/packs/ultimatehomeinterior.html",
        "- **Quixel Megascans:** Fab Standard License, claimed with your own Epic account.",
        "- **Paid, on Fab:** Suburban Stylized Pack (Nosense), American Suburban House (Barrel Bark Interactive).",
        "",
    ])
    CREDITS_PATH.write_text("\n".join(lines), encoding="utf-8")
    print(f"[OK] Wrote {CREDITS_PATH} ({len(manifest)} entries)")


def main() -> None:
    STAGING.mkdir(parents=True, exist_ok=True)
    manifest: list[dict] = []
    download_polyhaven_models(manifest)
    download_kenney_models(manifest)
    download_polyhaven_textures(manifest)
    download_audio(manifest)
    download_fonts(manifest)
    MANIFEST_PATH.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    write_credits(manifest)
    print(f"\nDONE: {len(manifest)} asset entries staged at {STAGING}")


if __name__ == "__main__":
    main()
