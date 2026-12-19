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
| E | Use a hiding spot, grab a Lego bucket, eat a candy or chug a soda, grab or place a decoy, hang up the phone (or answer it as Mom), switch an appliance on (or off as Mom), pick up or deposit a bonked baby as Mom, or start Lullaby Lock as a free baby |
| 1, 2, or 3 | Enter Moon, Star, or Cloud while playing Lullaby Lock |
| 4, 5, 6, or 7 | Emote: point and laugh, floor tantrum (Mom wags a finger), victory dance, spinning T-pose. Works in the lobby, in play, in the playpen and on the victory screen |
| X (lobby) | Toot. Everyone in the lobby sees the cloud |
| 8 or 9 | Levitate, or drop into a random dead pose, as a kid |
| Q | YEET one nearby prop per round as a kid during Panic Mode |
| F, G, or H | Press the displayed key to hold in a sneeze |
| G | Spill the Lego bucket you are carrying, as a kid |
| X | Fart as a kid (9-second cooldown). Works on foot, while hidden, and while Mom carries you |
| Left mouse button | As Mom, throw the slipper during Hunt. As a carried kid, cry for help (1.5-second cooldown) |
| Hold right mouse button | Charge the slipper for a faster, flatter throw, then release with the left mouse button |
| Hold V | Proximity panic push-to-talk |

A carried baby only cries when its player clicks: the HUD shows **[LMB] CRY!** while Mom holds the baby, and each click plays a cry that everyone nearby hears plus a burst of tears. The prompt disappears as soon as the baby is set down, dropped or freed.

A kid's fart leaves a green stink cloud about 1.6 m across for 2.5 seconds. If Mom walks into it, or a carried kid farts in her face, she suffers a 2-second "Stink Stagger": she gags, walks 30% slower, sees a green, wavy vignette with "EWW! STINK CLOUD!", and fumbles the slipper for 0.8 seconds, which cancels any charge. She then ignores stink for 4 seconds. A fart never makes Mom drop the baby, and farting in a hiding spot rattles the door and leaks a green puff.

**House mischief** gives the kids three ways to bait Mom, on both floors:

- **Lego buckets.** Three or four appear in random rooms each round. A kid grabs one with **E**, wears it on their back, and spills it with **G**: a patch of bricks 130 cm in radius that lasts 25 seconds. Kids walk over it safely. Mom yells "OWWW!", hops on one foot for 2 seconds, walks 45% slower and fumbles the slipper for 1 second, and the bricks scatter. She then cannot be caught by another patch for 4 seconds.
- **Noisy appliances.** The living room TV, the kitchen blender, the bathroom faucet, the boombox in the upstairs gallery and the vacuum in the master suite. A kid presses **E** to run one for 10 seconds, loud enough to hear from the other floor. Mom presses **E** to silence it, and mutters about it. Each can be used again 20 seconds after it was switched on.
- **Squeaky toys.** Three or four rubber duckies and whoopee cushions sit in doorways and hallways, reshuffled each round. Anyone who treads on one, Mom or kid, sets it off for the nearby rooms to hear.

**Slapstick** joins the house props every round:

- **Sugar stash.** Three or four glowing chocolate bars and soda cans hide on tables, counters and desks on both floors, with no marker on screen. **E** starts a 6-second **Sugar Rush**: 35% faster, 8 degrees more view, tiny pattering steps, giggling and a trail of sparkles. A 2-second **Sugar Crash** always follows: 25% slower, panting and waddling. The piñata's candy crashes too, and a slipper ends either one.
- **Decoy plushies.** One or two pillow dummies lie about. A kid grabs one with **E** and carries it under one arm. **E** again tucks it into an empty hiding spot in reach, or stands it on the floor. In a spot it rustles every 8 to 15 seconds like a restless kid, and nobody else can hide there. When Mom checks the spot or hits the decoy with the slipper it bursts into feathers with a clown horn, and she sees **BAMBOOZLED!** The slipper counts it as a miss, so she passes out as usual.
- **Tumbles.** A bonked kid cartwheels for 1.2 seconds, and towards the stairs or a ledge if one is close. On the stairs they keep rolling for up to 3.4 seconds. They always come to rest on open floor where Mom can pick them up, and she can grab them mid-tumble too. The 20-second clock starts at the bonk. Proximity voice stays on throughout.

**House Chaos** drops one random event into every round, somewhere between 1:45 and 1:15 left, with a banner and a sting for everyone. A group sees all four before one repeats:

