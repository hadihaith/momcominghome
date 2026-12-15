# Mom's Coming Home

A Windows PC chaotic multiplayer meme hide-and-seek prototype for Unreal Engine 5.9, built from the Third Person template's mannequin, locomotion, and Enhanced Input assets. The garage door just opened and nobody thawed the chicken! It supports one listen-server host as Mom and up to seven panicking kids. Mom and the kids keep a running score across rounds until the lobby is closed.

## Play in Unreal Editor

Open `MomsSlipper.uproject`. The startup map is `/Game/House/L_House`. In the Play menu, choose **Play As Listen Server** and set **Number of Players** to **3**. The project supplies those as the initial editor defaults. Press **Enter** in the host window once the other players have joined.

| Input | Action |
| --- | --- |
| WASD and mouse | Move and look |
| Space | Jump or automatically mantle a reachable ledge |
| C | Roll forward as a kid. Press just before touchdown to roll on landing. |
| R | Faint (Play dead) or stand up as a kid |
| E | Use a hiding spot, pick up or deposit a bonked baby as Mom, or start Lullaby Lock as a free baby |
| 1, 2, or 3 | Enter Moon, Star, or Cloud while playing Lullaby Lock |
| Q | YEET one nearby prop per round as a kid during Panic Mode |
| F, G, or H | Press the displayed key to hold in a sneeze |
| X | Fart as a kid (9-second cooldown). Works on foot, while hidden, and while Mom carries you |
| Left mouse button | As Mom, throw the slipper during Hunt. As a carried kid, cry for help (1.5-second cooldown) |
| Hold right mouse button | Charge the slipper for a faster, flatter throw, then release with the left mouse button |
| Hold V | Proximity panic push-to-talk |

A carried baby only cries when its player clicks: the HUD shows **[LMB] CRY!** while Mom holds the baby, and each click plays a cry that everyone nearby hears plus a burst of tears. The prompt disappears as soon as the baby is set down, dropped or freed.

A kid's fart leaves a green stink cloud about 1.6 m across for 2.5 seconds. If Mom walks into it, or a carried kid farts in her face, she suffers a 2-second "Stink Stagger": she gags, walks 30% slower, sees a green, wavy vignette with "EWW! STINK CLOUD!", and fumbles the slipper for 0.8 seconds, which cancels any charge. She then ignores stink for 4 seconds. A fart never makes Mom drop the baby, and farting in a hiding spot rattles the door and leaks a green puff.

Footsteps change with the floor: wood creaks, rugs thump softly, bathroom and kitchen tiles tap, and the stairs sound hollow. Mom's house-slipper steps are heavy and carry through walls and floors, muffled. Kids' steps are lighter and quieter, and nearly silent while crouching with Ctrl.

**Options > Sound** has separate Master, Music and Sound effects sliders, each with its own mute. Music covers the home theme and round-end music. Sound effects covers everything else, including menu clicks. Settings are saved to GameUserSettings.ini when you let go of a slider.

Mom gets 5 seconds to study the house before unloading groceries. The babies then get 60 seconds to hide or YEET a prop while Mom's screen is black. Mom has 3 minutes to get everyone into the living room playpen. A slipper hit knocks a baby down for 20 seconds, including by hitting the entrance of an occupied hiding spot. Mom can carry the baby with **E** and press **E** again at the lock before the recovery timer expires. Babies can walk around inside the pen. A free baby can press **E** at the lock, watch the cues (three, or four when two or more babies are inside), and replay them with **1** for Moon, **2** for Star, and **3** for Cloud.

The slipper spins back to Mom's hand on impact or after 5 seconds. Hitting furniture stuns Mom for 3 seconds. The house resets after the result screen.

Players who join during Chaos or Hunt spawn as kids at the kid start farthest from Mom. Players who join during the Glance or Results screen wait for the next spawn. If the host leaves, connected players return to the lobby instead of hanging on a dead connection.

