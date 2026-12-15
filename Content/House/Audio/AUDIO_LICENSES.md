# Audio sources and licenses

## Original procedural audio (this project)

These sounds were synthesized from scratch by `Scripts/create_comedy_audio.py`, using oscillators, noise and resonant filters written in plain Python. No samples, recordings or third-party sound libraries were used. They are original work owned by the project, with no third-party license, attribution or royalty obligations. They are safe for commercial release on Steam.

| Asset | Folder | Length | Source |
| --- | --- | --- | --- |
| S_BabyCry_Wail | Crying | 2.63 s | `make_cry_wail` (seed 11) |
| S_BabyCry_Sob | Crying | 2.97 s | `make_cry_sob` (seed 12) |
| S_BabyCry_Hiccup | Crying | 2.69 s | `make_cry_hiccup` (seed 13) |
| SC_BabyCry | Crying | cue | Random no-repeat, pitch 0.92–1.08, falloff 2800 |
| S_Fart_Squeaker | Farts | 0.60 s | `make_fart_squeaker` (seed 21) |
| S_Fart_ClassicRip | Farts | 1.00 s | `make_fart_classic` (seed 22) |
| S_Fart_Bubbly | Farts | 0.85 s | `make_fart_bubbly` (seed 23) |
| S_Fart_TubaToot | Farts | 0.80 s | `make_fart_tuba` (seed 24) |
| S_Fart_Flutter | Farts | 1.20 s | `make_fart_flutter` (seed 25) |
| S_Fart_Sneaky | Farts | 1.36 s | `make_fart_sneaky` (seed 26) |
| SC_Fart | Farts | cue | Random no-repeat, pitch 0.90–1.12, falloff 2200 |
| S_MomEw_Cough | Mom | 1.18 s | `make_mom_ew` (seed 31) |
| S_MomEw_Ugh | Mom | 1.43 s | `make_mom_ugh` (seed 32) |
| SC_MomEw | Mom | cue | Random no-repeat, pitch 0.96–1.04, falloff 2000 |

Generated 2026-12-15. The seeds are fixed, so rerunning the script reproduces the same files.

## Optional CC0 replacements (not used, unverified)

Automated downloads were blocked (OpenGameArt returned HTTP 403), so no third-party audio is in the project. To swap in recorded sounds later, check each page's license yourself before downloading. Only use files marked **CC0 1.0 / Public Domain**. "Attribution" or "NonCommercial" licenses are not equivalent. Log the URL, author and license here.

- Freesound, CC0 filter, "baby cry": https://freesound.org/search/?q=baby+cry&f=license%3A%22Creative+Commons+0%22
- Freesound, CC0 filter, "fart": https://freesound.org/search/?q=fart&f=license%3A%22Creative+Commons+0%22
- Freesound, CC0 filter, "cough": https://freesound.org/search/?q=cough&f=license%3A%22Creative+Commons+0%22
- OpenGameArt, CC0 sound effects: https://opengameart.org/art-search-advanced?field_art_type_tid%5B%5D=13&field_art_licenses_tid%5B%5D=4

To replace a sound, import the new WAV over the asset of the same name, or add it to the folder and rerun the cue build.