- **Power outage!** (18 seconds) The lights flicker and die, leaving moonlight. Mom's flashlight clicks on and follows her view, and the kids' pajamas glow faintly. The lights then fade back over 1.6 seconds.
- **The floor is Lego!** (18 seconds) Five or six glowing Lego patches cover the hallways on both floors, always including the stair landing, to toy-box music.
- **Candy delivery!** (20 seconds) A piñata by the playpen bursts into three candies. A kid who eats one with **E** gets a Sugar Rush: 35% faster for 6 seconds.
- **Mom's on the phone!** (15 seconds) A phone rings in a random room, marked on everyone's screen. A kid who reaches it first hangs up with **E** and runs 28% faster for 3 seconds. If Mom answers, a 4-second sonar ping shows her which room the nearest hiding kid is in, or the nearest free kid if nobody is hiding.

**Bedtime Overdrive** starts at 0:45 if at least one kid is still free. Chase music comes in and gets louder and up to 15% faster. Mom's slipper glows gold and comes back 20% sooner, and free kids run 10% faster.

The host can turn both off with **Chaos events: ON / OFF** in the lobby. It is on by default and the host's choice is remembered.

Footsteps change with the floor: wood creaks, rugs thump softly, bathroom and kitchen tiles tap, and the stairs sound hollow. Mom's house-slipper steps are heavy and carry through walls and floors, muffled. Kids' steps are lighter and quieter, and nearly silent while crouching with Ctrl.

Emotes cancel as soon as you walk or jump, so they are safe to spam mid-chase. They do not play while hidden, carried, fainted, rolling or solving Lullaby Lock, or while Mom is carrying, charging, checking a spot or stunned. On the victory screen the posed characters act them out.

Each player gets their own clothing colour when they join: sky blue, coral red, sunny yellow, mint green, lavender purple, tangerine orange, bubblegum pink or teal. The kid wears it in the lobby, in the round, on decoys and on the victory screen, and the roster shows it as a dot. In the lobby everyone stands in the living room, Mom with the slipper, and **4** to **7** and **X** make your own character perform while you wait. Click the **MOM'S COMING HOME** title on the home screen for a surprise.

Talking with **V** makes your character's head bob, wag and swell with your voice, and Mom's jaw flaps. A kid who talks inside a hiding spot sounds muffled, and the door rattles harder the louder they are. The host can switch on **Baby voice pitch** in the lobby to raise every kid's proximity voice by 4.5 semitones; it never affects Mom.

**Options > General** has **Streamer mode**, also on the eye button beside the join code in the lobby. It shows the join code as `••••••` (and hides a code being typed), while **Copy join code** still copies the real one. With **Hide names** on, lobbies not hosted by a friend are listed as House #1, House #2 and so on. Both are saved to GameUserSettings.ini straight away.

**Options > Sound** has separate Master, Music and Sound effects sliders, each with its own mute. Music covers the home theme and round-end music. Sound effects covers everything else, including menu clicks. Settings are saved to GameUserSettings.ini when you let go of a slider.

Mom gets 5 seconds to study the house before unloading groceries. The babies then get 60 seconds to hide or YEET a prop while Mom's screen is black. Mom has 3 minutes to get everyone into the living room playpen. A slipper hit knocks a baby down for 20 seconds, including by hitting the entrance of an occupied hiding spot. Mom can carry the baby with **E** and press **E** again at the lock before the recovery timer expires. Babies can walk around inside the pen. A free baby can press **E** at the lock, watch the cues (three, or four when two or more babies are inside), and replay them with **1** for Moon, **2** for Star, and **3** for Cloud.

The slipper spins back to Mom's hand on impact or after 5 seconds. Hitting furniture stuns Mom for 3 seconds. The house resets after the result screen.

Players who join during Chaos or Hunt spawn as kids at the kid start farthest from Mom. Players who join during the Glance or Results screen wait for the next spawn. If the host leaves, connected players return to the lobby instead of hanging on a dead connection.

The slipper can nudge its aim toward a visible kid within 3.5 degrees at release. Throws follow a gravity arc; a charged throw is faster and flatter, and the aim line previews the same path. Play Dead replicates the ragdoll state and pelvis position, with local physics producing the limb motion. The mantle uses a prototype jump pose with a root-motion track and the `MantleLedge` Motion Warping window. [Epic Games Motion Warping documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine)

## Play over Steam

