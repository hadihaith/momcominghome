# Steamworks portal setup

This page lists what to set up in the Steamworks partner portal for *Mom's Coming Home*, and how to move the game from Valve's test app (AppID 480, "Spacewar") to its own AppID.

## Achievements

Create these 19 achievements under **App Admin > Stats & Achievements > Achievements**. The **API name** must match exactly: the game writes these IDs, and `Config/DefaultEngine.ini` lists them as `Achievement_0_Id` to `Achievement_18_Id` in this order. Give each one a 256×256 JPG icon for unlocked, and a greyed-out version for locked.

| # | API name | Display name | Description | Hidden | Icon idea |
|---|---|---|---|---|---|
| 0 | `ACH_BOOT_CAMP` | House Trained | Complete the Interactive Tutorial. | No | A toddler in a tiny army helmet saluting |
| 1 | `ACH_FIRST_WIN_KID` | Past Bedtime | Survive a full round and win as a Kid. | No | A kid in pajamas cheering under a crescent moon |
| 2 | `ACH_FIRST_WIN_MOM` | Lights Out | Lock every Kid in the Playpen to win as Mom. | No | A full playpen with a light switch flipped off |
| 3 | `ACH_BANK_SHOT` | Geometry Mom | Bonk a Kid with a Tactical Slipper after it bounces off a wall or furniture. | No | A slipper with a dotted ricochet line and a protractor |
| 4 | `ACH_LONG_SNIPE` | Sniper Chancla | Bonk a sprinting Kid from over 12 meters away. | No | A chancla in a scope's crosshair |
| 5 | `ACH_CLUTCH_RESCUE` | Master Jailbreaker | Crack the Lullaby Lock and free 2 or more Kids at once. | No | A music-note padlock popping open |
| 6 | `ACH_BUZZER_SAVE` | Not On My Watch | Free a Kid from the Playpen in the final 30 seconds. | No | A playpen gate opening in front of a red clock |
| 7 | `ACH_IRON_NOSTRILS` | Iron Nostrils | Hold in 3 sneezes inside hiding spots in one round without getting busted. | No | A finger under a nose, with a dust cloud |
| 8 | `ACH_BAMBOOZLER` | Bamboozled! | Trick Mom into checking or slipper-hitting your Decoy Plushie. | No | A pillow dummy bursting into feathers |
| 9 | `ACH_LEGO_TRAP` | War Crime | Make Mom step on your Lego patch. | Yes | A bare foot over a single brick |
| 10 | `ACH_FACE_FART` | Biological Warfare | Catch Mom in a Fart Cloud, or fart while she carries you. | Yes | A green cloud wearing a gas mask |
| 11 | `ACH_DODGE_MASTER` | Untouchable Toddler | Dodge Roll through an incoming Tactical Slipper. | No | A rolling toddler with a slipper whizzing past |
| 12 | `ACH_SUGAR_ESCAPE` | Zoomies! | Eat Candy for a Sugar Rush and escape a chase without getting bonked. | No | A candy with speed lines |
| 13 | `ACH_CHUTE_TRAMPOLINE` | Parkour Prodigy | Ride the Laundry Chute or bounce on the Backyard Trampoline in a match. | No | A kid flipping over a trampoline |
| 14 | `ACH_COOKIE_HEIST` | Cookie Monster | Win a round of Cookie Heist as the Kids. | No | An empty cookie jar with crumbs |
| 15 | `ACH_PROP_SURVIVOR` | Nothing But a Lamp | Survive an entire round of Toy Prop Hunt as a Kid. | No | A lamp with nervous eyes |
| 16 | `ACH_VOICE_STAR` | Soundboard Gremlin | Record a Custom Mic Clip in the lobby and hear it in a match. | No | A microphone with a mischievous grin |
| 17 | `ACH_FLAWLESS_MOM` | Grounded Forever | Win as Mom in under 90 seconds without a single Playpen Jailbreak. | Yes | A golden slipper on a pedestal |
| 18 | `ACH_OSCAR_SLEEPER` | Oscar-Winning Sleeper | Fool Mom into checking your bed and walking away convinced you're asleep. | No | A golden statuette tucked in under a blanket |

Rules the game enforces:

- Each achievement is written to Steam only once. At startup the game asks Steam which ones are already unlocked. It keeps that list, and every unlock, in `GameUserSettings.ini` under `[/Script/MomsSlipper.Achievements]`.
- House Boot Camp can only earn **House Trained**. All other achievements need a real match: a hosted lobby with the round started, not the warm-up lobby or the home screen.
- In Play In Editor, with `-nosteam`, and on AppID 480, where these achievements don't exist, the game shows its own **ACHIEVEMENT UNLOCKED!** card in the top-right corner instead.

