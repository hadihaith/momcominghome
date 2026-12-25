# Mom's Coming Home

A Windows PC chaotic multiplayer meme hide-and-seek prototype for Unreal Engine 5.9, built from the Third Person template's mannequin, locomotion, and Enhanced Input assets. The garage door just opened and nobody thawed the chicken! It supports one listen-server host as Mom and up to seven panicking kids. Mom and the kids keep a running score across rounds until the lobby is closed.

## Play in Unreal Editor

Open `MomsSlipper.uproject`. The startup map is `/Game/House/L_House`. In the Play menu, choose **Play As Listen Server** and set **Number of Players** to **3**. The project supplies those as the initial editor defaults. Press **Enter** in the host window once the other players have joined.

These are the default keys. Change any of them under **Settings > Controls**. The controller layout is in [Keys, controllers and badges](#keys-controllers-and-badges).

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
| Left Ctrl | Hold to crouch and sneak, as a kid or as Mom |
| X | Fart as a kid (9-second cooldown). Works on foot, while hidden, and while Mom carries you |
| Left mouse button | As Mom, throw the slipper during Hunt. As a carried kid, cry for help (1.5-second cooldown) |
| Left mouse button, in the playpen | Toss a toy at Mom |
| Q, in the playpen | Watch a teammate, and back. A and D, or the mouse buttons, change to the next one |
| Hold right mouse button | Charge the slipper for a faster, flatter throw, then release with the left mouse button |
| Left mouse button, in Midnight Snack Run | Hold to eat the snack in your hands, as a kid |
| R, in Midnight Snack Run | Wipe the chocolate off your face, as a kid |
| Q, as Mom | Put a nanny cam on the shelf or wall you look at. While the monitor is up, show the other cam |
| G, as Mom | Check the baby monitor: tap to raise it or put it away, or hold it up for a quick look |
| Hold V | Proximity panic push-to-talk |
| Hold Tab | Show the score and the running chaos event during a round |

A carried baby only cries when its player clicks: the HUD shows **[LMB] Cry** while Mom holds the baby, and each click plays a cry that everyone nearby hears plus a burst of tears. The prompt disappears as soon as the baby is set down, dropped or freed.

A kid's fart leaves a green stink cloud about 1.6 m across for 2.5 seconds. If Mom walks into it, or a carried kid farts in her face, she suffers a 2-second "Stink Stagger": she gags, walks 30% slower, sees a green, wavy vignette with "STINK!", and fumbles the slipper for 0.8 seconds, which cancels any charge. She then ignores stink for 4 seconds. A fart never makes Mom drop the baby, and farting in a hiding spot rattles the door and leaks a green puff.

**The playpen is not the end.** A caught kid has an endless supply of toys: a rubber duck, a rattle and a soft foam block. A toy that hits Mom squeaks and bursts into stars, and does nothing else to her: she never slows down, and her view never shakes. A toy that misses squeaks on the floor, which draws an AI Mom now and then. **Q** looks over the shoulder of a kid who is still free, never Mom's or a tattletale's. When somebody starts on the lock, the screen glows gold and says **RESCUE IN PROGRESS!**, and the moment the gate opens the kid is back in their own body. Whoever hits Mom most often can be the round's **Ankle Biter**.

**Mom's detective kit** helps her find quiet kids, and every part of it can be beaten:

- **Nanny cams.** Two at a time; a third takes the place of the oldest, and **E** takes one back. A cam chimes on the seekers' screens, and names the room for two seconds, when a kid within 8 metres runs, jumps, opens a cupboard or sneezes, or walks upright through its view. Then it is quiet for four seconds. A crouched kid never sets it off. From beside or behind it, a kid can hold **E** for 0.8 seconds to slap a dinosaur sticker over the lens, which Mom peels off with **E**. A fart next to it fogs the picture for eight seconds and starts a false alarm.
- **Baby monitor.** What the cams see, in green night vision at the bottom right. Mom walks a quarter slower while she looks at it.
- **Footprints.** Flour in the kitchen, wet mats in two bathrooms, mud in the garden and paint in the garage stick to small feet for seven seconds. The prints fade after six. Crouching leaves fainter ones, and a rug wipes feet twice as fast.
- **Light switches** beside the door of every major room. Anybody can use them with **E**, and an AI Mom sees less in the dark.
- **Child-proof latches** on the back door, the garage's side door and the door from the kitchen to the hallway. Mom flips one with **E**, on two doors at most. The door slides aside for her, but a kid has to stand on tiptoe and hold **E** for 1.4 seconds, with a click that gives them away.

**House mischief** gives the kids three ways to bait Mom, on both floors:

- **Lego buckets.** Three or four appear in random rooms each round. A kid grabs one with **E**, wears it on their back, and spills it with **G**: a patch of bricks 130 cm in radius that lasts 25 seconds. Kids walk over it safely. Mom yells "OWWW!", hops on one foot for 2 seconds, walks 45% slower and fumbles the slipper for 1 second, and the bricks scatter. She then cannot be caught by another patch for 4 seconds.
- **Noisy appliances.** The living room TV, the kitchen blender, the bathroom faucet, the boombox in the upstairs gallery, the vacuum in the master suite and the washing machine in the basement. A kid presses **E** to run one for 10 seconds, loud enough to hear from the other floor. Mom presses **E** to silence it, and mutters about it. Each can be used again 20 seconds after it was switched on.
- **Squeaky toys.** Three or four rubber duckies and whoopee cushions sit in doorways and hallways, reshuffled each round. Anyone who treads on one, Mom or kid, sets it off for the nearby rooms to hear.

**Slapstick** joins the house props every round:

- **Sugar stash.** Three or four glowing chocolate bars and soda cans hide on tables, counters and desks on both floors, with no marker on screen. **E** starts a 6-second **Sugar Rush**: 35% faster, 8 degrees more view, tiny pattering steps, giggling and a trail of sparkles. A 2-second **Sugar Crash** always follows: 25% slower, panting and waddling. The piñata's candy crashes too, and a slipper ends either one.
- **Decoy plushies.** One or two pillow dummies lie about. A kid grabs one with **E** and carries it under one arm. **E** again tucks it into an empty hiding spot in reach, or stands it on the floor. In a spot it rustles every 8 to 15 seconds like a restless kid, and nobody else can hide there. When Mom checks the spot or hits the decoy with the slipper it bursts into feathers with a clown horn, and she sees **BAMBOOZLED!** The slipper counts it as a miss, so she passes out as usual.
- **Tumbles.** A bonked kid cartwheels for 1.2 seconds, and towards the stairs or a ledge if one is close. On the stairs they keep rolling for up to 3.4 seconds. They always come to rest on open floor where Mom can pick them up, and she can grab them mid-tumble too. The 20-second clock starts at the bonk. Proximity voice stays on throughout.

**House Chaos** drops one random event into every round, somewhere between 1:45 and 1:15 left, with a one-line notice and a sting for everyone. A group sees all four before one repeats:

- **Power outage!** (18 seconds) The lights flicker and die, leaving moonlight. Mom's flashlight clicks on and follows her view, and the kids' pajamas glow faintly. The lights then fade back over 1.6 seconds.
- **The floor is Lego!** (18 seconds) Five or six glowing Lego patches cover the hallways on both floors, always including the stair landing, to toy-box music.
- **Candy delivery!** (20 seconds) A piñata by the playpen bursts into three candies. A kid who eats one with **E** gets a Sugar Rush: 35% faster for 6 seconds.
- **Mom's on the phone!** (15 seconds) A phone rings in a random room, marked on everyone's screen. A kid who reaches it first hangs up with **E** and runs 28% faster for 3 seconds. If Mom answers, a 4-second sonar ping shows her which room the nearest hiding kid is in, or the nearest free kid if nobody is hiding.

**Bedtime Overdrive** starts at 0:45 if at least one kid is still free. Chase music comes in and gets louder and up to 15% faster. Mom's slipper glows gold and comes back 20% sooner, and free kids run 10% faster.

The host can turn both off with **Chaos events** in the lobby's **MATCH** pane. It is on by default and the host's choice is remembered.

**House Rules** let the host bend a round. The pill under the mode in the lobby says what is in force (**HOUSE RULES: STANDARD**, **HOUSE RULES: CUSTOM (2)** or **PRESET: PINBALL CHANCLA**) and opens the drawer. Guests watch every change live, and nothing changes once a round has begun.

| Rule | Range | Usual |
| --- | --- | --- |
| Round time | 1:30, 2:00, 3:00, 4:00 or 5:00 | 3:00 |
| Mom speed | 0.80x to 1.50x, in steps of 0.05x. Tattletales count as Mom | 1.00x |
| Kid speed | 0.80x to 1.60x, in steps of 0.05x | 1.00x |
| Ricochets | 0 to 10. The last bounce of several can no longer hit anybody. The aim line shows three legs at the most | 2 |
| Slipper speed | 0.75x to 1.75x, in steps of 0.05x | 1.00x |
| Cooldowns | 0.25x, 0.50x, 1.00x or 1.50x for fart, dodge roll, cry and the slipper's way back, a miss included | 1.00x |
| Lights out | The power is off from the moment the kids are let loose until the round is over | OFF |
| Sugar overload | Twice the snacks and piñata candies, and half the sugar crash | OFF |
| Hardcore kids | Two more notes in every Lullaby Lock tune | OFF |

| Preset | What it changes |
| --- | --- |
| STANDARD HOUSE | Everything back to usual, like **RESET TO STANDARD** |
| PINBALL CHANCLA | 10 ricochets, slipper 1.40x, cooldowns 0.50x |
| TURBO TODDLERS | Kids 1.45x, Mom 1.30x, sugar overload, 2:00 rounds |
| LIGHTS-OUT HORROR | Lights out, everybody 0.90x |
| GASSY ANARCHY | Cooldowns 0.25x, sugar overload |

Changed rules show as one line in the round's intro and in the pause menu, and never on the HUD. Challenge achievements such as **Grounded Forever** and **Nothing But a Lamp** need rules at least as hard as usual for that side. Tricks such as the bank shot and the face fart count under any rules.

Footsteps change with the floor: wood creaks, rugs thump softly, bathroom and kitchen tiles tap, the stairs sound hollow, the lawn rustles, concrete slaps and the paddling pool splashes. Mom's house-slipper steps are heavy and carry through walls and floors, muffled. Kids' steps are lighter and quieter, and nearly silent while crouching with Ctrl.

**Mom can creep too.** While she holds Ctrl she walks at 300 instead of 780, her steps are quieter, they draw no visual sound cue and AI kids do not hear them. She can throw and check spots from a crouch, but stands up to carry a kid.

Emotes cancel as soon as you walk or jump, so they are safe to spam mid-chase. They do not play while hidden, carried, fainted, rolling or solving Lullaby Lock, or while Mom is carrying, charging, checking a spot or stunned. On the victory screen the posed characters act them out.

Each player gets their own clothing colour when they join: sky blue, coral red, sunny yellow, mint green, lavender purple, tangerine orange, bubblegum pink or teal. The kid wears it in the lobby, in the round, on decoys and on the victory screen, and the roster shows it as a dot. In the lobby everyone stands in the living room, Mom with the slipper, and **4** to **7** and **X** make your own character perform while you wait. Click the **MOM'S COMING HOME** title on the home screen for a surprise.

Talking with **V** makes your character's head bob, wag and swell with your voice, and Mom's jaw flaps. A kid who talks inside a hiding spot sounds muffled, and whatever stands beside it shakes harder the louder they are. The host can switch on **Baby voices** in the lobby's **MATCH** pane to raise every kid's proximity voice by 4.5 semitones; it never affects Mom.

**Settings > Gameplay** has **Streamer mode**, also on the eye button beside the join code in the lobby. It shows the join code as `••••••` (and hides a code being typed), while **Copy code** still copies the real one. With **Hide names** on, lobbies not hosted by a friend are listed as House #1, House #2 and so on, and everybody else in the house goes by their role: "Mom" or "The red kid", also in the player lists and when the host kicks somebody. Both are saved to GameUserSettings.ini straight away.

**Teammate indicators** on the same page marks your own team. Kids see each other as small arrows in their outfit colour, through walls too. Up close, or when looked straight at, the arrow opens into a name with a voice icon. A carried kid is marked **CARRIED** and a caged one with a padlock and the distance, at the edge of the screen if they are out of view. Mom never sees a mark on a kid, and kids never see one on Mom. **MINIMAL** leaves out the names and **OFF** hides everything.

Mom and the kids also say things by themselves: Mom when she gets home, bonks or picks up a kid, or treads on Lego or in a stink cloud, and the kids when they are bonked, picked up, crying or broken out of the playpen. Each kid's voice has its own pitch.

**Voice** in the lobby replaces eight of those sounds, including the cry and the fart, with your own voice. Press **REC**, talk, and press **STOP**, or let it stop by itself after five seconds. **PLAY** lets you hear a line, and **CLEAR** brings the default back. Everybody in the lobby hears your clips, from your character and muffled in a hiding spot. Clips last until you leave the lobby. They are only ever kept in memory, never in a file, and are wiped on every machine when you leave. To not hear somebody's clips, use **••• > Mute clips** beside their name in the roster, or set **Settings > Sound > Other players' clips** to FRIENDS ONLY (Steam friends) or OFF, which is the safe choice for a stream.

**Settings > Sound** has separate Master, Music, Sound effects and Character voices sliders, each with its own mute. Music covers the home theme and the cutscenes' scores. Character voices covers the lines above, including the cry and custom clips, but not proximity voice. Sound effects covers everything else, including the default farts and menu clicks. Settings are saved to GameUserSettings.ini when you let go of a slider.

A round opens with a five-second intro: Mom's headlights break up a party, a banner says who is Mom and what the round is about, and everybody runs for it. **Space** skips it if the host or half of the players press it. The host can set **Intro** to ON, FAST or OFF in the lobby's **MATCH** pane; FAST leaves out the party, and OFF gives Mom 5 seconds to study the house instead. The babies then get 60 seconds to hide or YEET a prop while Mom waits on the porch with the clock, or in the dark if the intro is off. Mom has 3 minutes to get everyone into the living room playpen. A slipper hit knocks a baby down for 20 seconds, including by hitting the entrance of an occupied hiding spot. Mom can carry the baby with **E** and press **E** again at the lock before the recovery timer expires. Babies can walk around inside the pen. A free baby can press **E** at the lock, watch the cues (three, or four when two or more babies are inside), and replay them with **1** for Moon, **2** for Star, and **3** for Cloud.

The slipper spins back to Mom's hand on impact or after 5 seconds. Hitting furniture stuns Mom for 3 seconds. The result screen names the winner and up to three awards. **Tab** opens **Match Stats** with the scoreboard, and there the host can also rotate Mom or stop the automatic return to the lobby. Then the house resets.

Players who join during the intro, Chaos or Hunt spawn as kids at the kid start farthest from Mom. Players who join during the Glance or Results screen wait for the next spawn. If the host leaves, connected players return to the lobby instead of hanging on a dead connection.

The slipper can nudge its aim toward a visible kid within 3.5 degrees at release. Throws follow a gravity arc; a charged throw is faster and flatter, and the aim line previews the same path. Play Dead replicates the ragdoll state and pelvis position, with local physics producing the limb motion. The mantle uses a prototype jump pose with a root-motion track and the `MantleLedge` Motion Warping window. [Epic Games Motion Warping documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine)

## Play over Steam

Steam displays **Spacewar** for this playtest because it uses Valve's development App ID 480. The in-game browser filters for compatible Mom's Coming Home lobbies. The Steam Sockets build uses lobby version `v18` (`MOMS_COMING_HOME`). Everyone needs this build, and the host must open a new lobby after updating. [Valve's Spacewar documentation](https://partner.steamgames.com/doc/sdk/api/example)

Run the same Windows playtest build on both PCs with each player signed in to Steam. Use **HOST HOUSE** or **F1** to create a private lobby. The host can switch **Invite > Lobby** between **PUBLIC** and **PRIVATE** without restarting the lobby. **JOIN HOUSE** or **F2** finds public and Steam friends’ lobbies, with friends shown first. Select a result and click **Join** or press **J**.

To share the lobby with anyone on Steam, open **Invite**, click **Copy code** and send it to them. They can paste it in **JOIN HOUSE** and click **Use code**. The same code works across visibility changes and expires when the host closes the lobby. Anyone who has the current code can use it. The host can also use **I** for the Steam invite overlay. Keep the receiving game open when accepting an invite. **F4** leaves the lobby.

The prototype uses Steam's shared development App ID `480`. The App ID is set in one place, the `[OnlineSubsystemSteam]` block of `Config/DefaultEngine.ini`, whose comment names the two lines to change. [Docs/STEAMWORKS_PORTAL_SETUP.md](Docs/STEAMWORKS_PORTAL_SETUP.md) has the achievements, the rich presence file and the checklist for moving to a real App ID. Launch with `-nosteam` or `-lan` for the local LAN session fallback. If Steam isn't running, the home screen says so instead of greying out **HOST HOUSE** without a word.

Steam invites work from anywhere. Accepted with the game closed, Steam starts it with `+connect_lobby <id>`, and the home screen shows "Joining friend's house..." until the lobby is joined. If Steam has not signed in after 15 seconds, the invite is given up with a toast. Accepted in another lobby or mid-round, the game leaves that session first, wipes every custom mic clip from memory, clears slow motion, the pause menu and held keys, then joins. A full lobby, a closed one, or a different build of the game gets a toast saying which. With the Steam Overlay switched off, **Invite friends** says to copy the code instead. Opening the overlay mid-round opens the match menu so nothing stays held. Closing it hands the keyboard and mouse straight back.

Nobody gets stuck when a connection goes wrong:

- **Host leaves on purpose.** When the host leaves, leaves a match or quits, every guest is told first and goes home within a second with "The Host closed the lobby." Nobody waits for a timeout.
- **Host crashes or loses the internet.** Guests see a pulsing "CONNECTION UNSTABLE..." chip in the top-left corner after 2 quiet seconds. It goes the moment the host is heard again. After 15 seconds of silence (`ConnectionTimeout` in `DefaultEngine.ini`, down from the engine's 80 on Steam and 60 on LAN) the guest goes home. `InitialConnectTimeout` keeps the engine's long default, because it covers a guest's map load.
- **Join hangs.** A join gives up after 15 seconds with "Connection timed out while joining house." **[ESC] CANCEL JOIN** gives it up at once.
- **Messages.** Every drop or failed join explains itself once, in plain words, with a toast and a soft chime: the host left, timed out, the house couldn't be reached, it is full, or the game versions differ.
- **Clean return.** On the way home the game wipes the custom mic clips, ends any slow motion or pause, takes down every menu and the HUD, gives back the mouse, and sets rich presence to the home screen.
- **Leftover sessions.** A session a drop left behind is destroyed before the next Host or Join, so those work on the next click.

**MomsSlipper.Network.RecoveryAndCleanup** covers:

- the wording for every failure type
- a drop reported three times in one frame recovering once, during slow motion with the menu open, with the clips wiped and the left-over session destroyed
- the watchdog and **[ESC] CANCEL JOIN** freeing the lobby buttons
- the unstable chip during a real two-second packet blackout
- a host and two guests where the host leaves and the remaining guest is home in under a second

### Keeping the house friendly

The **•••** button beside every other person's name opens what you can do about them, in the lobby and under **Esc > ROSTER** alike. **Mute voice** and **Mute clips** are there too.

- **Profile** opens that player's page in the Steam overlay. It is hidden on a LAN and with `-nosteam`.
- **Kick** and **Ban** (host only) ask first. The guest is told why, goes home and has their custom mic clips wiped from every machine at once. The round rebalances as it does when anybody leaves. A kicked player may come back; a banned one may not until the host closes the lobby.
- **Vote kick** (everybody but the host, with three or more people in the house). A pill in the top right asks everyone: **F1** yes, **F2** no, or **L3** and **R3** on a controller. It takes more than half of everybody except the player in question, within 20 seconds, and counts as a ban. Asking counts as a yes. Each player can ask once every 90 seconds. Nobody can vote out the host.

Bans live only in the host's memory, in `UHouseGameInstance::SessionBannedPlayerIds`: the account, plus the network address, which is all a LAN has to go by. `AHouseGameMode::PreLogin` turns a banned player away with "You were removed from that house." On a LAN, everybody behind the same address is turned away with them. `UHouseModerator` does the kicking and counts the votes on the server.

**If Mom's player falls asleep**, the hunt goes on. After 25 seconds without a key, a click or a look round, an alarm and a banner count down on their screen only. At 35 seconds AI plays Mom, with the lobby's bot skill, and her tag reads **[AUTO]** to the tattletales. The player stays in the round as Mom and sees through her eyes, and any key, button or real mouse movement hands her back where she stands. Winning that way unlocks nothing unless they also played a fair part of the round themselves. `UHouseMomGuard` does this, only in the hunt and never in the tutorial.

**MomsSlipper.Moderation.BanAndAfkMomGuard** plays all of it with a host and two guests: a kick and a rejoin, the warning, the takeover and the way back, a failed and a passed vote, a refused rejoin, and the bans going when the host closes the lobby.

**MomsSlipper.Steam.AchievementsAndBootInvite** checks the `+connect_lobby` parsing and the boot-invite status, the invite error toasts, the presence keys for every screen and for public, private and Streamer Mode lobbies, the achievement IDs against `DefaultEngine.ini`, the tutorial-only rule, and real Lego and fart unlocks over the network. Each unlock happens once with one toast, and an invite accepted in a lobby wipes the recorded clips before leaving. It can't check a real Steam lobby, invite or overlay: try those with two Steam accounts.

Friends see where you are in their friends list: on the home screen, in the tutorial, waiting in a lobby with the player count and mode, or in a match. Only public lobbies offer **Join Game** and party grouping; private lobbies and Streamer Mode leave those out, and direct invites still work. Achievements unlock once each, through Steam on a real App ID. In the editor, with `-nosteam` and on App ID 480, an **ACHIEVEMENT UNLOCKED!** card appears in the top-right corner instead. Steam voice uses push-to-talk and a positional talker attached to each pawn. Enclosed spots apply low-pass muffling, and the wall vent adds a short echo. The head-bob and door rattle read the microphone level that voice packets already carry, so they use no extra bandwidth. For Steam matchmaking and microphone checks, use separate signed-in Steam accounts with the game's audio enabled. [Epic Games Online Subsystem Steam documentation](https://dev.epicgames.com/documentation/unreal-engine/online-subsystem-steam-interface-in-unreal-engine)

### Playing as a guest

A guest's own moves show at once, and the host checks them afterwards.

- **Moving.** Every move carries the speed, roll or mantle it was made with, and repeats the last few moves the host has not confirmed. A lost packet no longer puts anybody back.
- **The slipper.** Mom's machine throws it at once and the host catches the flight up. Each bounce is sent in full, so everybody sees the same ricochets. A kid who rolled or hid up to 120 ms before the hit is safe.
- **E.** The reach shows at once. If the host says no, because somebody else was first, it is taken back.
- **Clocks.** Timers, cues, chaos and both cutscenes run from the host's clock. The intro starts when every machine has its characters, or after 2.5 seconds.

**MomsSlipper.Network.HostClientParity** plays two rounds with a host and two guests at 80 ms each way, 15 ms of jitter and 2% packet loss. A guest runs, sneaks, rolls, climbs, races for a hiding spot and picks the lock, then hunts as Mom. It fails if the host ever moves a player back, or if the machines disagree about a hiding spot, the lock, a throw, a carried kid, a clock or a cutscene shot. In PIE, `Net PktLag=80`, `Net PktLagVariance=15`, `Net PktLoss=2` and `p.NetShowCorrections 1` show the same by eye.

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

### Pre-round intro

| Shot | What happens |
| --- | --- |
| Party (0–1.7 s) | The kids bounce on the sofa, throw pillows and bricks and sneak off with a cookie jar. At 0.9 s headlights sweep in through the west window and its curtains, and everybody freezes and gasps at the window |
| Door (1.7–2.4 s) | Light under the front door, keys, and a rattling knob |
| Reveal (2.4–3.5 s) | Mom slaps the slipper into her palm, with a second seeker beside her if there is one, over the banner and the mode's objective |
| Scatter (3.5–5 s) | The door bursts open to Mom's arrival line, or her own recording of it, and the camera whips round to the kids running off. From 4.4 s it glides into each player's own view |

The kids' real bodies are spawned at the start of the `IntroCutscene` phase, hidden and unable to move (`AHouseCharacter::UpdateIntroHold`). They are let go when the server moves on to Chaos, which is also when the hide clock starts. Mom has no body until the hunt, as before, so she watches from the porch. Only her own machine shows it.

- `HouseCutscene.h` has the times of both cutscenes. Their music hits the same cuts, so rerun `Scripts/create_cutscene_audio.py` after changing one.
- `UHouseCutsceneDirector` and `AHouseCutsceneStage` are shared with the victory cutscene: the clock, the skip, the music, the doubles, the props and the clean-up. `UHouseIntroCutsceneDirector` and `AHouseIntroStage` add only the intro.
- The stage hides the house's front door and hangs its own two leaves there (`SM_FrontDoorFrame`, `SM_FrontDoorLeaf`), then puts the real one back.
- `SHouseIntroWidget` draws the banner. It follows Streamer mode: with **Hide names** on, other people are named by their outfit colour.

**MomsSlipper.Cutscene.PreRoundIntro** plays four intros with a host and guests on 60 ms connections: one to the end in Classic with a recorded Mom line, one with two seekers in Cookie Heist that the guests vote away, a FAST one that a kid and then Mom leave, and one that somebody joins in the middle. It checks that nobody can move early, that every machine lets the kids go on the same beat, and that nothing is left behind. No mode starts with two seekers yet, so the test casts the second one itself.

### Victory cutscene

Every round ends in a six-second, three-shot cutscene in the living room. It sits between the slow-motion hit and the results.

| Shot | Mom wins | Kids win |
| --- | --- | --- |
| 1 (0–1.8 s) | The playpen gate slams, and the kids rush to the bars | The gate pops open in stars, pillows and confetti, and the kids run out |
| 2 (1.8–3.8 s) | A slow pass along the rails: tantrums, sulking, tears | An arc around the sofa and coffee table while everybody dances |
| 3 (3.8–6 s) | Mom flips and catches her slipper, with the kids locked up behind her | Mom slumps with her head in her hand, then the focus pulls to the party |

The third shot stays up behind the results. Doubles stand in for the players: every kid in their own colour, and a tattletale on Mom's side. **V** still works, and a double's head moves to its player's voice. A recorded clip replaces the default line. A Cookie Heist win adds the golden jars.

**Space** skips. The host's press is enough; otherwise it takes more than half of the players.

- `UHouseVictoryCutsceneDirector`, like the intro's, follows `FHouseRound::CutsceneStartedAt`, which the server sets, so every machine shows the same moment and a late joiner goes straight to the last shot. It destroys everything as soon as the results end, however that happens.
- `AHouseVictoryStage` is the set, the cast and the camera. `GetMomView` and `GetKidsView` hold the camera moves, `PerformMomWin` and `PerformKidsWin` the acting, and `BuildMomWin` and `BuildKidsWin` the timed effects. The playpen shots follow the playpen if it moves. The sofa shots use fixed positions.
- `AHouseStageBase` is shared with the lobby's living-room show. `A_Stage_MomSlump`, `A_Stage_KidSulk` and `A_Stage_KidRattle` come from `create_emotes.py`.

**MomsSlipper.Cutscene.VictoryFlows** plays both endings with a host and two guests. It covers a power outage and an open pause menu at the end of the round, the cast and colours on every machine, a live voice, the skip vote, a player leaving mid-cutscene, and that nothing is left after **Play Again**, **Return to Lobby** or a dropped connection.

### Mom's fridge Polaroids

The game takes up to three photos of a round's best moments and hangs them beside the result, each with a caption and the name of its star. Point at one, or move to it with the arrows or the D-pad, and it straightens up and comes closer. A click, **F** or **Y** keeps it: in Steam's screenshots, or without Steam as a PNG in `Saved/Screenshots/Polaroids`.

| Moment | Caption | Score |
| --- | --- | --- |
| A bonk off a wall | Geometry Homework Paid Off | 95 |
| A bonk from 9 m or more | Sniped from Downtown! | 95 |
| The playpen bursts open in the last seconds | The Great Toddler Escape! | 90 |
| A kid is found in a hiding spot | Found Behind the Coats! | 85 |
| The playpen bursts open | The Great Toddler Escape! | 82 |
| A fart in Mom's face | Biological Warfare! | 80 |
| Mom steps on Lego | Death by Plastic Brick! | 75 |
| Mom swats a decoy | Bamboozled by a Pillow! | 75 |
| A caged kid's third hit on Mom with a toy | Pelted from the Playpen! | 70 |

- **Who decides.** The server scores the moments (`FHouseHighlightReel`): the best three stay, at least 2.5 seconds apart. `NetMulticast_CaptureHighlightMoment` then sends a few bytes saying what, who and where. No picture ever crosses the network, so everybody's photos differ a little.
- **The camera.** `UHouseHighlightCaptureSubsystem` owns one `AHousePolaroidCamera`, which sleeps except for a single `CaptureScene()` per photo. Never switch on `bCaptureEveryFrame` or `bCaptureOnMovement`. `ComputePolaroidCameraTransform` looks for a free place 2.2 to 3 m away and moves on when a wall or a closed door is in the way.
- **The light.** The photo takes the exposure of the player's own view. It goes in as `SceneColorTint`, because the engine ignores the exposure settings of a camera that keeps no earlier frames. A single frame has no bounced light, so a warm sky fill stands in for it, and in a blackout the camera flashes. `r.PSOPrecache.PrecacheAlphaColorChannel` lets the engine prepare the photo's shaders ahead of time.
- **The first photo.** On a PC that has never drawn one, the graphics driver has to build what it takes, which held the game up for 0.4 seconds mid-round. `WarmUp` takes one photo of the whole house behind the opening logos and throws it away.
- **The look.** `Scripts/create_polaroid_material.py` makes `M_Polaroid` (warm tint, vignette, grain); run it in the editor. `Scripts/create_marker_font.py` draws the handwriting, `FridgeMarker-Regular.ttf`, in plain Python.
- The photos go when the next round starts and when a player returns to the title. In the editor nothing is ever added to Steam.

**MomsSlipper.Highlights.PolaroidScoringAndCapture** plays a round with a host and two guests at 80 ms ping: which photos stay, the pause between them, a sleeping camera in every frame, a clear view from over 500 places in the house, the cards and names on every screen, saving once, and an empty fridge afterwards. Run it with `-RenderOffscreen` in place of `-nullrhi` to check the saved picture as well.

### Performance and quality presets

The first launch measures the PC and picks Low, Medium, High or Epic (`UHouseGameInstance::ApplyRecommendedVideo`); it never overrides a preset the player has chosen. The score thresholds and all preset values are in `Config/DefaultScalability.ini`. Low and Medium upscale with TAA because TSR is too slow on integrated GPUs. Props and lamps are drawn from at least as far on Low as on High, so nobody sees less furniture to hide behind.

Two scripts must run again after changing their assets:

- `create_baby_lods.py` rebuilds the baby's detail levels when the mesh changes. Do not use the editor's own **LOD reduction** on it: the mesh is modelled 0.85 units tall, and at that size the reduction throws vertices far outside the body.
- `fix_material_usage.py` sets the instancing, static lighting and Nanite flags after adding materials. Without them a packaged game draws those surfaces plain grey.

```powershell
UnrealEditor-Cmd.exe MomsSlipper.uproject -EnablePlugins=GeometryScripting -run=pythonscript -script=Scripts/create_baby_lods.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/fix_material_usage.py -AllowCommandletRendering
```

**MomsSlipper.Performance.MeshesMaterialsAndPresets** checks the results. Props built from basic shapes use `AddPart`, which batches shapes that share a parent, mesh and colour; use `AddLoosePart` only for pieces that move or hide on their own.

### Credits

**Settings > Credits**, also in the pause menu's Settings, shows the attributions the licences ask for: the CC BY 4.0 fart recordings, the CC0 authors, the fonts and the Unreal Engine notice. The text is in `SHouseSettingsPanel::BuildCredits`. Keep it in step with [CREDITS_AND_LICENSES.md](CREDITS_AND_LICENSES.md); the fart recordings may not ship without their line.

### House mischief

`Scripts/place_mischief.py` places the six appliances and the markers that each round's buckets and toys are drawn from. It deletes and rebuilds the actors tagged `Mischief`, so change positions in the script. Run it after `build_yard_and_basement.py`, `create_comedy_audio.py` and `create_emotes.py`:

```
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/place_mischief.py -AllowCommandletRendering
```

Timings and ranges are in `HouseMischiefTuning` in `HouseTypes.h`; the actors are in `HouseMischief.cpp`.

### Slapstick

Snacks, decoys and the sugar effects are in `HouseSlapstick.cpp`; the tumble is in `HouseHider.cpp` (`StartTumble`, `UpdateTumble`, `SettleTumble`). All numbers are in `HouseSlapstickTuning` in `HouseTypes.h`. The `SnackStash` and `DecoyPlushie` markers come from `Scripts/place_mischief.py`.

The server runs the tumble and every other machine's ragdoll follows it. The server then picks the resting place: somewhere a kid has room to stand, which can be reached through open air from where the body stopped. That rule is what keeps kids out of walls and out of the hollow space under the stairs.

### Bank shots, bonks and nearness

The numbers are in `HouseFeel.h`, `HouseBankShotTuning` and `HouseSensesTuning`.

- **Aiming.** Holding aim narrows Mom's view by 6° and draws dashes to where the slipper will go, over up to two bounces (`HouseBankShot.cpp`). A gold ring marks a wall she would bank off, a cream one where the throw ends. Only her own machine draws it. The path is worked out with the slipper's own speed, gravity and bounce, so change those in the slipper and the dashes follow. In a toy hunt every toy ends the line, whether a kid is inside or not.
- **A hit.** For 0.045 seconds the slipper and that one kid run at 8% speed through `CustomTimeDilation`, timed on the real clock (`FHouseHitStop`). Never use `SetGlobalTimeDilation` here: it would slow the game for everybody. The kid gets stars round their head (`GetBabyHead`, not the hidden adult skeleton's), dust and a push of the camera in the direction of the hit; Mom gets a tick on her crosshair and a pop, with a chime on top if it came off a wall first.
- **Movement.** Bodies lean into turns by up to 5.5° and forwards during a sugar rush. `AHouseCharacter::Squash` flattens and stretches the mesh for 0.12 seconds without changing its volume, and leaves it at its exact usual scale.
- **Mom is close.** A free kid with Mom within 7.5 m sees dark, warm edges and hears a heartbeat, both weaker with a wall between them. Nobody else gets either (`FHouseTension` in `HouseSenses.cpp`).
- **Visual sound cues** (Settings, Gameplay; off by default) draw a faint arc around the middle of the screen towards Mom's steps, a sneeze, crying, a running appliance or the lullaby lock. Whatever plays the sound calls `FHouseSoundCues::Report` with the same volume and attenuation, and the cue is dropped if the sound could not be heard from there. Kids' steps are never shown.

### Opening logos

The game opens on black with the studio's logo and Unreal's side by side, then fades to the home screen after about three seconds. Any key or click cuts it short once the house has loaded. `FHouseLogoScreen` shows the same picture twice: on the engine's loading screen while the first map loads, and over the home screen until that runs smoothly. It never shows in the editor or on a server.

- `Content/Slate/Logos/Studio.png` holds the 20 pictures of the studio's animation, 5 by 4, as white with opacity. It stops on the last one. To replace it, keep the grid or change the numbers at the top of `HouseLogoScreen.cpp`.
- `Content/Slate/Logos/UnrealEngine.svg` is Epic's own file, unchanged. A public release with it needs Epic's approval first: see [Docs/RELEASE_READINESS.md](Docs/RELEASE_READINESS.md).

### Gameplay HUD

Everything drawn over a round is Slate; nothing uses the engine's canvas. `SHouseGameplayHUD` (`HouseGameplayHud.cpp`) hides itself on the home screen, in the lobby and on the victory screen. Once a frame it reads `FHouseHudView` (`HouseHudView.cpp`), a plain snapshot of the replicated state, and hands it to its zones:

| Zone | Shows |
| --- | --- |
| `SHouseMatchClock` | One pill, at most 180 units wide: the time left (amber from 0:45, red with a heartbeat from 0:10) and a dot per kid (free, bonked, carried or caged) |
| `SHouseModeScore` | The mode's score and the running chaos event, only while **Tab** is held |
| `SHouseStatusPills`, `SHouseCapturedPill` | Whatever temporary thing is happening to you, in at most two words |
| `SHouseEventPill` | A kid caught, a jailbreak, stolen cookies, a new tattletale, a chaos event, Bedtime Overdrive. One at a time, at most four words, gone after 2.2 seconds. The more important one goes first |
| `SHouseTeamIndicators` (`HouseTeamIndicators.cpp`) | Arrows and names over your own team |
| `SHouseVoiceChips` | Your own microphone, and everybody's for a waiting player. In a round, friends' voices show on their names |
| `SHouseSignalChip` | A guest hasn't heard from the host for two seconds |
| `SHouseBriefCard` | The blackout and Mom's orders |
| `SHouseDock` | One capsule at the bottom, at most 360 units wide, in the playpen (toss a toy, watch teammates) and while looking through somebody else's eyes (whose, next, previous, return). Gone in cutscenes, menus and at large |
| `SHouseMonitorScreen` | Mom's baby monitor, bottom right, 28% of the safe frame wide, only while she holds it up |
| `SHouseReticle`, `SHouseSoundCueRing`, `SHouseWorldMarkers`, `SHouseScreenFx` (`HouseHudOverlay.cpp`) | Mom's aim, visual sound cues, marks pinned to places, and the stink, Lego, "Mom is close" and "rescue" effects |

Colours, fonts, icons and the painter are in `HouseHudPaint.h`; icons are SVGs in `Content/Slate/Hud`. To announce something, the server calls `HouseNews::Post` with a kind and the players involved, and `HouseNews::Describe` words it on each machine.

`SHouseControlsHudWidget` draws the keys. The strip along the bottom is on screen for the whole round, for kids, Mom and in the tutorial, and dims a key while it cannot be used. Whatever **E** would do is one pill on the thing itself. Everything else should show while the player can act on it and then fade with `HouseHud::Fade`. A zone with nothing to show says so in `IsResting` and is collapsed, so it costs nothing.

Who may be marked is decided in one place, `ShouldShowTeammateTooltip(Viewer, Target)`, every frame on each machine: same role, and not yourself. The layer also needs both bodies to match their role, so nothing shows in the moment a tattletale changes sides. **MomsSlipper.HUD.TeamTooltipVisibility** checks the rule in every mode, then plays a round with Mom hosting and one with Mom as a guest and looks at every screen on every frame.

### House Boot Camp and How to play

**HOW TO PLAY > Play tutorial** on the home screen opens `L_House` with `AHouseTutorialMode`, a standalone game mode with no clock, score, chaos events or ending. Its `UHouseTutorialDirector` sets up eight lessons, five as a kid and three as Mom, with practice dummies that use the real pawns and the real rules. **Tab** skips a lesson, and **Esc** pauses the tutorial and opens the pause menu, which has **RESTART TUTORIAL** and **EXIT TUTORIAL**. Leaving or finishing destroys the dummies and reloads the home screen. Positions in the living room are at the top of `HouseTutorial.cpp`; check them after moving furniture there. Finishing sets `bTutorialCompleted` in GameUserSettings.ini, which hides the **NEW HERE?** badge.

In the editor the home screen is always a lobby, so open **How to play** there and press **Play the 2-minute tutorial** (Play Standalone, one player). In the editor **Esc** also stops Play In Editor unless you rebind that shortcut.

**How to play** has four cards and opens from the home screen, a lobby and **Settings**. The cards are in `HouseGuideWidget.cpp`; mode names and summaries come from `HouseMatchRules.cpp`.

**MomsSlipper.Tutorial.Flow** plays every lesson with key presses, replays it with **Tab** only, pauses with **Esc** and leaves early through **EXIT TUTORIAL**, then opens a listen-server lobby and starts a normal round in the same session. **MomsSlipper.Tutorial.GuideInLobby** opens the cards on a host and two clients and starts the round over them.

### Pause menu and settings

**Esc** (or **Start** on a gamepad) during a round, while spectating or in the tutorial opens `SHousePauseMenuWidget` (`HousePauseMenu.cpp`). The home screen, lobby and victory screen never open it. Each press of **Esc** does one thing, in this order:

1. Closes a confirmation.
2. Leaves a drawer for the menu, discarding video changes you didn't apply.
3. Resumes the game.
4. With a Lullaby Lock open and no menu up, backs away from the lock instead. The next press opens the menu.

The binding is on `AHouseController` (`MenuKey`), so it runs before any pawn's own keys, and also while the tutorial is paused.

A match keeps running while the menu is open: the house is blurred and a **MATCH LIVE** badge is shown. Opening the menu lets go of every held key, stops push-to-talk, cancels a slipper charge, and ignores move and look input until you resume. The menu closes by itself if you are bonked, picked up or caged, if your body changes, or if the round ends. Closing it gives the mouse back to the game, and so does coming back from Alt+Tab or the Steam overlay. Only House Boot Camp is really paused, with `SetGamePaused`.

The menu is a rail of at most five entries on the left. Each opens one pane beside it, and only one is open at a time:

- **RESUME**.
- **SETTINGS**.
- **ROSTER** (matches only). Each player's kid colour or Mom badge, a name that turns green while they talk, and **•••**, described under [Keeping the house friendly](#keeping-the-house-friendly). **Invite** and **Copy code** are below: in Streamer mode the real code is still copied. Mutes last for the session.
- **HOW TO PLAY**.
- **LEAVE** (matches only). **Everyone to lobby** (host) ends the round for everybody and keeps the Steam lobby open. **Leave match**, or **Close the house** for the host, goes home and wipes recorded clips from memory. **Quit to desktop** quits, and **Stay** goes back.
- The tutorial has **RESTART** and **EXIT TUTORIAL** instead of **ROSTER** and **LEAVE**.

**SETTINGS** is the same `SHouseSettingsPanel` as on the home screen and in the lobby, so there is one copy of every setting:

- **Gameplay**: mouse sensitivity (0.1–3.0×), Invert Y, field of view (80–105°, default 90), teammate indicators (FULL, MINIMAL, OFF), visual sound cues, Streamer mode and hidden names. They take effect immediately. A sugar rush or burst of speed still widens the view for a moment, on top of your setting.
- **Sound**: as before.
- **Video**: **UI Scale** (85–125%) and **Safe area margin** (0–10%) work at once. The rest needs **Apply video**.
- **Controls**: every key, and the controller. See the next section.
- **Credits**.

All of it is saved to GameUserSettings.ini. The How to Play pane is `SHouseGuideDrawer`.

**MomsSlipper.ListenServer.PauseMenu** plays a host and two clients and checks that:

- Esc mid-run stops the kid without pausing the match, and Esc again resumes.
- Esc on the Lullaby Lock cancels the lock first.
- A bonk, and then bedtime, close the menu cleanly.
- Mutes and settings work.
- The host can call the party back to the lobby mid-round.

### Menu and HUD style, and every screen size

- **One style.** `FHouseUIStyle` (`HouseUIStyle.h`) holds the palette, three kinds of type (display, action, meta) and the Polaroids' handwriting, the dark glass with its warm hairline, the spacing and the fade times. `HouseMenuKit.cpp` builds buttons, rails, panes and rows from it. Take sizes and colours from there and not from numbers of your own.
- **Few words.** A menu is a rail of at most five entries with one pane beside it. A label has at most five words, and an explanation goes in a tooltip or in How to Play. The home screen may show 14 words, a lobby of six 30 and the result 28, names and all. The test fails above that.
- **Size.** `UHouseUiScaleRule` gives the engine Min(width / 1920, height / 1080), between 0.78 and 2.0. The player's **UI Scale** multiplies it. `FHouseUIStyle::SmallestText` is the smallest font allowed: 12 pixels or more at 720p, even at 85%.
- **Place.** Wrap anything that must stay readable in `SHouseSafeZoneContainer`, for the whole safe frame, the rail or the pane. The frame leaves out the **Safe area margin** and, on ultrawide screens, whatever is wider than 1.85:1. Scrims, vignettes and cinema bars stay outside it and fill the screen.
- **Marks on the world.** Names, arrows and prompts go through `FHouseHudLens`, which turns a place into a share of the screen and then into the widget's own units. Never hand the pixels of `ProjectWorldLocationToScreen` to a widget: the engine has already scaled those units, and the mark drifts off on every screen but 1080p.
- **Slate arguments need a default.** `SLATE_BEGIN_ARGS(SThing) : _Delay(0.f) {}`: a number without one starts as whatever was in memory.

**MomsSlipper.UI.ResponsiveScaleAndSafeFrame** draws every menu, pane and HUD zone with six players and 32-letter names at 1280x720, 1280x800, 1920x1080, 2560x1440, 3840x2160, 3440x1440 and 5120x1440, at 85% and 125% and with a 10% margin. It fails on text that is cut off, overlaps, is too small, cannot be seen or leaves the frame, on too many words, and on a friend's mark more than 1.5 pixels off their head.

### Playpen toys and the teammate camera

`AHousePlaypenToyProjectile` (`HousePlaypenToy.cpp`) is one of six toys that `AHouseCage::TossToy` hands out in turn; the seventh toss takes the oldest. The server sends only where and when a toy set off or last bounced (`FHouseToyCourse`), and every machine works out the same flight from that. The thrower's machine shows a toy of its own until the server's arrives. The numbers are in `HousePlaypenToyTuning` (`HouseTypes.h`): 1,150 cm/s, bounciness 0.65, three bounces, 1.2 seconds between tosses times the house rule for cooldowns, never less than 0.75. **A toy has no collision at all.** It feels its own way with a sweep that only sees `ECC_WorldStatic` and a distance check to Mom's capsule. Never give it a body: kids would climb out on a pile of ducks.

`UHouseSpectatorCamComponent` (`HouseSpectatorCam.cpp`) on `AHouseController` is the only camera that shows another player. `GetValidSpectateTargetsForPlayer` is the one place that decides who may be watched: for a captive only kids at large, never Mom or a tattletale; for somebody waiting for the next round everyone. While it is on, the kid's own keys are off. `ReturnToBody` ends it, and `AHouseHider::ApplyDetention` calls that on the machine of the kid it concerns.

### Mom's detective kit

| Part | Where |
| --- | --- |
| Cams | `AHouseNannyCam`. `FindMount` decides where one holds, for the prompt, the server and the AI alike. `Hear`, `Smell` and `Watch` are its senses |
| Monitor | `UHouseNannyMonitor` on `AHouseSeeker`, on the player's own machine only |
| Spills and prints | `AHouseSpill` and `UHouseFootprints` (`HouseFootprints.cpp`). `AHouseHider::LandFoot` stamps a print with every step while `FHouseSoles` says the feet are dirty |
| Switches | `AHouseLightSwitch` (`HouseRoomLights.cpp`). `AHouseGameState::RoomLightMask` has a bit per room, and `ApplyRoomLights` hands it to `UHouseChaosEventComponent::ApplyLamps`, which also dims the house in an outage. Glowing shades and bulbs follow through `RoomsOff` in `MPC_House` |
| Latches | `AHouseLatchDoor` |
| Numbers | `HouseNannyCamTuning`, `HouseMonitorTuning`, `HouseFootprintTuning`, `HouseSwitchTuning` and `HouseLatchTuning` in `HouseTypes.h` |

Everything on a wall derives from `AHouseFixture`, and takes **E** only from a player who looks at it.

- **An alert goes to seekers only**, through `AHouseSeeker::ClientCamAlert`. Never replicate it: a kid's machine must not know that a cam went off.
- **The monitor costs nothing when it is down.** One 512x384 picture, taken with `CaptureScene` from a 20 Hz timer that only runs while the monitor is up. `bCaptureEveryFrame` and `bCaptureOnMovement` stay off. The lens skips all lighting; `M_NannyNightVision` shades the picture from depth and normals.
- **Prints never allocate.** 48 decals are made once and used in a ring.
- **Lamps belong to the room they hang in** (`HouseRooms::GetSpaces`). A light that no switch may turn off, such as daylight or the TV, has the tag `AlwaysLit`.

`Scripts/create_detective_materials.py` makes the materials. `Scripts/place_detective_kit.py` places switches, latch doors and spills. It deletes and rebuilds the actors tagged `DetectiveKit`; run it after `enclose_house.py`:

```
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/place_detective_kit.py -AllowCommandletRendering
```

### Keys, controllers and badges

`FHouseBindings` (`HouseBindings.cpp`) is the one table of what every key does. Each action has a main key, a second one, and a fixed controller button. The game's input, the badges and the Controls page all read from it, so a new action needs one line there. Changes are saved to `[/Script/MomsSlipper.KeyBindings]` in GameUserSettings.ini and work at once, also in the middle of a round.

**Settings > Controls** lists the actions for everybody, for kids, for Mom and for the playpen. Click a key and press the new one. **Esc** cancels, **Backspace** empties the second slot. Kids and Mom may use the same key. When a player would have two actions on one key, the keys trade places and both rows flash amber. A second slot can't take another action's only key.

The keys that change whom you watch are not in the list: they are the ones you step left and right with, and the mouse buttons as long as nothing else that works everywhere needs them. A new action finds a spare key by itself in an older settings file.

The keys for a sneeze (**F**, **G**, **H**) and the Lullaby Lock (**1**, **2**, **3**) are not in the list either. They move to a free key when you put something else on them, and their badges show where they went.

| Controller | Kid | Mom |
| --- | --- | --- |
| Left stick, right stick | Move, look | Move, look |
| A | Jump or mantle | Jump |
| B | Dodge roll, hold to crouch | |
| X | Interact, hide, grab | Interact, pick up, deposit |
| Y | Faint | |
| RT | Cry while carried | Throw the slipper |
| LT | Yeet a prop | Aim (hold) |
| LB | Fart | Nanny cam, or the next one on the monitor |
| RB | Push to talk | Push to talk |
| L3, R3 | Spill Lego, crouch | |
| D-pad up, right, down, left | Laugh, flop, dance, spin | The same. Hold up for the monitor, and tap it to put the monitor away |
| View, Menu | Show all keys, pause | The same |

While hiding, a sneeze is held in with D-pad left, up or right. At the Lullaby Lock, **X**, **Y** and **B** are Moon, Star and Cloud. In the playpen, **RT** tosses a toy, **Y** watches a teammate, and **LB** and a tap on **RB** change to another; holding **RB** still talks. The sticks have their own sensitivity for each direction and a deadzone (0.12 by default).

While Mom charges a slipper with a controller, the view slows down over a kid in plain sight and leans slightly towards them (`HouseAimAssist.h`). It never does so for kids who are hidden or disguised, never moves by itself, and a mouse gets none of it.

`FHouseInputDevice` remembers which device was used last. A button or key switches at once. A stick has to pass 40% and the mouse has to travel 14 pixels, each only after the other device has been quiet for half a second. Show a key only with `SKeycapBadge`, giving it an `EHouseAction`, or with `HouseKeys::Name` inside a sentence.

In every menu the D-pad, left stick and arrow keys move to the nearest button, left and right step a slider or a value, **A** selects and **B** goes back. **LB** and **RB** turn the pages of the settings.

**MomsSlipper.Input.RemapAndGlyphSync** checks the table, the file, conflicts, the badges and the device switch. It then plays a round in which a guest changes keys in the pause menu, runs with **Z**, hides with **F** and goes on with a controller.

### Voices and custom clips

`UHouseVoiceComponent` gives every character one mouth: an audio component on the head bone that plays one line at a time. `DA_HouseVoices` holds the default sounds, priority, volume and reach for each `EHouseVoiceEvent`. A High line interrupts anything; Medium and Low wait their turn, and are dropped or cut short while the player holds **V**.

`UHouseVoiceClips` belongs to the lobby's world and does the recording and the sharing. The microphone is open only between **REC** and **STOP**, never together with **V**, and a microphone that stops sending for a second ends the recording with a message. A recording is cut to five seconds, trimmed, levelled, limited to -2 dB and packed as 16 kHz mono IMA ADPCM, 40 KB at most. It then goes through the player controller's reliable channel in 8 KB pieces, four a second in the lobby and slower during a round. The server files each clip under the player who sent it, refuses anything longer than five seconds, limits how often a player can upload, and passes clips on to everybody, latecomers included. Every machine measures the loudness again after unpacking, so an altered client cannot send a louder clip. Buffers are zeroed before they are freed.

**MomsSlipper.Voice.FiveSecondCapAndWipe** checks the cap on the recorder, the codec, the packet and the server, the limiter, priorities, mute and filter, and that closing the lobby leaves zero bytes in memory and no files in `Saved`. **MomsSlipper.ListenServer.VoiceClips** shares eight clips between a host and two laggy clients, hears them in a round, adds a latecomer, and checks that a leaving player's clips are gone from every machine. **MomsSlipper.Voice.ResampleAndSilence** feeds in every common microphone rate from 8 to 192 kHz in mono, stereo and 6 channels, plus silence, NaN and infinity. **MomsSlipper.Voice.RepeatedPlayback** plays one clip again and again across garbage collections. **MomsSlipper.Voice.ThreePlayerStress** takes about two minutes: rapid re-recording, over a minute of the same clips in one round, Play Again, a player dropping out, and leaving the lobby with zero bytes left. All of them use made-up speech and never open a microphone, so check recording, unplugging a headset and the Windows microphone permission with a real one.

### House Chaos

`UHouseChaosEventComponent` (`HouseChaosEvents.cpp`) lives on the game state. The server picks and times the event and replicates one small state. Each machine works out its own lights, flashlight, glow, music and notice from that state every frame, so they all reset however the Hunt ends. Light that bounces off the walls would trail seconds behind the lamps, so Lumen updates it faster for three seconds after they change. Timings are in `HouseChaosTuning` in `HouseTypes.h`. The Lego, candy and phone markers, and the `M_HouseGlow` material, come from `Scripts/place_mischief.py`.

To try an event, open the console as the host during the Hunt and type `House.Chaos 1` (power outage), `2` (Lego), `3` (candy) or `4` (phone). The command is not in Shipping builds.

### Game modes

The host picks Classic, Cookie Heist, Tattletale, Toy Prop Hunt or Midnight Snack Run in the lobby. Each mode is a set of rules in `HouseMatchRules.cpp`; its numbers are in `HouseHeistTuning`, `HouseTattletaleTuning`, `HouseDisguiseTuning` and `HouseBedtimeTuning` in `HouseTypes.h`. In Cookie Heist a small cookie marks every full jar on everybody's screen, Mom's too, with a countdown while the jar is still hot. **MomsSlipper.ListenServer.GameModes** plays the first four in turn, through the lobby each time.

#### Midnight Snack Run

It is 2:00 AM, the bedrooms and hallways are dark, and every kid starts tucked into a bed upstairs. The kids have to eat two midnight snacks each, together, and then all be back in bed. Mom has dozed off on the couch and wakes up to a noise in the kitchen.

- **Snacks.** Five at a time wait on the counters, the table and behind the doors of the fridge, the freezer and the pantry. **E** takes one, and a door swings open with a creak and a beam of light. Hold the **left mouse button** for 2.2 seconds to eat it, on the spot or somewhere safer. Every bite counts for the team, fills the tummy and makes the kid a little faster for a moment.
- **Hunger.** A tummy lasts 38 seconds. The kid's own screen warns them 8 seconds ahead with a gurgle and a pulsing cookie. After that it rumbles every 7 seconds, loud enough to hear 12 metres away, until they eat something.
- **Pretending to sleep.** **E** beside a free bed dives in, **Space** or **E** leaps out. A kid in bed stays in plain sight, and four things give them away for a while: chocolate on the face (6 seconds, or wipe it off with **R**), panting after a run (3.5 seconds; walk crouched to avoid it), a foot in a striped sock sticking out if Mom was within 6 metres (2.5 seconds), and a snack still in their hands. So does a tummy that rumbled in the last 4 seconds. The game never spells any of this out.
- **Checking a bed.** Mom presses **E** beside it. If anything gives the kid away, the covers fly, they are bonked and the moment goes on the fridge. If not, she whispers "Aww... fast asleep", tiptoes for 2.2 seconds at 0.45 of her speed, and has to leave that bed alone for 5 seconds.
- **The end.** Once enough is eaten, the pill beside the clock says **BACK TO BED!** and the kids win as soon as every kid who is not in the playpen is in bed. At 6:00 AM they also win with half the snacks eaten. Mom wins with every kid in the playpen, or at sunrise if too little is gone.

`AHouseBed` is a hiding spot that is only open in this mode. `UHouseTummyComponent` on every kid knows about hunger, the snack in their hands and what gives them away. `UHouseMidnightSnackRules` puts out the snacks and judges the round. A kid's hunger is replicated to that kid only, and nothing tells Mom's machine about it before it rumbles.

`Scripts/create_bedtime_meshes.py` makes the quilt and the sleeping bag. `Scripts/place_midnight_snack.py` places the seven beds, the larders and the snack points. It deletes and rebuilds the actors tagged `Bedtime`, and needs the full editor:

```
UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/place_midnight_snack.py -nullrhi
```

**MomsSlipper.Modes.MidnightSnackBluffAndWin** plays a round with a host as Mom and two guests at 60 ms: every kid in a bed of their own upstairs, no bed that Mom cannot walk up to, a snack taken and eaten with the real keys, wiping, each of the five things that give a kid away, both outcomes of a check, hunger on nobody else's screen, the last dash and the win. Then it plays Classic, to see that the beds are only furniture there.

### Bots

The host fills the house with bots in the lobby. The mode button opens **MATCH**, with **Bots** (up to six players in all), **Bot skill** (**CHILL**, **ROWDY** or **MENACE**) and **Mom** (who gets to be her). **••• > Remove** sends one bot home. When a person joins a full house, a bot leaves. Bots stay through **Play Again** and go home when the party returns to the lobby, or when the last person leaves.

A bot is an `AHouseAIController` with a player state of its own, on the server only. It counts, wins and loses like anybody else. It moves with the same input as a player and calls the same server functions as a player's keys, with the same range, cooldown and line-of-sight checks.

- `HouseAIController.cpp` walks: goals, paths, shortcuts, turning, and getting free after 1.5 seconds without 15 cm of progress.
- `HouseKidBrain.cpp` plays kids. `HouseMomBrain.cpp` plays Mom and the tattletales. Both decide ten times a second, each bot at its own moment, and go only by what they can see or hear.
- `HouseBots.cpp` has the names, the numbers behind each skill and `HouseBots::MakeNoise`. Call that when something new makes a noise a bot should hear.

`L_House` has one navmesh for bodies the size of a kid and one for Mom, plus links for climbing over furniture, the laundry chute and the trampoline, which only kids take. **After any change to the map, bake them again** as the last step, with the editor closed:

```powershell
& "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\MomsSlipper.uproject" -ExecutePythonScript="$PWD\Scripts\build_navigation.py" -unattended -nosplash -nullrhi
```

The log lists every place a body of either size cannot reach.

**MomsSlipper.AI.BotLifecycleAndRound** fills and empties the lobby, then plays one round against an AI Mom and one with a human Mom and five AI kids. **MomsSlipper.AI.EveryModeAndSkill** plays all five modes. If no bot robs a jar, dresses up or goes to bed after a snack in the mode that is about it, that round is played again, twice at most. **MomsSlipper.AI.ShortcutsAndDecoy** sends a bot down the laundry chute and up both trampoline landings, then checks that Mom falls for a decoy. **MomsSlipper.AI.MomChecksABed** puts her at the door of a dark bedroom where a kid sleeps with a cake in their arms, and wants the light on before she lifts the covers. **MomsSlipper.AI.CoopUnderLag** plays two friends on a 60 ms connection against an AI Mom. To follow what bots are up to, run with `-LogCmds="LogTemp Verbose"`.

### Second floor

`Scripts/build_second_floor.py` builds the upstairs over the north wing. It deletes and rebuilds the actors tagged `SecondFloor`. It also replaces the ground hallway's west wall with one that has a door into the stair hall. Rerun it after any of the earlier map scripts. The map scripts run in this order: `generate_house.py`, `expand_house_map.py`, `upgrade_house_furniture.py`, `refine_house_presentation.py`, `build_second_floor.py`, `dress_imported_assets.py`, `build_yard_and_basement.py`, `place_mischief.py`, `enclose_house.py`, `upgrade_house_art.py`, `settle_house.py`, `optimize_house_performance.py`, `solidify_props.py`, `build_navigation.py`. Run it headless; material compilation needs `-AllowCommandletRendering`:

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

### Backyard, garage and basement

`Scripts/create_yard_meshes.py` models the van, trees, hedges, pool and other yard and basement pieces into `/Game/House/Yard`. `Scripts/build_yard_and_basement.py` then builds the zones. It deletes and rebuilds the actors tagged `YardAndBasement`, and reopens the kitchen's and hallway's east walls with doors. Rerun it after any earlier map script, then run `place_mischief.py`:

```
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/build_yard_and_basement.py -AllowCommandletRendering
```

| Area | Ways in and out | Hiding spots |
| --- | --- | --- |
| Backyard and patio | Kitchen sliding door, garage side door, bulkhead steps to the basement, trampoline up to the balcony or the treehouse | Garden hedge, Rustling bush, Round topiary, Doghouse |
| Treehouse | Trampoline, ramp from the lawn | Treehouse hideout |
| Balcony | Upstairs gallery, trampoline; a gap in the rail drops back onto the trampoline | — |
| Garage | Hallway door, side door to the patio, creaky stairs | Minivan trunk, Moving boxes |
| Basement | Creaky stairs, bulkhead steps, and the laundry chute from the upstairs bathroom (kids only). A low hole between the two rooms is also kid-sized | Laundry basket, Under the creaky stairs, Forgotten boxes |

- The **trampoline**, **laundry chute** and **breaker box** are in `HouseContraptions.cpp`, with numbers in `HouseYardTuning` in `HouseTypes.h`. Steering toward the balcony or the treehouse in the air carries a kid or Mom there. The breaker box only shows a power outage; nobody can switch it.
- The bushes are ordinary hiding spots with `bLeafy` set. They shake when the kid inside sneezes, or moves.
- `HouseMoodVolume` gives the yard, garage and basement their own exposure and colour. The values are in `tune_zone_moods` in `refine_house_presentation.py`.
- The yard is lit by the sun that was already there. The new bulbs cast no shadows, and the script stops with an error if one does.

**MomsSlipper.ListenServer.YardAndBasement** plays the zones with a host and two laggy clients: fence, solid furniture, footsteps, every new spot's exit, trampoline, chute, bush, breaker box, the basement loop, and Mom's walk to the playpen from the yard, garage and both basement rooms against the 20-second knockdown.

**MomsSlipper.Mischief.TrapsAppliancesAndToys** checks the rules above: reach, one bucket at a time, the hop's slowdown, fumble and mercy time, Lego running out, appliance run time and cooldown, and toys squeaking once per step. **MomsSlipper.ListenServer.Round** repeats the pickup, spill, hop, TV and toy with two remote clients, and checks that every bucket and toy marker in `L_House` has clear floor and that a kid and Mom can both reach every appliance.

**MomsSlipper.Slapstick.SugarDecoysAndTumbles** checks the rush and crash speeds and lengths, decoys on the floor and in a spot, popped by a check and by the slipper, and tumbles on flat floor, down stairs and on blocked hollow stairs. **MomsSlipper.ListenServer.Round** repeats all of it with two remote clients, bonks a kid at six places in `L_House`, four of them on the stairs, checks that a teammate still hears their voice, and has Mom pick them up with **E** each time.

**MomsSlipper.Chaos.EventsAndOverdrive** checks when events are scheduled, that four rounds show all four, every effect and duration, the Overdrive rules, the host's toggle, and that lights, speeds and glows return to their exact values. **MomsSlipper.ListenServer.Round** runs each event and Overdrive with two remote clients, then starts a second round with a remote Mom and abandons it in the middle of a blackout.

**MomsSlipper.Social.VoiceEmotesAndStreamerMode** checks the head-bob on both rigs, the baby voice pitch, hiding-spot muffling and rattle, every emote with its cancel and spam rules, and the Streamer Mode masks. Automation has no microphone, so it feeds in a voice level; check real speech with two Steam accounts. **MomsSlipper.Lobby.SlateNavigation** also checks that the masked code still copies the real one, and uses the Windows clipboard briefly to do so. **MomsSlipper.ListenServer.Round** plays the emotes across a host and two clients.

**MomsSlipper.Playpen.ToysAndSpectatorCam** plays two rounds at 60 ms, with a guest and then the host in the playpen: a toy on the thrower's own screen at once, the hit on every machine, Mom's speed and camera untouched, no toy that feet or cameras can find, six toys at most, the server's cooldown, whom a captive may watch in every mode and after a friend changes sides, a hiding friend seen from outside, and the view back on the kid's own body in the first frame after the release.

**MomsSlipper.Detective.NannyCamFootprintsAndSwitches** plays two rounds at 60 ms, with a guest and then the host as Mom: two cams at most, no alert for a sneaking kid, one alert per cam for a running one and only on Mom's machine, the sticker, the fart, the monitor's frame rate and its flags, no picture at all while it is down, tracks on every machine, 200 prints in 48 decals, the rug, lamps by room before, during and after an outage, the latch with a short and a long hold, and a tidy house in the next round. It also checks that every switch is on a wall within reach and works a lamp.

**MomsSlipper.Playpen.Authority** checks the baby visuals, knockdown and recovery, carry and deposit, the carried baby's camera and visibility collision, a steady camera boom orbiting Mom while she carries, click-to-cry bursts, tears and their cooldown, the carried and on-foot fart with Mom's stink stagger, slipper fumble, immunity and the server cooldown, and correct and incorrect Lullaby Lock answers in a temporary editor test world. **MomsSlipper.ListenServer.Round** exercises a shortened round with a host and two remote PIE clients, including the 20-second recovery, detention replication, rescue, and score changes. It also walks Mom from the master suite down both flights to the playpen (under 16 seconds) and walks a kid up the stairs and around the upstairs loop. Find both in **Session Frontend > Automation**. [Epic Games automation test documentation](https://dev.epicgames.com/documentation/unreal-engine/run-automation-tests-in-unreal-engine)

### Walls, ceilings and roof

`Scripts/enclose_house.py` closes the house: outer walls on every side, wall above every doorway, ceilings, boards around the stairwell, a roof with eaves, the front porch, and a small front yard and side garden to look out at. It deletes and rebuilds the actors tagged `HouseEnclosure` and `HouseLid`. `generate_house.py` and `refine_house_presentation.py` call it themselves, so running them again cannot open the house. After any other script that builds rooms, run it yourself, then `upgrade_house_art.py`, `furnish_rooms.py` and the four finishing scripts below:

```powershell
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/enclose_house.py -AllowCommandletRendering
```

- **`HouseLid`** is everything in the way of the overview that Mom gets before the round: the roof, the ceilings and the upper walls. `AHouseController` hides it while that camera is on. The lights stay on.
- **Heights:** ceilings are 650 cm above the floor, which is 3.4 m at life size. The living room and kitchen are one room of two storeys, 1,350 cm high, because the gallery overlooks them.
- **Joints:** a wall that only touches a ceiling, floor or other wall is pushed 10 cm into it, so no light gets through a crack.
- **Ceiling lights** are models with a glowing shade, tagged `CeilingLight`. None casts a shadow. Real lights in every room do the lighting. In a power cut the shades and the sky go dark with the lamps, through the `Power` value of `MPC_House`. The shades are left out of what Lumen records of each surface, because it records that only once and would keep lighting the room.

**MomsSlipper.Map.CeilingAndEnclosureAudit** looks straight up on a 50 cm grid through every room, looks in through the front door from the porch, and looks out of every room in 1,500 directions from ten places. It also checks that walls and ceilings reach into each other, that every doorway has wall above it, that Mom's camera has room under every ceiling, that every room has a ceiling light, and that the overview still sees inside.

### Windows, evening light and the neighbourhood

It is half past five and Mom has just pulled in. Four scripts make that evening, and all of it is rebuilt with the house:

| What | Where |
| --- | --- |
| Openings, casings, sills, bars, panes, rods, curtains and blinds | `build_windows` and `build_curtains` in `Scripts/enclose_house.py`; upstairs in `Scripts/build_second_floor.py` |
| Sun, sky light, air and haze | `stage_dusk` in `Scripts/refine_house_presentation.py` |
| Streets, 18 neighbour houses, lamps, fences, hedges, woods, hills and the sky dome | `Scripts/build_neighbourhood.py`, which `enclose_house.py` calls |
| Glass, curtain fabric, sky and neighbour materials | `Scripts/house_materials.py` |

Before the first map script, run `create_house_meshes.py`, `create_yard_meshes.py`, `create_room_meshes.py` and `create_sky_texture.py` once. The last one paints the clouds. They lie around the sun, so after turning `SUN` in `refine_house_presentation.py`, change the angle there too and run it again.

- **Panes** are one thin box each with the actor tag `WindowGlass`. They block everybody, cast no shadow and stay out of the bounced light. The slipper knows the tag and rings when it hits one (`EHouseSlipperHit::Glass`). Never put a second pane behind the first: two see-through layers cost twice and flicker.
- **Curtains** have the tag `Curtain`, no collision and no shadow. Light shines through them from behind. Curtains to hide behind are hiding spots and have nothing to do with these.
- **The sky light** is a fixed cubemap and is never captured again. The clouds are part of the dome's texture on every preset, so there are no volumetric clouds to switch off.
- **The neighbourhood** has the tag `HouseVista`. It is drawn in batches, has no collision and casts no shadows. Its windows and street lamps stay on in our power cut.
- **Low** draws the sun's shadows as well. Without them the low sun shines through the walls into every room.

**MomsSlipper.Map.WindowsAndSkyboxAudit** checks the sun's height and warmth, the sky light, the haze and the dome, every pane and curtain, and that nothing out there costs shadows or collision. It feels along the edge of every pane for a gap in the wall. Then it looks out through each pane in 31 directions and has to meet something before the sky. **MomsSlipper.Map.NobodyFallsThrough** also throws the slipper at a window with two guests watching.

### House art and swapping models

`Scripts/upgrade_house_art.py` puts every surface on one shared palette, swaps bare shapes for real models, gives each floor the physical material of its footstep sound and plants the lawn. It rebuilds the actors tagged `HouseArt`, checks every surface, and stops with an error if one would show up grey, empty or without collision. Run it again after any earlier map script or `dress_imported_assets.py`, and then `furnish_rooms.py` and the four finishing scripts below.

```powershell
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_house_meshes.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/upgrade_house_art.py -AllowCommandletRendering
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/validate_imported_assets.py -AllowCommandletRendering
```

- **To swap a model**, import it, then change its line in `SWAPS` (furniture) or `THROWABLES` (things kids throw). The old box stays as an invisible collider, so ledges, hiding spots and routes keep their tested sizes. Model furniture to the box it covers, standing on z = 0.
- **Colours and textures** come from two materials in `Scripts/house_materials.py`. `M_HouseWorldAlignedPBR` is for walls, floors and rugs; `M_HouseFinish` is for everything else. Change a tint in `SURFACES` or `FINISHES` and run the art script. Textures are laid out in world space, so a wall can be any size without stretching them. The tint is the colour you get: the texture's own average is divided out. Both materials stop at 0.80, because brighter paint keeps throwing Lumen's light back and washes the shadows out.
- **Scale:** Mom is 338 cm tall here, about twice life size, and furniture matches her: sofa seats at 74, tables at 128, counters at 150.
- `UHouseEditorTools::StandardizeStaticMesh` gives a mesh one simple collision shape and two lighter detail levels. Unreal's own mesh tools do not work in these scripts.
- `validate_imported_assets.py` runs Data Validation on all of `Content/House` and checks the level. It changes nothing.
- Log every third-party model in `CREDITS_AND_LICENSES.md` before importing it.

### Millwork, room colours and props

`Scripts/furnish_rooms.py` is the last script that adds anything to the map. It rebuilds the actors tagged `RoomFinish`. `generate_house.py` and `refine_house_presentation.py` call it themselves. After any other script that builds rooms, run it after `upgrade_house_art.py`:

```powershell
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_room_meshes.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/furnish_rooms.py -AllowCommandletRendering
```

- **Millwork** has the tag `HouseTrim`: baseboards, crowns, chair rails, panels, the skirting along the stairs. The script reads the walls from the level, so a piece ends where a doorway or a window begins. `RUNS`, `CROWNS` and `FLIGHTS` say which walls get which. There is one instanced mesh per profile and room, so that nothing is drawn behind a wall, without collision, shadow or overlap events.
- **Heights** are the life-size ones times 1.9, like the rest of the house: baseboards 26 cm, crowns 23 cm, the chair rail at 180 cm.
- **Room colours** are in `ROOMS`. A wall is one block between two rooms, so it can only have one material. The side that wants another one gets a skin half a centimetre thick, tagged `RoomSkin`.
- **Floors** are in `FLOORS`. Their footstep sound follows from the material: `tag_step_surfaces.py` makes every floor with a carpet material sound like carpet.
- **Props** have the tag `RoomProp`. Things in the way are solid and the bots walk around them. Books, blocks, pictures and shoes are only for show. Label something `Hung | …` if it hangs, or `settle_house.py` will put it on the floor. What is in `THROWN` is an `AHouseProp`: kids can throw it, and turn into it in Toy Prop Hunt.

**MomsSlipper.Map.TrimMaterialsAndPropsAudit** walks along the walls of every room in steps of 10 cm and wants a baseboard and a crown wherever there is wall. It checks what a foot lands on all over each room, how bright every paint is, that every prop stands within 1 cm of its support, that the bots walk around the solid ones, and that nothing on a wall pushes Mom's camera.

### Floors, standing furniture and labels

Four finishing scripts run after everything else, in this order. All can be run again and again. They trace the level, so they need the full editor, not a commandlet:

```powershell
UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/settle_house.py -unattended -nullrhi
UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/optimize_house_performance.py -unattended -nullrhi
UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/solidify_props.py -unattended -nullrhi
UnrealEditor-Cmd.exe MomsSlipper.uproject -ExecutePythonScript=Scripts/build_navigation.py -unattended -nullrhi
```

- **`settle_house.py`** covers the seams between floors, lays 50 cm slabs under the house and the yard, sets every prop flush on what is under it and hangs pictures and shelves on their walls. It tags each standing thing `Stands.<name>`. Bushes and trees stay planted a few centimetres deep.
- **`optimize_house_performance.py`** sets each light's reach, fade and shadow, how far away props are drawn (15, 32 or 55 metres by size; the building always), batches repeated trim and turns on Nanite for dense meshes. The scripts that place trim take the batches apart again first, so nothing is laid twice or lost.
- **Falling out of the map:** the server remembers where each character last stood (`AHouseCharacter::WatchFooting`). Anyone below the house or on a slab is put back there at rest, or on the nearest walkable floor if that place is taken. Nobody is killed. The log says "fell through the floor", so search for it after a playtest.
- **No text in the world.** Furniture, spots and rooms carry no labels. The `[E]` prompt on the HUD is the only one.

**MomsSlipper.Map.FloorGroundingAndLabelAudit** drops a line through every storey every 10 cm, weighs all the furniture (at most 1 cm off its floor), and looks for invisible obstacles with no furniture inside, labels, shadows and missing draw distances. **MomsSlipper.Map.NobodyFallsThrough** sends a host and two guests running, rolling, sneaking and climbing into about 200 corners, doorways, stairs, hiding spots and playpen edges, then drops them out of the world.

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
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/create_voice_bank.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/import_real_farts.py
UnrealEditor-Cmd.exe MomsSlipper.uproject -run=pythonscript -script=Scripts/tag_step_surfaces.py
```

- `setup_sound_classes.py` creates the Music and SFX sound classes and the volume mix in `Content/House/Audio/Mix`.
- `create_comedy_audio.py` synthesizes the baby crying, Mom's "ew!" cough, the 56 footstep sounds (Kid and Mom × Wood, Carpet, Tile, Stairs, Grass, Concrete, Water), and the yard, house mischief, slapstick and chaos event sounds, then builds their random no-repeat cues. The five appliance sounds, the giggle and panting, the phone, the toy-box tune and the chase music are seamless loops instead. Add `--only Mischief` (or another folder name) to rebuild one set.
- `create_cutscene_audio.py` synthesizes the scores and effects of the intro and the two victory cutscenes. Add `--only S_Cin_Keys,S_Cin_CarDoor` to rebuild some of them.
- `create_voice_bank.py` creates the Character voices sound class and `DA_HouseVoices`. Run it again after changing a default line in the script. It needs the farts from `import_real_farts.py`, so run that one first on a fresh checkout.
- `import_real_farts.py` cuts six real fart recordings from the CC BY 4.0 Yle Arkisto recording and rebuilds `SC_Fart`. Download the source WAV first; the script's header says where.
- `solidify_props.py` gives plants, planters, floor lamps and loose chairs an invisible column, so nobody can stand inside one. Run it after any other map script. **MomsSlipper.Performance.MeshesMaterialsAndPresets** checks the columns.
- `tag_step_surfaces.py` tags floors, rugs and stair ramps in `L_House` with `StepSurface.Wood`, `.Carpet`, `.Tile`, `.Stairs`, `.Grass`, `.Concrete` or `.Water`. `build_second_floor.py` and `build_yard_and_basement.py` run it automatically. Footsteps trace down on the Pawn channel and read these tags. Rugs have no collision, so they count by area. Untagged floors fall back to the physical material, then the material name.

**The fart recordings need a credit line in the game's credits.** Licensing and the exact line are in `Content/House/Audio/AUDIO_LICENSES.md`.
