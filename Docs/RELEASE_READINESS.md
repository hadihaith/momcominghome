# Steam release readiness: Mom's Coming Home

Sweep of 22 to 24 December 2026, on the working tree after 0.6.0 (nothing committed).

**Verdict: the build is ready for a private Steam beta branch. It is not ready for public sale** until the licence checks in section 4 are done and a two-account Steam test has passed.

## 1. Defects found and fixed

| Sev. | Where | Root cause | Fix |
|---|---|---|---|
| P1 | `Config/DefaultEngine.ini`, `InitialConnectTimeout` | Introduced by the disconnect work: set to 20 s. The engine uses this limit while a guest loads the map, so a host would drop guests with slow disks. | Back to the engine's 120 s (Steam) and 60 s (LAN). `ConnectionTimeout` stays at 15 s and only counts once a guest is in the house. |
| P1 | `SHouseSettingsPanel` | The CC BY 4.0 fart recordings need a credit that ships with the game. Only the playtest zip's README had it. The Unreal Engine notice was missing too. | New **Credits** tab in Options and in the pause menu's Settings. |
| P1 | `UHouseGameInstance`, `PrototypeVersion` | Still `v10`, the same as the 0.6.0 zip, although new network messages were added since. Old and new builds would have joined each other. | `v11`, and `v12` since the host-guest parity work and `v13` since the bots changed the network messages again. It is `v19` since the detective kit and Midnight Snack Run. Mixed builds now get "Version mismatch". |
| P1 | `L_House` | 25 plants, planters, chairs, a floor lamp and a guitar had no collision. A kid could stand inside them, some 2.5 m tall. | `Scripts/solidify_props.py` adds an invisible column to each. It blocks players and slippers, not the camera or sight lines. |
| P2 | `UHouseGameInstance::TickOnline` | An invite that started the game waited forever if Steam never signed in. The lookup of the friend's lobby had no time limit. | Both give up after 15 s with a toast. |
| P2 | `UHouseAchievementSubsystem` | If Steam was not ready at launch, an unlock was not sent until the next start. | The unlock asks Steam again. |
| P2 | `UHouseGameInstance::DescribeNetworkFailure` | Any reason containing "full" read as "That house is already full!". | Matches the server's own "Server full". |
| P2 | `AHouseSpot::BeginEnter`, `BeginExit` | Timers held a raw `this`. | Weak-bound. |
| P2 | `SHouseCornerToast` | The achievement and notice card covered the activity feed. | Starts below the feed's four lines. |
| P1 | `UHouseGameInstance`, `PublicLobbyKey` | In 0.7.0 no Steam lobby showed up in the list and invites failed. The `HOUSE_PUBLIC` lobby key had no type letter, so the engine dropped every lobby that carried it. | Renamed to `HOUSE_PUBLIC_i`. The build fails if a lobby key lacks the letter. |
| P1 | `FHouseKidBrain::Think` | A hard landing leaves a kid flat until they press R. Bots never did, so one lay on the balcony for the rest of the round and Mom could not win. | Bots get up as soon as a player could. |
| P2 | `AHouseAIController`, trampoline | A bot that climbed onto the mat walked off again, or hopped over it and then jumped on the spot under the treehouse. | On the mat it is thrown to its landing; past the mat it goes back to the run-up. |
| P3 | `FHouseMomBrain`, decoys | After a missed throw at a pillow, Mom lost interest and wandered off. | She walks up and throws again. |
| P2 | `L_House`, "Kitchen wall cabinet" | The mesh is a stool, hanging in mid-air over the counter. | Removed, also from the scripts that place it. |
| P2 | `L_House`, master bed | Untagged surfaces: footsteps on the bed sounded like wood. The hamper lid and vent shelf were untagged too. | Tagged, with matching physical materials. |
| P2 | `SHouseRoundEndWidget`, stats pane | A Slate argument without a default held whatever was in memory, so the scoreboard could open and stay invisible. | It has a default, and the layout test fails on menu text that cannot be seen. |
| P2 | `AHouseHider`, bonk stars, sparkles and tears | They were placed at the head of the hidden adult skeleton, about a metre above the baby. | They use the head everybody sees (`GetBabyHead`), and the test checks the distance. |
| P2 | `SHouseRoundEndWidget`, Streamer Mode | The scoreboard showed the host's real name with **Hide names** on. | It says "Mom". |
| P2 | `AHouseSlipper` | Mom could stand on her own flying slipper and be flung across the room. | Nobody can stand on it. |
| P3 | Lobby camera, ultrawide | Mom's head was cut off on 21:9 and wider. | The lens follows the shape of the window (`HouseCutscene::Widen`). |
| P3 | Source, Scripts, Config | 15 unused functions and members, 12 unused or duplicate includes, leftovers in five Python scripts, an unused Android section and its token. | Removed. |

