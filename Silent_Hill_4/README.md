<p align="center"><img src="art/banner.png" alt="Silent Hill 4: The Room, Linux Friendly" width="800"></p>

# Silent Hill 4: The Room, Linux Friendly

A patch for the GOG release of Silent Hill 4: The Room that brings back what the PC port lost and makes it play well on Linux through Heroic, Bottles or Steam's Proton, and on Windows too. Henry walks and runs by how far you push the stick again, any XInput pad works with rumble, outside the apartment you get an over-the-shoulder camera, and there is a minimap, a photo mode and save backups.

## Install

The easiest way is [SHLM-Manager](../gui/README.md), an app that runs `sh4_linux.sh` for you and edits the settings. Or by hand:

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
- **Photo mode.** F4, or click both sticks: the game freezes and you fly a free camera, zoom, tilt, and save PNG photos. Works in the apartment too. See [Photo mode](#photo-mode).
- **Save backups.** Every time the game saves, a copy of the save file is kept, and the setup script can put any copy back. See [Saves](#saves).
- **Minimap.** An outline of the rooms around you in a corner of the screen, drawn from the game's own collision and turning with the camera. Rooms stay on it once you have been there. See [Minimap](#minimap).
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
| Keys | PhotoMode | F4 | Opens and closes photo mode; a pad opens it with L3 + R3 |
| Keys | Minimap | F5 | Shows and hides the minimap |
| Minimap | Enabled | 1 | The minimap; F5 shows and hides it |
| Minimap | Position | BottomLeft | TopLeft, TopRight, BottomLeft or BottomRight |
| Minimap | Size | Medium | Small, Medium or Large |
| Minimap | Range | 10 | Metres from the middle to the edge, 3 to 100 |
| Minimap | Opacity | 0.85 | 0.1 to 1 |
| Minimap | Remember | 1 | Rooms you have been in stay on the map between sessions |
| Photo | Enabled | 1 | Photo mode available |
| Photo | Speed | 2.0 | Camera speed in metres per second, 0.1 to 20; Shift is 4 times faster, Ctrl 4 times slower |
| Photo | Range | 30 | Metres from Henry the camera may fly; 0 = no limit |
| Photo | StopTime | 1 | Opening photo mode stops the game; 0 keeps it running. T switches it either way |
| Saves | Backups | 10 | Copies kept of the save file, in `save/sh4_linux_backup`; 0 = no backups |
| Log | Debug | 0 | More detail in the log: state changes, lookups, camera and minimap decisions, timings. For testing and bug reports |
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

## Minimap

A round map in a corner of the screen: you in the middle, the map turning with the camera so what the camera faces is always up. It is drawn from the game's own collision, which the game loads a room or an area at a time, so the whole of what is loaded shows on it as soon as you arrive, apartment included.

- **Walls** are light lines and **floor** a dim fill.
- **Orange lines** are pieces the game adds and removes as things change. They show only while they are there.
- **The arrow** is the way Henry faces; the faint wedge above it is what the camera sees.
- **Floors above and below** stay off it: only what is near your own height is drawn.
- **Remembered.** Places you have been stay on the map, kept in `sh4_linux_minimap.dat` beside the game. Delete that file to start a fresh map.
- **Hidden** outside free play: menus, events, scripted scenes, game over and photo mode. F5 shows and hides it any time.

This is the newest part of the patch and the least tested: the layout of SH4's collision was worked out from the exe alone. If a place shows no walls, or walls in the wrong spots, send `sh4_linux.log` (with `Debug = 1`) and a screenshot.

## Photo mode

Press F4 during play, or click both sticks (L3 and R3) on a pad. It opens whenever Henry is free to move, in the apartment or out: not in menus, cutscenes or scripted moments. The game stops, a panel opens at the top left, and the camera is yours. Press F4, Esc, B, or L3 and R3 again to go back to the game where you left it.

The panel works with the mouse (click a row, click or hold its arrows), the arrow keys and Enter, or the D-pad and A:

| Row | What it does |
|---|---|
| Camera speed | How fast the camera flies |
| Field of view | Zoom, 10 to 110 degrees (the mouse wheel does it too) |
| Roll | Tilts the camera up to 45 degrees either way |
| Walls | Solid stops the camera at walls; Pass through flies through them |
| Time | Stopped, or Running to catch things moving. Henry still ignores your input |
| Grid | Rule-of-thirds lines. Never in the photo |
| Reset camera | Back to where photo mode opened |
| Take photo | Saves the frame, without the panel or grid |
| Exit photo mode | Back to the game |

| Keyboard and mouse | Pad | Does |
|---|---|---|
| Hold right mouse button and move | Right stick | Look |
| W, A, S, D | Left stick | Move |
| Q, E | LT, RT | Down, up |
| Shift, Ctrl (held) | | Faster, slower |
| Z, C | LB, RB | Roll |
| X | | Level the roll |
| Mouse wheel | | Zoom |
| P | X | Take photo |
| H | Y | Hide or show the panel |
| V, T, G | | Walls, Time, Grid |
| R or Backspace | View (Back) | Reset camera |
| F4 or Esc | B, or L3 + R3 | Leave photo mode |

Photos go to `sh4_linux_photos` beside `SILENT HILL 4.exe` as `sh4_<date>_<time>.png`, at the game's full screen size. The status line on the panel names each one when it is written. The camera stays within `Range` metres of where Henry stands, so it cannot wander into parts of the map that are not loaded.

A few things to know:

- The game hears none of your keys, buttons or sticks while photo mode is open, and none until you let go of everything after leaving, so Esc does not also open the menu.
- Clicking just one stick still evades or opens the map as always; it reaches the game a moment later (0.15 s) so the patch can tell it apart from both sticks together.
- Sound keeps playing while time is stopped.
- The game's text and markers cannot be hidden yet. Outside menus there is little of it.
- If the picture goes black or freezes while time is stopped, press T to let time run, and report it with `sh4_linux.log`: stopping time skips the game's update while still drawing the scene, which needs checking in every part of the game. `StopTime = 0` makes photo mode open with time running.

## Saves

Every time the game writes its save file, a copy goes to `save/sh4_linux_backup` in the game folder, named after the file with the date and time added. Silent Hill 4 keeps every slot in one file, `save/sh4.sav`, so each copy holds all your slots as they were at that moment. The newest 10 copies stay (`Backups`).

To put one back, close the game and run the setup script with `-s` and the same `-p -g` or `-b` you installed with:

1. `./sh4_linux.sh -s -p -g ~/Games/Heroic/Silent\ Hill\ 4` (that is where Heroic put mine; use yours)
2. It lists every backup, newest first, with its date and time. Type the number of the one you want.

The save file it replaces is backed up first, so running `-s` again can undo a restore. The saves stay in the game's own format, so they keep working with the plain game. Uninstalling leaves the backups and your photos where they are.

## Troubleshooting

- **No `sh4_linux.log` beside the game:** the patch did not load. The `WINEDLLOVERRIDES` setting from the setup is missing (Heroic, Steam), or `dinput8` is not native, builtin (Bottles). `sh4_loader.log` shows whether the loader ran.
- **"The game is not properly installed":** the patch did not load (same fix), since it answers that check when it runs.
- **Pad does nothing:** the log's `Xidi:` line should say present. Steam Input users: let Steam present the pad as an Xbox pad.
- **A NOT FOUND line:** the exe is not GOG v7, or GOG changed it. The features that need that lookup stay off; report it with the log.
- **Photo mode does not open.** Read the `Photo mode:` lines in `sh4_linux.log`. It only opens during free play, never in menus or cutscenes.
- **No save backups.** The `Saves:` line in the log says whether backups are on; a `backed up` line follows each save. Check the game folder's `save` folder is writable.
- **The minimap is empty or missing.** Read the `Minimap` lines in `sh4_linux.log`: the two lookups, then an `area ..., ... walls` line each time a place is read. F5 may have hidden it.
- **Anything else:** set `Debug = 1` under `[Log]` (SHLM-Manager's Debug logging box does it), play until it happens, and attach the log. SHLM-Manager's Download logs button zips the logs and settings together.
- **Undo everything:** `./sh4_linux.sh -u` with the same `-p -g` or `-b` as before. GOG's `dinput8.dll` comes back.

## Reporting a bug

Open an issue at [github.com/NullAngst/Silent_Hill_Linux_Mods/issues](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues) with `sh4_linux.log` and `sh4_loader.log` attached, what you did, and what happened. Both logs sit beside `SILENT HILL 4.exe`. Something look or sound wrong in widescreen, the picture or the sound? [PLAN.md](PLAN.md#in-game-checks) has a list of what to look and listen for.

## Credits

- ThirteenAG and the WidescreenFixesPack contributors: SilentHill4.FusionFix (GPL-3.0) mapped the input, camera and registry code this patch changes. The patterns, the camera hook point and the analog stick approach are ported from it, with credit in each source file.
- Samuel Grossman's Xidi (BSD 3-Clause), in ThirteenAG's fork, for the pad.
- MinHook (BSD 2-Clause) for the hooks.
- GOG, whose v5 to v7 updates fixed much of the port already.
