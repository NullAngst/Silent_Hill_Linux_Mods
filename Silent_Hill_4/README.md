<p align="center"><img src="art/banner.png" alt="Silent Hill 4: The Room, Linux Friendly" width="800"></p>

# Silent Hill 4: The Room, Linux Friendly

A patch for the GOG release of Silent Hill 4: The Room that brings back what the PC port lost and makes it play well on Linux through Heroic, Bottles or Steam's Proton, and on Windows too. Henry walks and runs by how far you push the stick again, any XInput pad works with rumble, and outside the apartment you get an over-the-shoulder camera.

## Install

1. Install Silent Hill 4 from GOG, through Heroic or your launcher of choice. It needs GOG's latest update (1.0 v7), which installs by default.
2. Download `sh4_linux.sh` from the [releases page](https://github.com/NullAngst/Silent_Hill_Linux_Mods/releases).
3. Run it with your game folder, for Heroic: `bash sh4_linux.sh -p -g ~/Games/Heroic/Silent\ Hill\ 4`.
4. Add the line it prints to the game's environment settings in Heroic, and play.

Played and working through Heroic on Linux. [SETUP_GAME.md](SETUP_GAME.md) covers Bottles, Steam and the Steam Deck. To update later: `bash sh4_update.sh "/path/to/your Silent Hill 4 folder"`.

## Features

- **Analog sticks.** The PC port turns each stick into on/off presses, so Henry either stands or runs and the camera jumps. The PS2 game's analog code is still in the exe; the patch feeds it the real stick, so walking speed and turning follow how far you push. Whatever you bound in `SH4Config.exe` stays bound.
- **First person looking.** Looking up and down responds the same way as turning (the port squared it, so small moves did almost nothing).
- **Xidi instead of GOG's controller wrapper.** GOG's wrapper only knows the pads on its list; Xidi takes anything XInput. Rumble goes to the pad through Xidi.
- **Over-the-shoulder camera** in the third person sections, turned with the right stick or the mouse, the same camera as our SH2 and SH3 mods. Henry walks where the camera faces. Readying a weapon pulls it in; with no enemy locked on, Henry turns to where the camera looks. The apartment's first person views, cutscenes, scripted cameras, menus, the item ring and the map stay the game's own. F2 turns it off and on, F3 swaps shoulders, LT or a right stick click puts it behind Henry.
- **Runs from a copied folder.** The game refuses to start without GOG's registry entries; when they are missing, the patch answers for them.
- **A log** in `sh4_linux.log` beside the game that says what the patch did, and a crash report if the game crashes.

GOG's own widescreen, graphics settings (`dxcfg.ini`) and movie player stay as they are; they already do their jobs.

## Settings

`scripts/sh4_linux.ini` in the game folder. A missing key uses the default.

| Section | Key | Default | What it does |
|---|---|---|---|
| Input | AnalogSticks | 1 | The sticks move Henry and the camera by how far they are pushed. 0 = the port's on/off sticks |
| Input | StickDeadzone | 0.2 | Dead zone of both sticks, 0 to 0.9 |
| Input | LinearLookPitch | 1 | First person: looking up and down responds like turning |
| Input | Rumble | 1 | The game's rumble, through Xidi |
| Input | MouseSensitivity, StickSensitivity | 1.0 | Shoulder camera, 0.05 to 10 |
| Input | InvertX, InvertY | 0 | Shoulder camera |
| Camera | Enabled | 1 | The shoulder camera on at start (F2 flips it) |
| Camera | Distance | 2.0 | Metres behind Henry |
| Camera | Height | 0.0 | Metres above shoulder height |
| Camera | Shoulder | 0.45 | Metres to the side; negative = left |
| Camera | AimDistance, AimShoulder | 1.3, 0.55 | While a weapon is readied |
| Camera | FieldOfView | 0 | Vertical degrees, 30 to 110; 0 = the game's own. Not tried with GOG's widescreen yet, so 0 is the safe choice |
| Camera | Smoothing, SmoothingSpeed | 1, 8 | Ease distance and side changes |
| Camera | Collision | 1 | Pull the camera in front of walls |
| Camera | AimWhereLooking | 1 | Readying a weapon with no target turns Henry to the camera's view |
| Keys | Toggle, SwapShoulder | F2, F3 | F1-F24, A-Z, 0-9 and the other names SH3's README lists |
| Log | Enabled, CrashDump | 1, 1 | `sh4_linux.log`, and a dump if it crashes |
| Log | CheckSeconds | 0 | Write the display details to the log every N seconds, handy for bug reports; 0 = only when the screen size changes |

`Xidi.ini` in the game folder sets the pad layout; it matches GOG's, so the game's own control settings need no changes:

| Pad | Does | Pad | Does |
|---|---|---|---|
| A | Action, confirm | B | Run, cancel |
| X | Items | Y | Scrapbook |
| LB / RB | Step left / right | LT | Camera behind Henry |
| RT | Ready weapon | Back | Item info |
| Start | Pause, skip | LS click | Evade |
| RS click | Map | Sticks | Move and turn / camera |

## Troubleshooting

- **No `sh4_linux.log` beside the game:** the patch did not load. The `WINEDLLOVERRIDES` setting from the setup is missing (Heroic, Steam), or `dinput8` is not native, builtin (Bottles). `sh4_loader.log` shows whether the loader ran.
- **"The game is not properly installed":** the patch did not load (same fix), since it answers that check when it runs.
- **Pad does nothing:** the log's `Xidi:` line should say present. Steam Input users: let Steam present the pad as an Xbox pad.
- **A NOT FOUND line:** the exe is not GOG v7, or GOG changed it. The features that need that lookup stay off; report it with the log.
- **Undo everything:** `./sh4_linux.sh -u` with the same `-p -g` or `-b` as before. GOG's `dinput8.dll` comes back.

## Reporting a bug

Open an issue at [github.com/NullAngst/Silent_Hill_Linux_Mods/issues](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues) with `sh4_linux.log` and `sh4_loader.log` attached, what you did, and what happened. Both logs sit beside `SILENT HILL 4.exe`. Something look or sound wrong in widescreen, the picture or the sound? [PLAN.md](PLAN.md#in-game-checks) has a list of what to look and listen for.

## Credits

- ThirteenAG and the WidescreenFixesPack contributors: SilentHill4.FusionFix (GPL-3.0) mapped the input, camera and registry code this patch changes. The patterns, the camera hook point and the analog stick approach are ported from it, with credit in each source file.
- Samuel Grossman's Xidi (BSD 3-Clause), in ThirteenAG's fork, for the pad.
- MinHook (BSD 2-Clause) for the hooks.
- GOG, whose v5 to v7 updates fixed much of the port already.