The dining stools were also moved along the table. Once solid, they stood where Mom has to stand to switch off the Blender.

### Full bug sweep, 24 December

Every source file was read. No crash, no lost memory and no stuck slow motion turned up.

| Sev. | Where | Root cause | Fix |
|---|---|---|---|
| P1 | `AHouseCage::Deposit` | Three caged kids in a row blocked all seven seats, so with five or more players Mom could not put the next one down. | The next kid shares the seat with the most room. |
| P1 | `AHouseCage::CanReach` | Players and toys blocked the line to the lock. Kids hugging it kept Mom from caging anyone, and somebody passing by reset a rescuer's puzzle. | Only the house itself blocks the line. |
| P1 | `AHouseHider::FindHidingExit` | A big prop kicked in front of a hiding spot left its kid nowhere to step out: stuck for the round. | Falls back to the nearest free floor within 4 m. |
| P1 | `AHouseGameMode::SpawnRole` | Two kids close to Mom's only start made the engine refuse her body, and the round was cancelled. | New `EnterAt` tries every start, then squeezes her in. |
| P1 | `UHouseGameInstance::ScheduleMenuReturn` | Recovery flags stayed set after a failed or cancelled join. The next host drop was not reported, its session was not destroyed, and invites waited forever. | Flags are cleared when the player is home already. |
| P1 | Whole module | File-level `using namespace` and repeated helper names clash as soon as the compiler merges files. That starts with a commit or a fresh clone: the project would no longer build. | Moved into functions, and every name is unique. |
| P2 | `AHouseGameMode::EnterAt` | A kid whose start was taken had to watch the whole round. | Same fix as for Mom. |
| P2 | `AHouseGameMode::TurnIntoTattletale` | A caught kid could come back without a body if somebody stood at the front door. | Also tries the kids' starts, then squeezes in. |
| P2 | `AHouseGameMode::Logout` | When the last kid left during Mom's first look, the round ended although somebody was waiting to play. | Whoever waits is let in first. |
| P2 | `AHouseGameMode::PostLogin` | A bot made room before the newcomer counted. If it was the last free kid, the round ended. | The newcomer counts first. |
| P2 | `AHouseGameMode::MakeRoom` | An AI Mom could be sent home mid-round, which ended it. | She stays until the round is over. |
| P2 | `AHouseGameMode::ReturnToLobby` | An AI Mom going home overwrote the line that says why the round ended. | That line is written last. |
| P2 | `AHouseSeeker::Stun` | Mom fainting while creeping sank into the floor. | She stands up first, and the body returns to its exact place. |
| P2 | `AHouseSeeker::ChangeHands` | When the AI took over a Mom who was crouching or holding **V**, she stayed crouched, or "kept talking" with her own lines muted. | Crouch and voice are let go. |
| P2 | `AHouseHider::EndDodgeRoll` | A roll cut short by a bonk left a guest crouched. | Everybody in reach of a knock stands up first. |
| P2 | `AHouseHider::Tick` | A crouch key pressed in mid-air, or held through a bonk, was ignored. | A held key counts as soon as crouching is possible. |
| P2 | `AHouseHider::HandleHideInteractRequest` | A second **E** on a laggy line hid a disguised kid with the toy still around them. | The disguise is dropped first. |
| P2 | `AHouseSpot::ApplySpotState` | After a refused or cut-short check, the door stood open with the kid hidden inside. | The door is told every state, not only events. |
| P2 | `UHouseSpotAnimatorComponent::HandleSpotEvent` | An occupied spot never went to sleep, and its curtain swayed on some machines only. | Same fix. It now sleeps. |
| P2 | `UHouseSpotAnimatorComponent::UpdatePanelTransform` | The door spring went wild below about 10 fps. | Fixed small steps. |
| P2 | `UHouseChaosEventComponent::DrawEvent` | Events drawn before a rule change could still bring a power cut to a round without lights. | Such an event is skipped. |
| P2 | `UHouseChaosEventComponent::FinishEvent` | An answered phone sent its state to everybody every frame for about 2 s. | Sent once. |
| P2 | `AHouseController::UpdateSpectating` | Spectators with a controller could not look around. | The right stick turns the camera. |
| P2 | `SHouseRosterList::Refresh` | Each refresh of the player list lost the focus. On a controller it jumped to **START MATCH**. | Focus returns to the same player's button. |
| P2 | `GetShownName` | The player list and its questions showed real names with **Hide names** on. | Stand-in names. |
| P2 | `SHouseLobbyWidget::ReadNotice` | The host's line about a new Mom held her real name with **Hide names** on. | It says "There is a new Mom!" |
| P2 | `SHouseSpectatorBar::Update` | The watched player's name stayed up after switching **Hide names** on. | The bar also reacts to the switch. |
| P2 | `HouseNews::Describe` | Stand-in names such as "The Coral Red kid" were cut to 14 letters, here and in three more places. | Only real names are shortened. |
| P2 | `SHousePauseMenuWidget::OnPreviewKeyDown` | Pressing **F1** or **F2** while a key was being rebound cast a vote instead, here and in the lobby. | A waiting key capture comes first. |
| P2 | `UHouseTutorialDirector::EndPlay` | Three classes never unsubscribed from key-binding changes. | All unsubscribe in `EndPlay`. |