Steam displays **Spacewar** for this playtest because it uses Valve's development App ID 480. The in-game browser filters for compatible Mom's Coming Home lobbies. The Steam Sockets build uses lobby version `v9` (`MOMS_COMING_HOME`). Everyone needs this build, and the host must open a new lobby after updating. [Valve's Spacewar documentation](https://partner.steamgames.com/doc/sdk/api/example)

Run the same Windows playtest build on both PCs with each player signed in to Steam. Use **Host Lobby** or **F1** to create a private lobby. The host can use **Make Public** or **Make Private** without restarting the lobby. **Join Lobby** or **F2** finds public and Steam friends’ lobbies, with friends shown first. Select a result and click **Join** or press **J**.

To share the lobby with anyone on Steam, click **Copy Join Code** and send them the code. They can paste it in **Join Lobby** and click **Join by Code**. The same code works across visibility changes and expires when the host closes the lobby. Anyone who has the current code can use it. The host can also use **I** for the Steam invite overlay. Keep the receiving game open when accepting an invite. **F4** leaves the lobby.

The prototype uses Steam's shared development App ID `480`. Set your own Steam App ID in `Config/DefaultEngine.ini` before distribution. Launch with `-nosteam` for the local LAN session fallback. Steam voice uses push-to-talk and a positional talker attached to each pawn. Enclosed spots apply low-pass muffling, and the wall vent adds a short echo. The head-bob and door rattle read the microphone level that voice packets already carry, so they use no extra bandwidth. For Steam matchmaking and microphone checks, use separate signed-in Steam accounts with the game's audio enabled. [Epic Games Online Subsystem Steam documentation](https://dev.epicgames.com/documentation/unreal-engine/online-subsystem-steam-interface-in-unreal-engine)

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

### Living-room show

`AHouseLobbyStage` builds everything in front of the menu: Mom, the kids, the toy cupboard, the foreground toys, the lights and the confetti. Each machine spawns its own copy for the lobby and destroys it when the round starts. The home screen loops a 16-second routine; `HouseStageShow.h` holds the times of Mom's glances and tosses, and the kids' gags are timed from the same table. A connected lobby shows one character per player instead.

Its assets come from four scripts: `create_emotes.py` (stage poses), `create_kid_outfit.py` (the clothing dye, `M_KidOutfit`), `create_comedy_audio.py --only Interface` (menu sounds) and `refine_house_presentation.py` (the Lobby Camera's golden-hour look). Colours are in `HouseKidColors.cpp`.

```powershell
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_kid_outfit.py -AllowCommandletRendering
```

**MomsSlipper.Lobby.LivingRoomShow** runs the routine three times and checks that Mom never catches a kid, then checks the title joke, a full eight-player lobby, emotes, toots, a Mom handover, a player leaving, and that nothing is left behind. **MomsSlipper.ListenServer.Round** checks the same characters and colours on a host and two clients.

### Performance and quality presets

The first launch measures the PC and picks Low, Medium, High or Epic (`UHouseGameInstance::ApplyRecommendedVideo`); it never overrides a preset the player has chosen. The score thresholds and all preset values are in `Config/DefaultScalability.ini`. Low and Medium upscale with TAA because TSR is too slow on integrated GPUs.

Two scripts must run again after changing their assets:

- `create_baby_lods.py` rebuilds the baby's detail levels when the mesh changes. Do not use the editor's own **LOD reduction** on it: the mesh is modelled 0.85 units tall, and at that size the reduction throws vertices far outside the body.
- `fix_material_usage.py` sets the instancing and static lighting flags after adding materials. Without them a packaged game draws those surfaces plain grey on GPUs that cannot run Nanite.

```powershell
UnrealEditor-Cmd.exe MomsSlipper.uproject -EnablePlugins=GeometryScripting -run=pythonscript -script=Scripts/create_baby_lods.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/fix_material_usage.py -AllowCommandletRendering
```

**MomsSlipper.Performance.MeshesMaterialsAndPresets** checks the results. Props built from basic shapes use `AddPart`, which batches shapes that share a parent, mesh and colour; use `AddLoosePart` only for pieces that move or hide on their own.

### House mischief

`Scripts/place_mischief.py` places the five appliances and the markers that each round's buckets and toys are drawn from. It deletes and rebuilds the actors tagged `Mischief`, so change positions in the script. Run it after `build_second_floor.py`, `create_comedy_audio.py` and `create_emotes.py`:

```
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/place_mischief.py -AllowCommandletRendering
```

Timings and ranges are in `HouseMischiefTuning` in `HouseTypes.h`; the actors are in `HouseMischief.cpp`.

### Slapstick

Snacks, decoys and the sugar effects are in `HouseSlapstick.cpp`; the tumble is in `HouseHider.cpp` (`StartTumble`, `UpdateTumble`, `SettleTumble`). All numbers are in `HouseSlapstickTuning` in `HouseTypes.h`. The `SnackStash` and `DecoyPlushie` markers come from `Scripts/place_mischief.py`.

The server runs the tumble and every other machine's ragdoll follows it. The server then picks the resting place: somewhere a kid has room to stand, which can be reached through open air from where the body stopped. That rule is what keeps kids out of walls and out of the hollow space under the stairs.

### House Chaos

`UHouseChaosEventComponent` (`HouseChaosEvents.cpp`) lives on the game state. The server picks and times the event and replicates one small state. Each machine works out its own lights, flashlight, glow, music and banner from that state every frame, so they all reset however the Hunt ends. Timings are in `HouseChaosTuning` in `HouseTypes.h`. The Lego, candy and phone markers, and the `M_HouseGlow` material, come from `Scripts/place_mischief.py`.

To try an event, open the console as the host during the Hunt and type `House.Chaos 1` (power outage), `2` (Lego), `3` (candy) or `4` (phone). The command is not in Shipping builds.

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

**MomsSlipper.Mischief.TrapsAppliancesAndToys** checks the rules above: reach, one bucket at a time, the hop's slowdown, fumble and mercy time, Lego running out, appliance run time and cooldown, and toys squeaking once per step. **MomsSlipper.ListenServer.Round** repeats the pickup, spill, hop, TV and toy with two remote clients, and checks that every bucket and toy marker in `L_House` has clear floor and that a kid and Mom can both reach every appliance.

**MomsSlipper.Slapstick.SugarDecoysAndTumbles** checks the rush and crash speeds and lengths, decoys on the floor and in a spot, popped by a check and by the slipper, and tumbles on flat floor, down stairs and on blocked hollow stairs. **MomsSlipper.ListenServer.Round** repeats all of it with two remote clients, bonks a kid at six places in `L_House`, four of them on the stairs, checks that a teammate still hears their voice, and has Mom pick them up with **E** each time.

**MomsSlipper.Chaos.EventsAndOverdrive** checks when events are scheduled, that four rounds show all four, every effect and duration, the Overdrive rules, the host's toggle, and that lights, speeds and glows return to their exact values. **MomsSlipper.ListenServer.Round** runs each event and Overdrive with two remote clients, then starts a second round with a remote Mom and abandons it in the middle of a blackout.

**MomsSlipper.Social.VoiceEmotesAndStreamerMode** checks the head-bob on both rigs, the baby voice pitch, hiding-spot muffling and rattle, every emote with its cancel and spam rules, and the Streamer Mode masks. Automation has no microphone, so it feeds in a voice level; check real speech with two Steam accounts. **MomsSlipper.Lobby.SlateNavigation** also checks that the masked code still copies the real one, and uses the Windows clipboard briefly to do so. **MomsSlipper.ListenServer.Round** plays the emotes across a host and two clients.

**MomsSlipper.Playpen.Authority** checks the baby visuals, knockdown and recovery, carry and deposit, the carried baby's camera and visibility collision, a steady camera boom orbiting Mom while she carries, click-to-cry bursts, tears and their cooldown, the carried and on-foot fart with Mom's stink stagger, slipper fumble, immunity and the server cooldown, and correct and incorrect Lullaby Lock answers in a temporary editor test world. **MomsSlipper.ListenServer.Round** exercises a shortened round with a host and two remote PIE clients, including the 20-second recovery, detention replication, rescue, and score changes. It also walks Mom from the master suite down both flights to the playpen (under 16 seconds) and walks a kid up the stairs and around the upstairs loop. Find both in **Session Frontend > Automation**. [Epic Games automation test documentation](https://dev.epicgames.com/documentation/unreal-engine/run-automation-tests-in-unreal-engine)

## Mom and Kid models

Mom uses the imported and retargeted skeletal mesh. The playable babies are built in `HouseSkins.cpp` from sculpted pieces attached to Manny's animated bones. The hidden Manny rig and its physics asset drive parkour, rolls, and ragdolls. The imported Kid model is retained in the character folder.

The imported Mom and Kid assets live in `Content/House/Characters`. Each is a complete skeletal mesh with its own skeleton, physics asset, jaw and eye bones, and 34 facial morph targets. The source packages in `ArtSource/Characters` contain the GLB, FBX, rig hierarchy, generator parameters, and license. These characters were generated with Ara 3D Gen from CC0 MakeHuman assets. [Ara 3D Gen rigging documentation](https://ara3dgen.com/docs/rigging/)

Open `RTG_Quinn_To_Mom` or `RTG_Manny_To_Kid` to preview a movement sequence. The target retarget poses align the resting body chains. The FK Chains op keeps **Translation Mode** at **None**, so each limb keeps the target's original segment lengths. The Pelvis Motion op transfers body movement. The playable Blueprints set the target mesh and its `ABP_*_Retarget` class in **Character Visual**. The existing animation Blueprint and physics asset drive the pose under the visible character, including mantles, rolls, and ragdolls. Facial controls are available in the mesh editor for future face animation. [Epic Games runtime retargeting](https://dev.epicgames.com/documentation/unreal-engine/runtime-ik-retargeting-in-unreal-engine?application_version=5.9) · [Epic Games retargeting operations](https://dev.epicgames.com/documentation/en-us/unreal-engine/retargeting-operation-stack-in-unreal-engine?application_version=5.9)

When replacing a model, recheck the reference pose and the spine, arm, leg, and finger chains in its IK Rig. Preview locomotion, a mantle, and a crouch or a landing. Adjust the retarget pose and pelvis offset first when the hands or feet miss their contacts. Keep limb translation at **None** on the Kid. If you want independent animation sequences for either character, use **Export Selected Animations** in the retargeter. [Epic Games IK Retargeting](https://dev.epicgames.com/documentation/unreal-engine/ik-rig-animation-retargeting-in-unreal-engine?application_version=5.9)

### MetaHuman Creator alternative

In UE 5.9, create a MetaHuman Character asset and choose a preset. For Mom, start with an adult woman and tune features using **Head and Body**. For a kid-proportioned experiment, start with a short, small-frame preset, adjust body proportions, and increase **Head Scale** modestly. Preview the result in motion. For a true child body that the presets cannot match, **Import** can conform a compatible body template or DNA asset. [Epic Games character creation](https://dev.epicgames.com/documentation/metahuman/creating-your-metahuman-characters?application_version=5.9) · [Epic Games Blend tool](https://dev.epicgames.com/documentation/metahuman/metahuman-creator-blend-tool-in-unreal-engine?application_version=5.9)

Assemble with **UE Optimized** for a playtest. Give the assembled **Body** an Animation Blueprint with **Retarget Pose From Mesh**, targeting its MetaHuman skeleton and using Manny or Quinn as the source. Keep the assembled face animation setup and LOD sync on the generated Blueprint. [Epic Games MetaHuman assembly](https://dev.epicgames.com/documentation/metahuman/assembly?application_version=5.9) · [Epic Games MetaHuman runtime retargeting](https://dev.epicgames.com/documentation/metahuman/runtime-retargeting?application_version=5.9)

### Emote animations

The emotes in `Content/House/Animation/Emotes` are posed in code by `UHouseEditorTools::AuthorEmote` on the mannequin, as are the menu poses in `Content/House/Animation/Stage`, and the retargeters carry them over to the baby and Mom. Rebuild them after changing a pose:

```
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_emotes.py
```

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
- `create_comedy_audio.py` synthesizes the baby crying, Mom's "ew!" cough, the 32 footstep sounds (Kid and Mom × Wood, Carpet, Tile, Stairs), and the house mischief, slapstick and chaos event sounds, then builds their random no-repeat cues. The five appliance sounds, the giggle and panting, the phone, the toy-box tune and the chase music are seamless loops instead. Add `--only Mischief` (or another folder name) to rebuild one set.
- `import_real_farts.py` cuts six real fart recordings from the CC BY 4.0 Yle Arkisto recording and rebuilds `SC_Fart`. Download the source WAV first; the script's header says where.
- `tag_step_surfaces.py` tags floors, rugs and stair ramps in `L_House` with `StepSurface.Wood`, `.Carpet`, `.Tile` or `.Stairs`. `build_second_floor.py` runs it automatically. Footsteps trace down on the Pawn channel and read these tags. Rugs have no collision, so they count by area. Untagged floors fall back to the physical material, then the material name.

**The fart recordings need a credit line in the game's credits.** Licensing and the exact line are in `Content/House/Audio/AUDIO_LICENSES.md`.