The slipper can nudge its aim toward a visible kid within 3.5 degrees at release. Throws follow a gravity arc; a charged throw is faster and flatter, and the aim line previews the same path. Play Dead replicates the ragdoll state and pelvis position, with local physics producing the limb motion. The mantle uses a prototype jump pose with a root-motion track and the `MantleLedge` Motion Warping window. [Epic Games Motion Warping documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine)

## Play over Steam

Steam displays **Spacewar** for this playtest because it uses Valve's development App ID 480. The in-game browser filters for compatible Mom's Coming Home lobbies. The Steam Sockets build uses lobby version `v7` (`MOMS_COMING_HOME`). Everyone needs this build, and the host must open a new lobby after updating. [Valve's Spacewar documentation](https://partner.steamgames.com/doc/sdk/api/example)

Run the same Windows playtest build on both PCs with each player signed in to Steam. Use **Host Lobby** or **F1** to create a private lobby. The host can use **Make Public** or **Make Private** without restarting the lobby. **Join Lobby** or **F2** finds public and Steam friends’ lobbies, with friends shown first. Select a result and click **Join** or press **J**.

To share the lobby with anyone on Steam, click **Copy Join Code** and send them the code. They can paste it in **Join Lobby** and click **Join by Code**. The same code works across visibility changes and expires when the host closes the lobby. Anyone who has the current code can use it. The host can also use **I** for the Steam invite overlay. Keep the receiving game open when accepting an invite. **F4** leaves the lobby.

The prototype uses Steam's shared development App ID `480`. Set your own Steam App ID in `Config/DefaultEngine.ini` before distribution. Launch with `-nosteam` for the local LAN session fallback. Steam voice uses push-to-talk and a positional talker attached to each pawn. Enclosed spots apply low-pass muffling, and the wall vent adds a short echo. For Steam matchmaking and microphone checks, use separate signed-in Steam accounts with the game's audio enabled. [Epic Games Online Subsystem Steam documentation](https://dev.epicgames.com/documentation/unreal-engine/online-subsystem-steam-interface-in-unreal-engine)

## Edit and validate

| Asset | What to edit |
| --- | --- |
| `GM_HideAndSeek` | Phase durations and playable class assignments |
| `BP_Hider` | Baby animation driver, Play Dead input, mantle montage, sneeze cue |
| `BP_Seeker` | Mom mesh and animation Blueprint, slipper class |
| `BP_Slipper` | Projectile speed, flight limit, sole and strap |
| `L_House` | Furniture routes, hiding spots, movable props, time-out playpen, room and spectator cameras |

The editable assets live under `Content/House`. Native gameplay lives under `Source/MomsSlipper`. The saved assets are included. To regenerate them, build the editor target and run `Scripts/generate_house.py` using **File > Execute Python Script**. [Epic Games Python scripting documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python)

The standalone home screen uses `SHouseLobbyWidget` and the **Lobby Camera** in `L_House`. The same map serves the listen-server lobby and the round. Edit the camera actor to change the framing and depth of field. The **House Exposure and Contrast** volume controls scene exposure. `Scripts/refine_house_presentation.py` reapplies the lighting, surface finishes and couch collision to the furnished map.

### Second floor

`Scripts/build_second_floor.py` builds the upstairs over the north wing. It deletes and rebuilds the actors tagged `SecondFloor`. It also replaces the ground hallway's west wall with one that has a door into the stair hall. Rerun it after any of the earlier map scripts. The map scripts run in this order: `generate_house.py`, `expand_house_map.py`, `upgrade_house_furniture.py`, `house_furniture_layout.py`, `refine_house_presentation.py`, `optimize_house_performance.py`, `build_second_floor.py`. Run it headless; material compilation needs `-AllowCommandletRendering`:

```
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/build_second_floor.py -AllowCommandletRendering
```

| Area | Layout | Hiding spots | Throwables |
| --- | --- | --- | --- |
| Stair hall | A west annex entered from the ground hallway. Two 350 cm flights with a mid landing; invisible ramps over the steps | Cupboard under the stairs (hinged door) | — |
| Gallery | Overlooks the living room behind a banister. A low rail section over the living room is a one-way drop | Linen closet (hinged door) | — |
| Playroom | Twin bed, desk, bookshelf, beanbag, toy blocks, window seat | Toy chest (lift lid), playroom curtains | Plushie, toy block, soccer ball, comic book |
| Bathroom | Tub, vanity, toilet, towel rack, hamper | Shower curtain (sliding curtain), laundry hamper (lift lid) | Rubber ducky, shampoo bottle, rolled towel |
| Master suite | Queen bed a kid can crouch under, nightstands, dresser, accent chair, wardrobe | Under the big bed, Mom's walk-in wardrobe | Throw pillow, alarm clock, bedside novel, coffee mug |

The three rooms open onto the gallery and to each other through side doors, so the upstairs is a loop. Practical lights use lighting channels so they cannot leak through the floor: channel 0 is the ground floor, 1 the upstairs and 2 the stair hall. Characters, props, slippers and hiding spots receive all three (`HouseLighting::ReceiveAllFloors`).

**MomsSlipper.Playpen.Authority** checks the baby visuals, knockdown and recovery, carry and deposit, the carried baby's camera and visibility collision, a steady camera boom orbiting Mom while she carries, click-to-cry bursts, tears and their cooldown, the carried and on-foot fart with Mom's stink stagger, slipper fumble, immunity and the server cooldown, and correct and incorrect Lullaby Lock answers in a temporary editor test world. **MomsSlipper.ListenServer.Round** exercises a shortened round with a host and two remote PIE clients, including the 20-second recovery, detention replication, rescue, and score changes. It also walks Mom from the master suite down both flights to the playpen (under 16 seconds) and walks a kid up the stairs and around the upstairs loop. Find both in **Session Frontend > Automation**. [Epic Games automation test documentation](https://dev.epicgames.com/documentation/unreal-engine/run-automation-tests-in-unreal-engine)

## Mom and Kid models

Mom uses the imported and retargeted skeletal mesh. The playable babies are built in `HouseSkins.cpp` from sculpted pieces attached to Manny's animated bones. The hidden Manny rig and its physics asset drive parkour, rolls, and ragdolls. The imported Kid model is retained in the character folder.

The imported Mom and Kid assets live in `Content/House/Characters`. Each is a complete skeletal mesh with its own skeleton, physics asset, jaw and eye bones, and 34 facial morph targets. The source packages in `ArtSource/Characters` contain the GLB, FBX, rig hierarchy, generator parameters, and license. These characters were generated with Ara 3D Gen from CC0 MakeHuman assets. [Ara 3D Gen rigging documentation](https://ara3dgen.com/docs/rigging/)

Open `RTG_Quinn_To_Mom` or `RTG_Manny_To_Kid` to preview a movement sequence. The target retarget poses align the resting body chains. The FK Chains op keeps **Translation Mode** at **None**, so each limb keeps the target's original segment lengths. The Pelvis Motion op transfers body movement. The playable Blueprints set the target mesh and its `ABP_*_Retarget` class in **Character Visual**. The existing animation Blueprint and physics asset drive the pose under the visible character, including mantles, rolls, and ragdolls. Facial controls are available in the mesh editor for future face animation. [Epic Games runtime retargeting](https://dev.epicgames.com/documentation/unreal-engine/runtime-ik-retargeting-in-unreal-engine?application_version=5.9) · [Epic Games retargeting operations](https://dev.epicgames.com/documentation/en-us/unreal-engine/retargeting-operation-stack-in-unreal-engine?application_version=5.9)

When replacing a model, recheck the reference pose and the spine, arm, leg, and finger chains in its IK Rig. Preview locomotion, a mantle, and a crouch or a landing. Adjust the retarget pose and pelvis offset first when the hands or feet miss their contacts. Keep limb translation at **None** on the Kid. If you want independent animation sequences for either character, use **Export Selected Animations** in the retargeter. [Epic Games IK Retargeting](https://dev.epicgames.com/documentation/unreal-engine/ik-rig-animation-retargeting-in-unreal-engine?application_version=5.9)

### MetaHuman Creator alternative

In UE 5.9, create a MetaHuman Character asset and choose a preset. For Mom, start with an adult woman and tune features using **Head and Body**. For a kid-proportioned experiment, start with a short, small-frame preset, adjust body proportions, and increase **Head Scale** modestly. Preview the result in motion. For a true child body that the presets cannot match, **Import** can conform a compatible body template or DNA asset. [Epic Games character creation](https://dev.epicgames.com/documentation/metahuman/creating-your-metahuman-characters?application_version=5.9) · [Epic Games Blend tool](https://dev.epicgames.com/documentation/metahuman/metahuman-creator-blend-tool-in-unreal-engine?application_version=5.9)

Assemble with **UE Optimized** for a playtest. Give the assembled **Body** an Animation Blueprint with **Retarget Pose From Mesh**, targeting its MetaHuman skeleton and using Manny or Quinn as the source. Keep the assembled face animation setup and LOD sync on the generated Blueprint. [Epic Games MetaHuman assembly](https://dev.epicgames.com/documentation/metahuman/assembly?application_version=5.9) · [Epic Games MetaHuman runtime retargeting](https://dev.epicgames.com/documentation/metahuman/runtime-retargeting?application_version=5.9)

## Package a Windows playtest build

Close the editor, then run the Development `BuildCookRun` from a Command Prompt. It builds both targets, cooks, stages, and archives the build:

```bat
"C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
  -project="D:\hns\MomsSlipper.uproject" -noP4 -platform=Win64 ^
  -clientconfig=Development -build -cook -stage ^
  -stagingdirectory="D:\hns\Saved\SteamP2PStage" ^
  -pak -iostore -compressed -package -prereqs -nodebuginfo ^
  -archive -archivedirectory="D:\hns\Saved\SteamP2PBuild" ^
  -unattended -utf8output
```

The folder includes `PLAYTEST-README.txt` with controls and a test checklist. Zip the contents of the packaged `Windows` folder so `MomsSlipper.exe` sits at the ZIP root. The Windows playtest ZIP is named `MomsSlipper-Playtest-<ProjectVersion>-Win64.zip` under `Saved`.

Before sending a build: launch it once and confirm the log shows `LoadMap: /Game/House/L_House` with no `Fatal error`, run the automation test above, and host/join a round. The executable is unsigned, so Windows SmartScreen may warn on the first launch.

## Comedy audio

Run these headless from the project root, in this order:

```
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/setup_sound_classes.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_comedy_audio.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/import_real_farts.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/tag_step_surfaces.py
```

- `setup_sound_classes.py` creates the Music and SFX sound classes and the volume mix in `Content/House/Audio/Mix`.
- `create_comedy_audio.py` synthesizes the baby crying, Mom's "ew!" cough and the 32 footstep sounds (Kid and Mom × Wood, Carpet, Tile, Stairs), then builds their random no-repeat cues.
- `import_real_farts.py` cuts six real fart recordings from the CC BY 4.0 Yle Arkisto recording and rebuilds `SC_Fart`. Download the source WAV first; the script's header says where.
- `tag_step_surfaces.py` tags floors, rugs and stair ramps in `L_House` with `StepSurface.Wood`, `.Carpet`, `.Tile` or `.Stairs`. `build_second_floor.py` runs it automatically. Footsteps trace down on the Pawn channel and read these tags. Rugs have no collision, so they count by area. Untagged floors fall back to the physical material, then the material name.

**The fart recordings need a credit line in the game's credits.** Licensing and the exact line are in `Content/House/Audio/AUDIO_LICENSES.md`.