Left alone on purpose:

- Two photo moments inside one hitch of more than two seconds give one photo fewer.
- Awards find their winner by name. That goes wrong only when two players have the same name and Hide names is on.
- `Round.Subtitle` and `Award.StatLine` reach every guest, but no screen shows them.
- Below about 23 fps, things can end up as much as 1 cm away from where they were after a door has shaken them.

### The house, closed on 24 December

The house was a dollhouse: no south wall above knee height, no ceiling over seven rooms and no roof. From most rooms, and through the front door, you looked into the void.

| Sev. | Where | Root cause | Fix |
|---|---|---|---|
| P1 | `L_House` | Walls, ceilings and roof were never built. The walls that did exist stopped at the ceiling without reaching into it, in all 13 rooms with walls. | `Scripts/enclose_house.py` closes the house; see the README. `Map.CeilingAndEnclosureAudit` keeps it closed. |
| P2 | `L_House`, living room | An invisible obstacle, three metres tall, stood in the corner. A former version of `optimize_house_performance.py` deleted everything it had merged when it ran a second time. The bookshelf went, its collision stayed. Four light switches, two picture frames, three skirting boards and a window sill went with it. | All of it is back. The script can now take its merged pieces apart again. |
| P2 | Map scripts | They could not build the house from nothing: the second floor's script stopped at duplicate hiding spots. The kitchen counter, fridge and cabinet got collision boxes much smaller than themselves, a board covered the TV, and one picture hung inside a wall. | Fixed. The scripts build the whole house from an empty map in about seven minutes. |
| P2 | `M_HouseShingles` | A usage flag was missing. The roof would have been grey in a packaged game. | Every material that the scripts make now has its flags. |
| P2 | `AHousePolaroidCamera::Snap` | The engine ignores the exposure settings of a camera that keeps no earlier frames, so every round photo was taken at the same fixed brightness. The closed house runs half a stop darker for players, and its photos came out washed out. | The exposure goes in as a tint, which does count, and the fill light is a third weaker. The Polaroid test measures the brightness. |
| P3 | `alarm_clock_01`, `standing_picture_frame_01` and `_02` | Their glass is see-through only in the alpha channel of its picture, which the import drops. Three picture frames were black plates and two alarm clocks had no face. | They have the glass of the windows. `dress_imported_assets.py` sees to it. |
| P3 | `L_House`, garden on the west side | The tree used the texture of another model kit and was plain white. The fence was a row of U-shaped pieces that ran into each other. Both show through the new windows. | A tree and a plank fence like the ones in the backyard. |