When you are done, click **Publish** on the achievements page. Unpublished achievements can't be unlocked.

## Rich presence

Upload this file under **App Admin > Community > Rich Presence** as the English localization. Steam shows the `steam_display` token, with `%players%`, `%capacity%` and `%mode%` filled in from the matching keys.

```
"lang"
{
    "english"
    {
        "tokens"
        {
            "#Status_Home"      "On the Home Screen"
            "#Status_Tutorial"  "Learning the Ropes (Tutorial)"
            "#Status_Lobby"     "Waiting in Lobby (%players%/%capacity%) — %mode%"
            "#Status_Match"     "In Match (%mode%) — Mom Is Home!"
        }
    }
}
```

The keys the game sets, only when something changes and never every frame:

| Key | Value |
|---|---|
| `steam_display` | `#Status_Home`, `#Status_Tutorial`, `#Status_Lobby` or `#Status_Match` |
| `status` | The same line in plain English. It is shown where tokens aren't available, for example on AppID 480. |
| `players`, `capacity` | Lobby only: players in the house, and its 8 spots |
| `mode` | Lobby and match: Classic, Cookie Heist, Tattletale, Toy Prop Hunt or Midnight Snack Run |
| `steam_player_group`, `steam_player_group_size` | Public lobbies only: the lobby ID and player count, so friends see the party grouped |
| `connect` | Public lobbies only: `+connect_lobby <id>`, which enables **Join Game** in the friends list |

Private lobbies and Streamer Mode leave the last three keys empty. They also clear the keys the engine adds on its own. Friends can't join from the friends list, but direct invites, which Steam sends as `+connect_lobby`, still work.

## Moving from AppID 480 to the real AppID

1. **Config.** In `Config/DefaultEngine.ini`, under `[OnlineSubsystemSteam]`, change these two lines to the new AppID:
   ```ini
   SteamDevAppId=1234560
   SteamShippingAppId=1234560
   ```
   - Development builds and the editor write `SteamDevAppId` to `steam_appid.txt` at startup.
   - Shipping builds never read or write that file. They get the AppID from the Steam client. With `SteamShippingAppId` set, a Shipping build started outside Steam quits and asks Steam to start it properly.
   - Leave `SteamShippingAppId` at 0 while the game is on 480. Otherwise Steam would start Spacewar instead.
   - The engine has its own `UE_PROJECT_STEAMSHIPPINGID` define for this. A launcher (installed) engine can't set it for a project, so the game makes the check itself.
2. **Version.** Raise `PrototypeVersion` in `Source/MomsSlipper/HouseGameInstance.cpp` with every release that changes the network protocol. Players on different builds then get a "Version mismatch" toast instead of a failed connection.
3. **Launch options.** Under **App Admin > Installation > General**, add a launch option:
   - Executable: `MomsSlipper.exe`
   - Launch type: Launch (Default)
   - Operating system: Windows
   - Arguments: none. Never add `-nosteam` or `-lan` here: those switch off Steam lobbies, invites, presence and achievements.
4. **Package Shipping.** Build the `MomsSlipper` target as Win64 Shipping. Then package with `-clientconfig=Shipping` instead of `Development`, with the same arguments as `Saved/package_playtest.ps1`. Check that the packaged `Windows` folder has no `steam_appid.txt`. The playtest zip leaves it out too.
5. **Depot.** Under **SteamPipe > Depots**, create one Windows depot. Upload the contents of the packaged `Windows` folder, with `MomsSlipper.exe` at the root. Exclude `*.pdb`, `Manifest_*.txt` and `steam_appid.txt`. The engine stages `steam_api64.dll` on its own.
6. **Branches.** Push the build to a password-protected beta branch first. Install it through Steam on two accounts, then check:
   - The home screen shows no "Steam isn't running" banner.
   - Hosting works, and **Invite Steam friends** opens the overlay.
   - Accepting the invite from the friends list works with the game closed (a cold boot through `+connect_lobby`) and while it is in another lobby.
   - Friends see the rich presence line, and **Join Game** works for a public lobby but not for a private one.
   - An achievement unlocks with Steam's own pop-up and no in-game card.
7. **Store and community.** Publish achievements and rich presence (above). Make sure the Steam Overlay is allowed for the app; players who switch it off are told to use **Copy Join Code** instead.
