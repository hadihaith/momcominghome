# Credits and Licenses — Mom's Coming Home

Everything in the table below is `CC0 1.0 Public Domain` or `SIL Open Font License 1.1`, so it can ship in a commercial game on Steam.
Existing project audio licenses (including the CC BY 4.0 field recording attribution) remain documented in [Content/House/Audio/AUDIO_LICENSES.md](Content/House/Audio/AUDIO_LICENSES.md).

## Existing Project Attributions (Required for Steam Credits)
- **Fart recordings:** "Farts // pieruja" by YleArkisto (https://freesound.org/s/425594/), **CC BY 4.0** (edited).
- **Existing UI/Body Font (`Content/Slate/Fonts/`):** Barlow / Barlow Condensed — **SIL OFL 1.1**.
- **Gameplay HUD Title Font (`Content/Slate/Fonts/LilitaOne-Regular.ttf`):** Lilita One by Juan Montoreano — **SIL OFL 1.1** (licence text beside it in `OFL-LilitaOne.txt`).
- **Gameplay HUD Icons (`Content/Slate/Hud/*.svg`):** original work made for this game.
- **Kenney Furniture Kit (`Content/KenneyFurniture/`):** Kenney (https://kenney.nl/assets/furniture-kit) — **CC0 1.0**.
- **Mom and Kid (`Content/House/Characters/`):** made with Ara 3D Gen from MakeHuman assets — **CC0 1.0**. The license is in the packages in `ArtSource/Characters/`.

## Made for this game
- **`Content/House/Furniture/Crafted/` and `Content/House/Yard/`:** original models written as code in `Scripts/create_house_meshes.py`, `Scripts/create_yard_meshes.py` and `Scripts/create_room_meshes.py`.
- **`Content/House/Materials/Finishes/`:** original materials from `Scripts/house_materials.py`.

## Check before release
**These block a commercial release until they are checked.** Nothing in this project records their license, and all of them are used by `L_House` or the game code, so they ship. Look each one up in your Fab library (**My Library**, the license on the listing) and note it here. Any that asks for credit also needs a line in `SHouseSettingsPanel::BuildCredits`.
- `Content/Cute_Furniture_Free/`, `Content/DeadBodies_Poses_nikoff/`, `Content/FreeAnimationLibrary/`, `Content/FreeAnimationsPack/`, `Content/FreeSampleAnimationSet/`, `Content/Free_Sounds_Pack/`
- `Content/House/Characters/Baby/BabyDiapered/`: imported from a GLB whose source was not written down. If a generative AI tool made it, Steam's content survey asks you to disclose that. The same goes for Mom and Kid, made with Ara 3D Gen.

## Imported Commercial-Safe Assets (`Content/House/Imported/`)

| Asset Name | Category | Source | Author | License | UE Path |
| --- | --- | --- | --- | --- | --- |
| `rubber_duck_toy` | 3D Model (Toy / Bathroom) | [Poly Haven](https://polyhaven.com/a/rubber_duck_toy) | Plat251 | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/rubber_duck_toy` |
| `throw_pillows_01` | 3D Model (Living / Bedroom) | [Poly Haven](https://polyhaven.com/a/throw_pillows_01) | Serhii Khromov | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/throw_pillows_01` |
| `potted_plant_01` | 3D Model (Plant / Corner) | [Poly Haven](https://polyhaven.com/a/potted_plant_01) | Rico Cilliers | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/potted_plant_01` |
| `potted_plant_02` | 3D Model (Plant / Corner) | [Poly Haven](https://polyhaven.com/a/potted_plant_02) | Rico Cilliers | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/potted_plant_02` |
| `alarm_clock_01` | 3D Model (Bedroom / Hallway) | [Poly Haven](https://polyhaven.com/a/alarm_clock_01) | Yann Kervran, James Ray Cock | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/alarm_clock_01` |
| `standing_picture_frame_01` | 3D Model (Hallway / Decor) | [Poly Haven](https://polyhaven.com/a/standing_picture_frame_01) | James Ray Cock | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/standing_picture_frame_01` |
| `standing_picture_frame_02` | 3D Model (Hallway / Decor) | [Poly Haven](https://polyhaven.com/a/standing_picture_frame_02) | James Ray Cock | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/standing_picture_frame_02` |
| `book_encyclopedia_set_01` | 3D Model (Living / Shelf) | [Poly Haven](https://polyhaven.com/a/book_encyclopedia_set_01) | Poly Haven Contributors | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/book_encyclopedia_set_01` |
| `pot_enamel_01` | 3D Model (Kitchen) | [Poly Haven](https://polyhaven.com/a/pot_enamel_01) | Kuutti Siitonen | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/pot_enamel_01` |
| `brass_pan_01` | 3D Model (Kitchen) | [Poly Haven](https://polyhaven.com/a/brass_pan_01) | Rico Cilliers | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/brass_pan_01` |
| `football` | 3D Model (Kids Toy) | [Poly Haven](https://polyhaven.com/a/football) | Amal Kumar | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/football` |
| `cardboard_box_01` | 3D Model (Storage / Foyer) | [Poly Haven](https://polyhaven.com/a/cardboard_box_01) | Rahul Chaudhary | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/cardboard_box_01` |
| `shrub_01` | 3D Model (Backyard) | [Poly Haven](https://polyhaven.com/a/shrub_01) | Rico Cilliers | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/shrub_01` |
| `painted_wooden_bench` | 3D Model (Backyard) | [Poly Haven](https://polyhaven.com/a/painted_wooden_bench) | Kirill Sannikov | **CC0 1.0** | `/Game/House/Imported/Meshes/PolyHaven/painted_wooden_bench` |
| `animal-bunny` | 3D Model (Kids Plushie) | [Kenney (cube-pets)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/animal-bunny` |
| `animal-cat` | 3D Model (Kids Plushie) | [Kenney (cube-pets)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/animal-cat` |
| `animal-dog` | 3D Model (Kids Plushie) | [Kenney (cube-pets)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/animal-dog` |
| `animal-elephant` | 3D Model (Kids Plushie) | [Kenney (cube-pets)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/animal-elephant` |
| `animal-fox` | 3D Model (Kids Plushie) | [Kenney (cube-pets)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/animal-fox` |
| `bevel-hq-brick-2x4` | 3D Model (Playpen / LEGO Brick) | [Kenney (brick)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/bevel-hq-brick-2x4` |
| `bevel-hq-brick-2x2` | 3D Model (Playpen / LEGO Brick) | [Kenney (brick)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/bevel-hq-brick-2x2` |
| `bevel-hq-brick-1x4` | 3D Model (Playpen / LEGO Brick) | [Kenney (brick)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/bevel-hq-brick-1x4` |
| `bevel-hq-brick-slope-2x2` | 3D Model (Playpen / LEGO Brick) | [Kenney (brick)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/bevel-hq-brick-slope-2x2` |
| `bowl-cereal` | 3D Model (Kitchen / Dining) | [Kenney (food)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/bowl-cereal` |
| `cookie-chocolate` | 3D Model (Kitchen / Dining) | [Kenney (food)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/cookie-chocolate` |
| `cupcake` | 3D Model (Kitchen / Dining) | [Kenney (food)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/cupcake` |
| `donut-sprinkles` | 3D Model (Kitchen / Dining) | [Kenney (food)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/donut-sprinkles` |
| `cup-coffee` | 3D Model (Kitchen / Living) | [Kenney (food)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/cup-coffee` |
| `apple` | 3D Model (Kitchen / Dining) | [Kenney (food)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/apple` |
| `cake-birthday` | 3D Model (Kitchen / Dining) | [Kenney (food)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/cake-birthday` |
| `fence-1x4` | 3D Model (Backyard) | [Kenney (city-suburban)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/fence-1x4` |
| `tree-small` | 3D Model (Backyard) | [Kenney (city-suburban)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/tree-small` |
| `flower_redA` | 3D Model (Backyard) | [Kenney (nature)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/flower_redA` |
| `flower_yellowA` | 3D Model (Backyard) | [Kenney (nature)](https://kenney.nl/assets) | Kenney | **CC0 1.0** | `/Game/House/Imported/Meshes/Kenney/flower_yellowA` |
| `laminate_floor_02` | PBR Texture 2k (Floor PBR (Living Room)) | [Poly Haven](https://polyhaven.com/a/laminate_floor_02) | Dario Barresi, Charlotte Baglioni | **CC0 1.0** | `/Game/House/Imported/Textures/laminate_floor_02` |
| `oak_wood_planks` | PBR Texture 2k (Floor PBR (Bedrooms)) | [Poly Haven](https://polyhaven.com/a/oak_wood_planks) | Dimitrios Savva | **CC0 1.0** | `/Game/House/Imported/Textures/oak_wood_planks` |
| `floor_tiles_06` | PBR Texture 2k (Floor PBR (Kitchen)) | [Poly Haven](https://polyhaven.com/a/floor_tiles_06) | Rob Tuytel | **CC0 1.0** | `/Game/House/Imported/Textures/floor_tiles_06` |
| `blue_floor_tiles_01` | PBR Texture 2k (Floor/Wall PBR (Bathroom)) | [Poly Haven](https://polyhaven.com/a/blue_floor_tiles_01) | Rob Tuytel | **CC0 1.0** | `/Game/House/Imported/Textures/blue_floor_tiles_01` |
| `painted_plaster_wall` | PBR Texture 2k (Wall PBR (Interior)) | [Poly Haven](https://polyhaven.com/a/painted_plaster_wall) | Amal Kumar | **CC0 1.0** | `/Game/House/Imported/Textures/painted_plaster_wall` |
| `fabric_pattern_07` | PBR Texture 1k (Textile PBR (Rugs/Mats)) | [Poly Haven](https://polyhaven.com/a/fabric_pattern_07) | Rob Tuytel | **CC0 1.0** | `/Game/House/Imported/Textures/fabric_pattern_07` |
| `denim_fabric_04` | PBR Texture 1k (Textile PBR (Upholstery)) | [Poly Haven](https://polyhaven.com/a/denim_fabric_04) | colormass, Rico Cilliers | **CC0 1.0** | `/Game/House/Imported/Textures/denim_fabric_04` |
| `concrete_floor_02` | PBR Texture 1k (Floor PBR (Patio/Concrete)) | [Poly Haven](https://polyhaven.com/a/concrete_floor_02) | Rob Tuytel | **CC0 1.0** | `/Game/House/Imported/Textures/concrete_floor_02` |
| `leafy_grass` | PBR Texture 1k (Ground PBR (Backyard)) | [Poly Haven](https://polyhaven.com/a/leafy_grass) | Charlotte Baglioni | **CC0 1.0** | `/Game/House/Imported/Textures/leafy_grass` |
| `brown_planks_03` | PBR Texture 1k (Wood PBR (Stairs/Fence)) | [Poly Haven](https://polyhaven.com/a/brown_planks_03) | Rob Tuytel | **CC0 1.0** | `/Game/House/Imported/Textures/brown_planks_03` |
| `UI SFX Set (Kenney)` | Audio SFX (8 WAVs) | [OpenGameArt](https://opengameart.org/content/51-ui-sound-effects-buttons-switches-and-clicks) | Kenney | **CC0 1.0** | `/Game/House/Imported/Audio` |
| `50 RPG Sound Effects (Kenney)` | Audio SFX (16 WAVs) | [OpenGameArt](https://opengameart.org/content/50-rpg-sound-effects) | Kenney | **CC0 1.0** | `/Game/House/Imported/Audio` |
| `Footsteps (TinyWorlds)` | Audio SFX (8 WAVs) | [OpenGameArt](https://opengameart.org/content/footsteps-leather-cloth-armor) | TinyWorlds | **CC0 1.0** | `/Game/House/Imported/Audio` |
| `Squeak Toy Sounds` | Audio SFX (4 WAVs) | [OpenGameArt](https://opengameart.org/content/squeak-toy-sounds) | bart | **CC0 1.0** | `/Game/House/Imported/Audio` |
| `Gastric Distress (CC0 Comedy Fart)` | Audio SFX (1 WAVs) | [OpenGameArt](https://opengameart.org/content/gastric-distress) | LFA | **CC0 1.0** | `/Game/House/Imported/Audio` |
| `40 CC0 Water / Splash / Slime SFX` | Audio SFX (6 WAVs) | [OpenGameArt](https://opengameart.org/content/40-cc0-water-splash-slime-sfx) | rubberduck | **CC0 1.0** | `/Game/House/Imported/Audio` |
| `Character voices` (`S_Voice_*`) | Audio (17 WAVs) | `Scripts/create_comedy_audio.py` | This project | **Original work**, synthesized, no recordings | `/Game/House/Imported/Audio/Voices` |
| `LilitaOne-Regular.ttf` | Display Font | [Google Fonts](https://raw.githubusercontent.com/google/fonts/main/ofl/lilitaone/LilitaOne-Regular.ttf) | Juan Montoreano | **SIL OFL 1.1** | `/Game/House/Imported/Fonts/LilitaOne-Regular` |
| `Bungee-Regular.ttf` | Display Font | [Google Fonts](https://raw.githubusercontent.com/google/fonts/main/ofl/bungee/Bungee-Regular.ttf) | David Jonathan Ross | **SIL OFL 1.1** | `/Game/House/Imported/Fonts/Bungee-Regular` |
| `Fredoka-Variable.ttf` | Display Font | [Google Fonts](https://raw.githubusercontent.com/google/fonts/main/ofl/fredoka/Fredoka%5Bwdth%2Cwght%5D.ttf) | Milena Brandao, Hafontia | **SIL OFL 1.1** | `/Game/House/Imported/Fonts/Fredoka-Variable` |
| `Rubik-Variable.ttf` | Display Font | [Google Fonts](https://raw.githubusercontent.com/google/fonts/main/ofl/rubik/Rubik%5Bwght%5D.ttf) | Hubert & Fischer, Meir Sadan, Cyreal | **SIL OFL 1.1** | `/Game/House/Imported/Fonts/Rubik-Variable` |

## Where to get more
Swap new models in through `SWAPS` in `Scripts/upgrade_house_art.py`, and add a line to this file.
- **Quaternius Ultimate House Interior Pack:** CC0, https://quaternius.com/packs/ultimatehomeinterior.html
- **Quixel Megascans:** Fab Standard License, claimed with your own Epic account.
- **Paid, on Fab:** Suburban Stylized Pack (Nosense), American Suburban House (Barrel Bark Interactive).