### Windows and evening light, later on 24 December

| Sev. | Where | Root cause | Fix |
|---|---|---|---|
| P2 | `L_House`, living room, kitchen, porch | The west window, the kitchen window and the panes of the front door were painted on something solid. | Real openings with a casing, a sill, bars and one pane each. `Map.WindowsAndSkyboxAudit` keeps them that way. |
| P2 | `L_House`, outside | Behind the fence the lawn ended in an empty horizon. | Streets, 18 houses, woods and hills all the way round, under a dusk sky. |
| P2 | Low preset | It drew no shadows, so the sun shone through walls. The old weak sun hid that. | Low draws them too. That costs 0.6 ms on the Intel chip. |
| P3 | `AHouseIntroStage` | The window was solid, so the headlights could not shine in from outside. | One beam from outside, through the glass and the curtains. |
| P3 | `UHouseChaosEventComponent` | The new haze would have glowed on in a power cut. | It dims and comes back with the lamps. |

The ground-floor bathroom, kids' bedroom and master bedroom have no windows.

### Millwork, room colours and props, later on 24 December

| Sev. | Where | Root cause | Fix |
|---|---|---|---|
| P2 | `L_House`, ground floor | The panelling was painted on by the wall material. Only the great room had baseboards, in dark oak and with gaps. The rest of the ground floor had none. | Real baseboards, crowns, chair rails, panels and stair skirting from `Scripts/furnish_rooms.py`. `Map.TrimMaterialsAndPropsAudit` walks along every wall. |
| P2 | `L_House`, all rooms | A wall has one material and two rooms. Bathroom tiles showed in the master bedroom and the playroom, and one rose wall ran through three rooms. | Each room has its own colours. The side of a wall that wants another one gets a thin skin. |
| P2 | `M_HouseFinish` and the wall material | White paint and light furniture reflected up to 92% of the light, which washes out Lumen's shadows. | Both materials stop at 80%. |
| P1 | `M_HouseFinish` | Its new shader code did not compile for Shader Model 5. In a packaged game, everybody on DirectX 11 got brown furniture, trim, pictures and playpen. The first 0.8.2 zip had this. | Rewritten. Cooks without warnings, and the home screen looks right on DirectX 11 and 12. `package_playtest.ps1` now reports FAILED if a material does not compile. |
| P3 | `Hallway Coat Rack` | It pushed Mom's camera into her back when she ran past. | The camera ignores it. |

### Playpen toys, teammate camera and three fixes, 25 December

| Sev. | Where | Root cause | Fix |
|---|---|---|---|
| P2 | `L_House`, creaky stairs | A bulb hung in mid-air over the stairs to the basement, with no ceiling above it to hang from. | A lamp on the wall beside the steps. |
| P1 | `L_House`, grandfather clock | It had no collision, so kids could stand inside it. | Solid from floor to top. `Performance.MeshesMaterialsAndPresets` tries nine places in it. |
| P2 | `UHouseSpotAnimatorComponent` | It drew a door panel in front of a hiding spot whenever somebody went in, also where the furniture has no such door. | The panel is gone. Sounds, dust and shaking stay. |
| P2 | `FHouseBindings::Load` | A settings file from before an action existed would have put every key back to its default. | The new action finds a spare key. |

New: toys to throw from the playpen, and a camera that follows free teammates from there. See "Playpen toys and the teammate camera" in the README.

### Detective kit and Midnight Snack Run, later on 25 December

New: nanny cams with a monitor, wet footprints, light switches and door latches, and a fifth mode. See "Midnight Snack Run" in the README. Found while building and testing them:

