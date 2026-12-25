# Audio sources and licenses

## Recorded farts: CC BY 4.0, credit required

The six fart sounds are real recordings cut from one field recording. The license allows commercial use and needs no royalties, but **the game's credits must include the attribution line below**. A Steam release is fine as long as the credit ships with it.

- **Work:** "Farts // pieruja"
- **Author:** YleArkisto (the Finnish Broadcasting Company Yle's sound archive)
- **Source:** https://freesound.org/s/425594/
- **Mirror used for the download:** https://commons.wikimedia.org/wiki/File:425594_ylearkisto_farts-pieruja.wav (uploaded to Commons by Zache; the Commons page lists CC BY 3.0, while Freesound lists CC BY 4.0. Both allow commercial use with credit.)
- **License:** Creative Commons Attribution 4.0, https://creativecommons.org/licenses/by/4.0/
- **Changes:** the clips were cut out, mixed to mono, high-passed at 40 Hz, normalized to −1 dBFS and faded. In-game the pitch varies by ±8%.

**Credit line to ship:** `Fart sounds: "Farts // pieruja" by YleArkisto (freesound.org/s/425594), CC BY 4.0, edited.`

`Scripts/import_real_farts.py` cuts the clips and imports them. The 80 MB source WAV lives in `Saved/HouseGenerator/Sources` and is not in git.

| Asset | Length | Source range (s) |
| --- | --- | --- |
| S_Fart_Real_Thunder | 1.58 s | 284.82–286.22 |
| S_Fart_Real_Rumble | 1.69 s | 280.81–282.32 |
| S_Fart_Real_Pop | 0.75 s | 211.74–212.31 |
| S_Fart_Real_Toot | 0.80 s | 135.75–136.37 |
| S_Fart_Real_Squeak | 1.45 s | 120.70–121.97 |
| S_Fart_Real_Classic | 1.23 s | 85.16–86.21 |
| SC_Fart | cue | Random no-repeat, pitch 0.93–1.08, falloff 2200 (fallback only; the game picks the waves itself) |

A pure CC0 alternative was checked but not used: "Gastric Distress" by LFA, https://opengameart.org/content/gastric-distress (CC0). Those sounds are made with mouth and hands, not real farts. Rejected: the Wikimedia Commons fart files under CC BY-SA (share-alike) and OpenGameArt "Synthetic Farts" (CC BY 3.0, synthetic).

## Original procedural audio (this project)

These sounds are synthesized from scratch by `Scripts/create_comedy_audio.py` with oscillators, noise and resonant filters written in plain Python. No samples or third-party libraries are used. They are original project work with no license, attribution or royalty obligations.

| Asset | Folder | Length | Source |
| --- | --- | --- | --- |
| S_BabyCry_Wail | Crying | 2.63 s | `make_cry_wail` (seed 11) |
| S_BabyCry_Sob | Crying | 2.97 s | `make_cry_sob` (seed 12) |
| S_BabyCry_Hiccup | Crying | 2.69 s | `make_cry_hiccup` (seed 13) |
| SC_BabyCry | Crying | cue | Random no-repeat, pitch 0.92–1.08, falloff 2800 |
| S_MomEw_Cough | Mom | 1.18 s | `make_mom_ew` (seed 31) |
| S_MomEw_Ugh | Mom | 1.43 s | `make_mom_ugh` (seed 32) |
| SC_MomEw | Mom | cue | Random no-repeat, pitch 0.96–1.04, falloff 2000 |
| S_Step_Kid_{Wood,Carpet,Tile,Stairs}_1–4 | Footsteps | 0.19–0.31 s | `step(surface, heavy=False)` (seeds 100–133) |
| S_Step_Mom_{Wood,Carpet,Tile,Stairs}_1–4 | Footsteps | 0.29–0.48 s | `step(surface, heavy=True)` plus a slipper slap (seeds 200–233) |
| SC_Step_{Kid,Mom}_{Wood,Carpet,Tile,Stairs} | Footsteps | cue | Random no-repeat, pitch 0.94–1.06; attenuation and occlusion come from code |
| S_Step_{Kid,Mom}_{Grass,Concrete,Water}_1–4 and cues | Footsteps | 0.17–0.35 s | `step(surface, heavy)` (seeds 140–163, 240–263) |
| S_MomOww_{Long,Triple,Yelp} | Mischief | 1.40–1.64 s | `make_oww_*` (seeds 401–403) |
| S_MomMutter_1–3 | Mischief | 1.39–1.59 s | `make_mutter` (seeds 410–412), no real words |
| S_Squeak_1–3 | Mischief | 0.42 s | `make_squeak` (seeds 420–422) |
| S_Whoopee_1–2 | Mischief | 1.10–1.24 s | `make_whoopee` (seeds 430–431) |
| S_Rattle_1–3 | Mischief | 0.35–0.42 s | `make_rattle` (seeds 450–452) |
| S_FoamBoop_1–3 | Mischief | 0.18 s | `make_foam_boop` (seeds 460–462) |
| S_LegoSpill_1–2 | Mischief | 1.34 s | `make_lego_spill` (seeds 440–441) |
| SC_{MomOww,MomMutter,Squeak,Whoopee,Rattle,FoamBoop,LegoSpill} | Mischief | cue | Random no-repeat; attenuation and occlusion come from code |
| S_Loop_{TV,Blender,Radio,Faucet,Vacuum} | Mischief | 2.4–5.7 s | `make_loop_*` (seeds 501–505), looping. The TV and radio tunes were written for this project |
| S_ChaosSting, S_Overdrive | Chaos | 1.22 s, 2.55 s | `make_chaos_sting`, `make_overdrive` (seeds 610–611) |
| S_PowerDown, S_PowerUp, S_Flashlight | Chaos | 0.13–1.25 s | `make_power`, `make_flashlight` (seeds 612–614) |
| S_Sonar, S_Pinata | Chaos | 1.98 s, 1.36 s | `make_sonar`, `make_pinata` (seeds 615, 630) |
| S_PhonePrank_1–2, S_SugarRush_1–2 | Chaos | 1.28–1.60 s | `make_phone_prank` (seeds 620–621), `make_sugar_rush` (seeds 640–641) |
| SC_* for the sounds above | Chaos | cue | Attenuation comes from code |
| S_Loop_{ToyBox,Chase,Phone} | Chaos | 2.0–9.5 s | `make_loop_*` (seeds 601–603), looping. The tunes were written for this project. ToyBox and Chase use the Music class |
| S_Bamboozled_1–2 | Slapstick | 1.90 s | `make_bamboozled` (seeds 710–711) |
| S_Tumble_1–2 | Slapstick | 1.29 s | `make_tumble` (seeds 720–721) |
| SC_Bamboozled, SC_Tumble | Slapstick | cue | Attenuation comes from code |
| S_Loop_{Giggle,Pant} | Slapstick | 1.8–2.4 s | `make_loop_giggle`, `make_loop_pant` (seeds 701–702), looping |
| S_Loop_Crunch | Modes | 2.10 s | `make_loop_crunch` (seed 901), looping |
| S_JarEmpty_1–2, S_Disguise_1–2, S_PropTaunt_1–3 | Modes | 0.5–1.6 s | `make_jar_empty`, `make_disguise`, `make_prop_taunt` (seeds 910–932) |
| SC_JarEmpty, SC_Disguise, SC_PropTaunt | Modes | cue | Attenuation comes from code |
| S_Loop_Washer, S_Loop_FuseBox | Yard | 2.40 s, 2.00 s | `make_loop_washer`, `make_loop_fuse_box` (seeds 1001–1002), looping |
| S_Boing_1–3, S_Leaves_1–3 | Yard | 0.95 s, 0.6 s | `make_boing`, `make_leaves` (seeds 1010–1022) |
| S_ChuteSlide, S_ChuteRattle_1–2 | Yard | 1.85 s, 0.83 s | `make_chute_slide`, `make_chute_rattle` (seeds 1030–1041) |
| SC_Boing, SC_Leaves, SC_ChuteSlide, SC_ChuteRattle | Yard | cue | Attenuation comes from code |
| S_UiHover_1–4, S_UiClick_1–3, S_UiTab_1–2 | Interface | 0.1–0.4 s | `make_ui_hover`, `make_ui_click`, `make_ui_tab` (seeds 800–821) |
| S_UiPop_1–2, S_UiCreak_1–2 | Interface | 0.4–0.9 s | `make_ui_pop`, `make_ui_creak` (seeds 830–841) |
| SC_UiHover, SC_UiClick, SC_UiTab, SC_UiPop, SC_UiCreak | Interface | cue | Played in 2D |
| S_Thwack_1–3 | Feel | 0.20 s | `make_thwack` (seeds 1210–1212) |
| S_GlassTink_1–3 | Feel | 0.26 s | `make_glass_tink` (seeds 1290–1292) |
| S_HitPop, S_BankChime, S_Heartbeat | Feel | 0.1–0.6 s | `make_hit_pop`, `make_bank_chime`, `make_heartbeat` (seeds 1220–1222) |
| SC_Thwack, SC_GlassTink, SC_HitPop, SC_BankChime, SC_Heartbeat | Feel | cue | Pitch and attenuation come from code |
| S_CamBoot, S_CamOff, S_CamChime, S_CamPanic | Detective | 0.3–0.9 s | `make_cam_boot`, `make_cam_off`, `make_cam_chime`, `make_cam_panic` (seeds 1310–1313) |
| S_MonitorOn, S_MonitorOff | Detective | 0.24 s, 0.17 s | `make_monitor` (seeds 1314–1315) |
| S_StickerSlap_1–2, S_SwitchClick_1–2, S_LatchClick_1–2 | Detective | 0.1–0.2 s | `make_sticker_slap`, `make_switch_click`, `make_latch_click` (seeds 1320–1341) |
| S_DoorSlide, S_Splat_1–3 | Detective | 0.55 s, 0.13 s | `make_door_slide`, `make_splat` (seeds 1350–1362) |
| SC_* for the sounds above | Detective | cue | Attenuation comes from code; the chime, the panic and the monitor are played in 2D |
| S_Loop_BedPant | Bedtime | 1.8 s loop | `make_loop_bed_pant` (seed 1401) |
| S_Gurgle_1–2, S_Grumble_1–3 | Bedtime | 0.95 s, 1.75 s | `make_gurgle`, `make_grumble` (seeds 1410–1422) |
| S_Gulp_1–2, S_Wipe_1–2 | Bedtime | 1.0 s | `make_gulp`, `make_wipe` (seeds 1430–1441) |
| S_LarderOpen_1–2, S_LarderShut_1–2 | Bedtime | 1.1 s, 0.5 s | `make_larder_open`, `make_larder_shut` (seeds 1450–1461) |
| S_BedWhoosh_1–2, S_FastAsleep_1–2, S_Aha_1–2 | Bedtime | 0.6 s, 2.4 s, 1.0 s | `make_bed_whoosh`, `make_fast_asleep`, `make_aha` (seeds 1470–1491) |
| SC_* for the sounds above | Bedtime | cue | Attenuation comes from code; the kid's own gurgle is played in 2D |
| S_Voice_MomArrives_1–2 | `Imported/Audio/Voices` | 1.92 s, 1.37 s | `make_mom_arrives` (seeds 1100–1101) |
| S_Voice_MomCatch_1–3, S_Voice_MomBonk_1–3 | `Imported/Audio/Voices` | 0.5–1.1 s | `make_mom_catch` (seeds 1110–1112), `make_mom_bonk` (seeds 1120–1122) |
| S_Voice_KidPickedUp_1–3, S_Voice_KidJailbreak_1–3, S_Voice_KidBonked_1–3 | `Imported/Audio/Voices` | 0.4–1.2 s | `make_kid_picked_up`, `make_kid_jailbreak`, `make_kid_bonked` (seeds 1130–1152) |
| DA_HouseVoices | `Imported/Audio/Voices` | data | Which sounds each character voice uses, from `Scripts/create_voice_bank.py` |

Mischief, Chaos and Slapstick sounds generated 2026-12-18, Interface and Modes sounds 2026-12-19, Yard sounds, the outdoor footsteps and the character voices 2026-12-20, Feel sounds 2026-12-23, the rattle, the foam block, the Detective and the Bedtime sounds 2026-12-25. Everything else regenerated 2026-12-16. The seeds are fixed, so rerunning the script reproduces the same files, except that ten of Mom's footsteps would end slightly cleaner: the mixer's handling of late layers was fixed on 2026-12-18 and the footsteps were not re-imported.

### Cutscenes

Original work, synthesized by `Scripts/create_cutscene_audio.py` with the instruments of `create_comedy_audio.py`. No recordings. Generated 2026-12-22; the seeds are fixed.

| Asset (`Audio/Cutscene`) | Length | Class |
| --- | --- | --- |
| MomWins_Cin_Music | 9.0 s | Music |
| KidsWin_Cin_Music | 10.6 s | Music |
| Intro_Cin_Music | 5.9 s | Music |
| S_Cin_GateSlam, S_Cin_PartyHorn, S_Cin_Twinkle | 0.7–0.9 s | SFX |
| S_Cin_TireScreech, S_Cin_CarChirp, S_Cin_CarDoor, S_Cin_Keys, S_Cin_KidsGasp, S_Cin_DoorBurst | 0.2–1.1 s | SFX |

## Sound classes

`Content/House/Audio/Mix` holds `SCL_HouseMusic`, `SCL_HouseSFX` and `SMX_HouseVolumes`, created by `Scripts/setup_sound_classes.py`, and `SCL_HouseVoices`, created by `Scripts/create_voice_bank.py`. SFX is the project's default sound class, so every sound without an explicit class is controlled by the SFX slider.

## Adding a sound

Log every third-party file's URL, author and license here before importing it. CC0 needs nothing more. CC BY needs a credit line in the game. Avoid NonCommercial (NC) and ShareAlike (SA) licenses.