| Sev. | Where | Root cause | Fix |
|---|---|---|---|
| P1 | `UHouseNannyMonitor` | Quitting a round with the monitor open crashed the game. | It lets go of its picture first. |
| P1 | `L_House`, big bed | Mom does not fit between the left half and her wardrobe. A kid asleep there could not be checked. | A sleeping bag by the window instead. The mode's test walks Mom to every bed. |
| P2 | `AHouseSeeker::CanReachSpot` | She measured to the middle of a bed, so its foot was out of reach. | She takes hold of the covers wherever they are nearest. |
| P2 | `UHouseTummyComponent` | The chocolate on a kid's face was inside the head. | It sits on the skin around the mouth. |
| P2 | `AHouseAIController::Go`, all modes | A bot that changed its mind within a moment of planning a path walked the old path to its end first. | It turns round as soon as it may plan again. |
| P2 | `FHouseMomBrain` | The AI Mom left a dark bedroom right after switching on the light, and tried to stand on the big bed. | She looks round the room first, and stands beside the bed. |
| P3 | `SM_BedLump` and the other bedclothes | The importer made its own normals, so every little face was flat. | The model's own normals are kept. |

## 2. Verification matrix

"Test" means an automation test exercises it. "Audit" means a script or screenshot from this sweep. "Read" means code review only.

| Phase | Item | Result | Evidence |
|---|---|---|---|
| A | Editor Development, Game Development, Shipping | 0 errors, 0 warnings | Build logs |
| A | Python scripts under UE's Python 3.13 | All compile with warnings as errors; every `unreal` call and asset path exists | Audit |
| A | The map scripts build `L_House` from an empty map | Pass, before `furnish_rooms.py` was added; not repeated with it. The result went through the enclosure, floor and material tests, and was compared with the shipped house piece by piece | Audit |
| B | Map Check | 0 errors, 0 warnings | Audit |
| B | Data Validation, all of `Content` | 0 errors, 30 warnings, all about demo poses in `FreeAnimationsPack` that the game does not use | Audit |
| B | Redirectors, missing references, empty material slots, duplicate meshes | None | Audit |
| B | Clearance: 33 hiding-spot exits, 25 playpen release points, 2 trampoline landings, laundry chute | All clear | Audit |
| B | Stairs, reachability, mischief and snack points | Pass | Test |
| B | Footstep surfaces and physical materials agree | 71 surfaces | Test |
| B | Shadow-casting lights | 2: the sun and the living-room window | Test |
| B | Floors: 885,000 lines dropped on a 10 cm grid through every storey | No holes | Test |
| B | 279 pieces of furniture and props within 1 cm of what they stand on; nothing hangs in the air | Pass | Test |
| B | Text or labels in the world | None | Test |
| B | A host and two guests run, roll, sneak and climb into about 200 corners, doorways, stairs, hiding spots and playpen edges | Nobody falls through | Test |
| B | Anyone who does end up under the map is put back where they last stood, on every machine | Pass, six ways | Test |
| B | Ceilings: a line straight up from chest height every 50 cm, in all 16 rooms and halls | Every line meets a ceiling or the stairs. In the open house, 8,901 of 8,977 lines from the rooms without a ceiling met the sky | Test |
| B | Front door: 2,220 lines fanned out from the porch and the doorstep | None gets out of the house. 641 did before | Test |
| B | 1,500 lines in every direction from ten places in each room; the corners and tops of the walls; the walls over 19 doorways | No gap anywhere, and every part reaches into the next | Test |
| B | Mom's camera on its full arm in every room, standing and jumping | No ceiling pushes it in | Test |
| B | Invisible obstacles | Each one has the furniture it stands for inside it | Test |
| B | Lifting the roof for Mom's first look, and closing it again | One slower frame each time, 18 to 39 ms, on the camera cut | Measured |
| B | Power outage restores the lights and the haze on every machine | Pass | Test |
| B | 25 panes: one layer, solid, no shadow, no gap along any edge. Curtains: no collision, no shadow | Pass | Test |
| B | Out of every pane in 31 directions | Yard, houses, woods or hills before the sky, every time | Test |
| B | Baseboards, crowns and chair rails, felt for every 10 cm along the walls. No collision, no shadow | No gap but the doorways and windows | Test |
| B | What a foot lands on in 14 rooms, every 70 cm; the brightness of every paint | Always a surface with its own footstep sound; nothing above 82% | Test |
| B | The new props: grounded, solid if they are in the way, a hole in the navmesh around those, none pushes Mom's camera | Pass | Test |
| B | The slipper off a window, for the host and two guests | Rings like glass, and turns within 40 cm of where the aim line said | Test |
| C | Slipper, carry, carry camera, hiding spots, Lullaby Lock by remote guests, repeated cues, jailbreak | Pass | Test |
| C | 60 ms lag, dropouts mid-action, late join | Pass | Test |
| C | Guests against the host at 80 ms each way, 15 ms jitter, 2% loss: movement, throws, carrying, hiding spots, the lock, clocks, both cutscenes | Pass, with no position corrections | Test |
| C | Caged kids cannot mantle or roll out | Pass. Emotes play in place | Test, Read |
| C | Playpen toys, two guests at 60 ms: six at most, nothing to stand on, Mom's speed and camera untouched, the server's cooldown holds | Pass | Test |
| C | Whom a captive may watch, in all five modes and after a friend turns tattletale; back in their own body in the first frame after the release, for the host and a guest | Pass | Test |
| C | Five modes, chaos events, Overdrive, House Boot Camp | Pass | Test |
| C | Bots: lobby, a friend taking a bot's place, six-player rounds on both sides, all five modes, the lock, chute, trampoline, decoys, co-op at 60 ms lag, clean-up | Pass, at 0.04 to 0.27 ms of server time a frame for five bots, depending on what else the PC runs | Test |
| C | Navmesh: hiding spots, playpen, jars, appliances and pickups a kid can walk to | All but the trampoline's own mat, on purpose | Audit |
| C | Nanny cams, footprints, switches and latches with two guests at 60 ms; alerts on Mom's screen only | Pass | Test |
| C | The monitor at 1080p on High: GPU time closed, open at 20 pictures a second, closed again | 7.37, 7.67 and 7.44 ms. No picture is taken while it is closed | Measured |
| C | Midnight Snack Run with two guests at 60 ms: raiding, eating, wiping, all five things that give a kid away, both outcomes of a check, hunger on nobody else's screen, every way to win | Pass | Test |
| C | Seven beds, each with room to get out of and at least 16 places from where Mom can check it | Pass | Test |
| C | The AI Mom at the door of a dark bedroom with a guilty kid in it: light first, then the right bed | Pass, 14 of 14 runs over all seven beds, in 1 to 4.4 s | Test |
| C | Two-Mom mode | **Does not exist.** Tattletale's converted kids are the only extra seekers | Read |
| D | HUD at 1080p, 3440x1440 and 4K | No overlap or clipping | Screenshots |
| D | No `Canvas` debug drawing | None in the source | Audit |
| D | Teammate indicators: Mom never sees a mark on a kid, as host and as guest, in all five modes | Pass, checked on every screen every frame | Test |
| D | Drawing seven teammate marks | 0.009 to 0.028 ms a frame in a Development build | Measured |
| D | Typing a join code fires no hotkeys; Streamer Mode; Esc order; slow motion always ends | Pass | Test |
| D | Every menu, pane and HUD zone with six players and 32-letter names at 1280x720, 1280x800, 1920x1080, 2560x1440, 3840x2160, 3440x1440 and 5120x1440, at 85% and 125% UI Scale and with a 10% margin | Nothing cut off, overlapping, too small or outside the frame | Test |
| D | The same screens looked at, and the window resized while a menu or a round is open, down to 800x600 | Clean | Screenshots. Not every screen at every size |
| D | A friend's name stands on their head at all seven sizes and three UI Scales | Within 1.5 pixels | Test |
| D | Changing keys mid-match, conflicts, reset, badges for keyboard and controller, no flicker from stick drift | Pass | Test. No real controller |
| C | Kick, ban and refused rejoin, vote kick, AI playing for a Mom who fell asleep and handing her back | Pass | Test. Not with real Steam accounts |
| D | Hit-stop slows only the kid and the slipper, never the match; bank-shot line, stars, "Mom is close", visual sound cues | Pass | Test, Screenshots |
| E | Mic clips: 5 s cap, 16 kHz, limiter, repeat playback, mute, RAM only, wipe on leave | Pass | Test. No real microphone |
| E | Four volume channels, saved only on release | Pass | Read |
| F | Boot invite, presence, achievements, disconnect recovery, join watchdog | Pass | Test. Steam was not running |
| F | Real invites, overlay, Steam P2P, Steam's own achievement pop-up | **Not tested** | Needs two accounts and the real AppID |
| F | `steam_appid.txt` | None in the repository or the cooked content | Audit |

## 3. Performance

1920x1080, uncapped, uncooked editor build with one real player. A packaged game has less CPU overhead.

| Preset | In a match | Draw calls | Home screen | Draw calls |
|---|---|---|---|---|
| Low | 7.1 ms, 142 fps (GPU 2.3 ms) | 287 | 7.2 ms, 140 fps (GPU 2.6 ms) | 420 |
| Medium | 9.5 ms, 105 fps (GPU 4.1 ms) | 343 | 10.5 ms, 96 fps (GPU 5.4 ms) | 532 |
| High | 11.5 ms, 87 fps (GPU 8.2 ms) | 359 | 12.0 ms, 83 fps (GPU 11.6 ms) | 539 |
| Epic | 13.9 ms, 72 fps (GPU 13.5 ms) | 397 | 18.2 ms, 55 fps (GPU 17.8 ms) | 621 |

- Those are from an RTX 4060 Laptop GPU. The same laptop's integrated Intel Iris Xe ran a match at 79 fps on Low and 57 fps on Medium. In the open house it was 92 and 60.
- In a match, the game thread took 4.2 ms on Low and 3.3 ms on Epic. The slowest 1% of frames were at 86 fps and 60 fps.
- The home screen on Epic is the heaviest scene.
- Eight real players on separate PCs were not measured.
- PSO precaching is on. Props, spots, the cage and the slipper sleep on the network until used.

### Before and after the level pass

Nine fixed views of the map with five kids, 1080p, the old and new level measured in turn. Two or more runs each, because the laptop's own clock speed moves the numbers by up to 20%.

| Preset | Before | Draw calls | After | Draw calls |
|---|---|---|---|---|
| Low | 7.0 ms, 143 fps (GPU 2.3 ms) | 206 | 6.8 ms, 148 fps (GPU 2.3 ms) | 188 |
| Medium | 10.9 ms, 92 fps (GPU 3.9 ms) | 304 | 9.6 ms, 105 fps (GPU 3.6 ms) | 244 |
| High | 9.6 ms, 104 fps (GPU 8.3 ms) | 309 | 9.4 ms, 107 fps (GPU 8.4 ms) | 259 |
| Epic | 15.1 ms, 66 fps (GPU 13.4 ms) | 355 | 13.4 ms, 74 fps (GPU 12.9 ms) | 306 |

- Epic is the clear gain. Low and High are the same speed as before within the noise: the engine's fixed render-thread work sets the pace there, not the level.
- The slowest 1% of frames on Epic went from 25 ms to 18 ms.

### Before and after closing the house

The same nine views, the open and the closed house measured in turn.

| Preset | Open house | Draw calls | Closed house | Draw calls |
|---|---|---|---|---|
| Low | 6.4 ms, 156 fps (GPU 2.2 ms) | 188 | 6.4 ms, 156 fps (GPU 2.2 ms) | 198 |
| Medium | 8.3 ms, 120 fps (GPU 3.5 ms) | 249 | 8.3 ms, 121 fps (GPU 3.6 ms) | 263 |
| High | 9.6 ms, 104 fps (GPU 7.9 ms) | 263 | 9.8 ms, 102 fps (GPU 8.0 ms) | 276 |
| Epic | 13.0 ms, 77 fps (GPU 12.5 ms) | 309 | 13.5 ms, 74 fps (GPU 13.0 ms) | 330 |

- The worst view, across the kitchen into the living room, lost more: 6.5 to 7.1 ms on Low, 9.7 to 11.5 ms on High and 12.3 to 13.9 ms on Epic. Walls and lamps now fill what used to be sky.
- The two chandelier lights are the dearest part. They take 0.65 ms on the Intel chip.

### Before and after the windows and the neighbourhood

The same nine views on Low, both levels measured in turn, two runs each. The laptop ran slower that evening than for the tables above, with either level.

| Preset | Closed house | Draw calls | With windows and neighbourhood | Draw calls |
|---|---|---|---|---|
| Low | 8.1 ms, 123 fps (GPU 2.8 ms) | 253 | 8.1 ms, 123 fps (GPU 2.8 ms) | 263 |

- The new level alone, one run each: Medium 9.4 ms, 107 fps (GPU 3.7 ms), High 11.3 ms, 88 fps (GPU 7.9 ms), Epic 13.2 ms, 76 fps (GPU 12.7 ms). GPU times are within 0.4 ms of the table above.
- On the Intel chip on Low, the GPU takes 10.8 ms for the usual match view, up from 10.0 ms.

### Before and after the millwork, room colours and props

The same nine views, the old and new content measured in turn. Two runs each; Medium one, High four.

| Preset | Before | Draw calls | After | Draw calls |
|---|---|---|---|---|
| Low | 8.8 ms, 113 fps (GPU 2.9 ms) | 261 | 9.0 ms, 112 fps (GPU 3.0 ms) | 268 |
| Medium | 10.8 ms, 93 fps (GPU 3.9 ms) | 280 | 10.4 ms, 96 fps (GPU 4.0 ms) | 284 |
| High | 11.0 ms, 91 fps (GPU 8.4 ms) | 289 | 11.5 ms, 87 fps (GPU 8.3 ms) | 295 |
| Epic | 14.6 ms, 69 fps (GPU 13.8 ms) | 341 | 15.0 ms, 67 fps (GPU 13.9 ms) | 341 |

- The GPU does the same work as before within 0.1 ms on every preset. The frame times differ by less than two runs of the same content do.
- On the Intel chip on Low, the GPU takes 11.2 to 11.6 ms for the usual match view with the new content and 11.2 to 11.4 ms with the old.
- After the Medium, High and Epic runs, the millwork was split into one batch per room. Only Low and the Intel chip were measured again after that.

## 4. Builds, tests and what is left

- **Tests:** all 53 pass on the final code and house of 25 December: 52 in three editors side by side, and `Network.HostClientParity` alone after them. That one measures timing and has failed in every run with three editors at once, most recently with the victory scene 0.28 s apart. Run it with at most two.
- **Chute test:** `ListenServer.YardAndBasement` failed once and passed twice after that. It pressed E while the kid was still in mid-bounce, so it now waits until they stand.
- **Cook of 0.8.2:** 1,612 packages for Windows, 0 errors, 0 warnings. On the cooked files alone, the home screen was looked at on DirectX 11 and 12. The other rooms were not, since the millwork, room colours and props. Nothing has been cooked since the playpen toys, the detective kit and Midnight Snack Run. The Shipping build compiles.

### Before the game is sold

1. **Licences.** The licence of these is not recorded anywhere, and all of them ship: `Cute_Furniture_Free`, `DeadBodies_Poses_nikoff`, `FreeAnimationLibrary`, `FreeAnimationsPack`, `FreeSampleAnimationSet`, `Free_Sounds_Pack` and the `BabyDiapered` model. Check each in your Fab library and note it in `CREDITS_AND_LICENSES.md`.
2. **Unreal Engine logo.** The opening screen shows it, and Epic has to approve that before a public release. In Epic's Developer Portal, accept the [Unreal Engine Trademark License Agreement](https://dev.epicgames.com/docs/dev-portal/unreal-engine/ue-trademark-license) as the organization's owner or an admin, then submit a picture or video of the screen. Allow up to 30 days.
3. **AI disclosure.** Mom and Kid were made with Ara 3D Gen. Steam's content survey asks about AI-generated content.
4. **AppID.** Follow [STEAMWORKS_PORTAL_SETUP.md](STEAMWORKS_PORTAL_SETUP.md): two lines in `DefaultEngine.ini`, 19 achievements, the rich presence file, depot and launch option.
5. **Version.** `ProjectVersion` is 0.8.4, not packaged yet. Raise it before every new package and add a matching `Saved/PLAYTEST-README-<version>.txt`, or the script overwrites the last zip.
6. **Package Shipping** and check that the `Windows` folder has no `steam_appid.txt`.
7. **Two PCs, two Steam accounts, on a private branch:** invite with the game closed and mid-match, overlay focus, a full round, push-to-talk and a mic clip, the host quitting, the host's process being killed, then hosting again at once.
