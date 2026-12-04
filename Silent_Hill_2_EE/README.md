<p align="center"><img src="art/banner.png" alt="Silent Hill 2, Linux Friendly" width="800"></p>

# Silent Hill 2, Linux Friendly

An over-the-shoulder camera for Silent Hill 2 Enhanced Edition. Play with the camera behind James instead of the fixed angles, look around with the mouse or right stick, and aim at what you are looking at. It runs under Wine without the crashes the older sh2cammod has there, and on Windows too. It also brings a minimap, a photo mode and save backups.

## Install

The easiest way is [SHLM-Manager](../gui/README.md), an app that runs `sh2_linux.sh` for you and edits the settings. Or by hand:

1. Install [Bottles](https://flathub.org/apps/com.usebottles.bottles) from Flathub and open it once.
2. Download `sh2_linux.sh` from the [releases page](https://github.com/NullAngst/Silent_Hill_Linux_Mods/releases).
3. Run it with your game folder: `bash sh2_linux.sh -g ~/Games/Silent\ Hill\ 2`. It makes a Bottles bottle, copies the game in, runs SH2EE's own setup tool (pick the parts you want in its window), and installs the camera.
4. Open Bottles and start the "Silent Hill 2" shortcut.

[SETUP_GAME.md](SETUP_GAME.md) covers a game already in a bottle, Steam and the Steam Deck, and doing it by hand. To update the camera later: `bash sh2_update.sh "/path/to/your Silent Hill 2 folder"`.

It is played and working on the common `sh2pc.exe` v1.0. Version 1.1 and the Director's Cut may work too; the log says whether it found what it needs, and reports are welcome.

## Features

- **The camera over James's shoulder**, turned with the mouse or the right stick. Click the right stick or the middle mouse button to swing it back behind him.
- **Movement follows the camera.** James walks where the camera faces, and standing still you can look all the way around him. Your own control setting in the game's options stays as it was and comes back whenever the game's camera takes over. Prefer the classic tank-style controls with the camera steering him? `Force2DControls = 0` in the settings.
- **Aiming feels right.** Readying a weapon pulls the camera in; with no enemy locked on, James turns to where you look; auto-aim picks the enemy nearest the middle of your view.
- **The game's own camera** still handles cutscenes, movies, menus, the map, memos, item pickups, scripted moments and the boat.
- **Keeps out of walls**, and works at SH2EE's 30 and 60 FPS.
- **F2** turns it off and on, **F3** swaps shoulders.
- **Minimap.** An outline of the rooms around you in a corner of the screen, drawn from the game's own walls, turning with the camera. Rooms stay on it once you have been there. See [Minimap](#minimap).
- **Photo mode.** F4, or click both sticks: the game freezes and you fly a free camera, zoom, tilt, and save PNG photos. See [Photo mode](#photo-mode).
- **Save backups.** Every save is copied as you go, and the setup script can put any copy back. See [Saves](#saves).

There is no first-person view or in-game menu; settings live in `sh2_ots.ini`.

## Installing by hand

If SH2EE is already set up with plugin loading on, you can add just the camera. Remove sh2cammod first if you had it (its DLL and INI), since two camera mods fight.

1. Extract `sh2_ots.asi` and `sh2_ots.ini` from `SH2EE_OTS_Camera.zip` (releases page).
2. Put both beside `sh2pc.exe`. Not in a `scripts` folder: SH2EE's loader looks for `scripts` at the root of the drive, not in the game folder.
3. Check `LoadPlugins = 1` under `[Plugins]` in `d3d8.ini`, and that `LoadFromScriptsOnly = 0`.
4. Start the game from Bottles, or Steam, as usual.

No extra DLL override is needed. SH2EE's `d3d8.dll` loads the plugin itself.

Now the camera is installed, SH2EE loads it every time the game starts, and `sh2_ots.log` appears beside `sh2pc.exe` to say what it did.

## Uninstall

Run `./sh2_linux.sh -u` with the same `-b`, `-c` or `-p -g` you installed with, or delete `sh2_ots.asi` and `sh2_ots.ini`. The plugin never rewrites game files or your saved options, so nothing else needs undoing.

## Controls

| Action | Mouse and keyboard | Pad |
|---|---|---|
| Turn the camera | Move the mouse | Right stick |
| Recentre behind James | Middle mouse | Right-stick click |
| Mod on and off | F2 | |
| Swap shoulders | F3 | |
| Photo mode | F4 | L3 + R3 |
| Minimap on and off | F5 | |

Everything else stays the game's.

## Settings

All in `sh2_ots.ini`, read once when the game starts. Values outside the range get clamped, and the log says so.

| Setting | Default | Range | What it does |
|---|---|---|---|
| `[Camera] Enabled` | 1 | 0, 1 | Start with the camera on |
| `Distance` | 3.2 | 0.3 to 6 | Metres behind James |
| `Height` | 0.25 | -1 to 1.5 | Metres above shoulder height |
| `Shoulder` | 0.45 | -1.5 to 1.5 | Metres to the side. Negative is the left shoulder |
| `AimDistance` | 0.9 | 0.3 to 6 | Distance with a weapon readied |
| `AimShoulder` | 0.55 | -1.5 to 1.5 | Side offset with a weapon readied |
| `FieldOfView` | 0 | 0, or 30 to 110 | Degrees. 0 uses the game's default. Either way it stays steady while the OTS camera is on |
| `Smoothing` | 1 | 0, 1 | Ease distance, side and height changes |
| `SmoothingSpeed` | 12 | 1 to 60 | How quickly the easing settles |
| `Collision` | 1 | 0, 1 | Pull in front of walls. Turn off if it ever crashes |
| `Force2DControls` | 1 | 0, 1 | 2D (camera-relative) controls while the camera runs: standing still the camera orbits James, walking he goes where it faces. Your own option returns with the game's camera. 0 = the game's own option decides, and the two settings below apply to 3D |
| `GlueToCamera` | 1 | 0, 1 | Only with Force2DControls = 0 and 3D controls. James always faces where the camera looks, standing or walking, with a quick turn; the mouse or right stick steers him and forward walks that way, even from against a wall. Entering a room, the camera starts behind him. A locked target still turns him to it. 0 = free orbit, see TurnWithCamera |
| `TurnWithCamera` | 1 | 0, 1 | Only with Force2DControls = 0, GlueToCamera = 0 and 3D controls. Forward walks where the camera faces: when James starts walking forward he turns quickly to the camera's direction, then turning the camera steers him. Also locks on when you recentre while he walks. Swinging the camera behind him mid-walk does not lock it on, so you can look around freely. Backing up and turning in place work as usual |
| `TurnWithCameraAngle` | 30 | 5 to 90 | Degrees either side of his back that count as behind |
| `[Input] MouseSensitivity` | 1.0 | 0.05 to 10 | |
| `StickSensitivity` | 1.0 | 0.05 to 10 | |
| `InvertX`, `InvertY` | 0 | 0, 1 | |
| `StickDeadzone` | 0.18 | 0 to 0.9 | Right stick dead zone |
| `[Keys] Toggle` | F2 | key name | F1-F24, A-Z, 0-9, Insert, Delete, Home, End, PageUp, PageDown, Numpad0-9, Mouse4, Mouse5 |
| `SwapShoulder` | F3 | key name | Same names |
| `PhotoMode` | F4 | key name | Opens and closes photo mode; a pad opens it with L3 + R3 |
| `Minimap` | F5 | key name | Shows and hides the minimap |
| `[Photo] Enabled` | 1 | 0, 1 | Photo mode available |
| `Speed` | 2.0 | 0.1 to 20 | Camera speed in metres per second; Shift is 4 times faster, Ctrl 4 times slower |
| `Range` | 30 | 0 to 1000 | Metres from James the camera may fly; 0 = no limit |
| `StopTime` | 1 | 0, 1 | Opening photo mode stops the game; 0 keeps it running. T switches it either way |
| `[Minimap] Enabled` | 1 | 0, 1 | The minimap; F5 shows and hides it |
| `Position` | BottomLeft | | TopLeft, TopRight, BottomLeft or BottomRight |
| `Size` | Medium | | Small, Medium or Large |
| `Range` | 10 | 3 to 100 | Metres from the middle to the edge |
| `Opacity` | 0.85 | 0.1 to 1 | |
| `Remember` | 1 | 0, 1 | Rooms you have been in stay on the map between sessions |
| `[Saves] Backups` | 10 | 0 to 100 | Copies kept of each save file, in `data/save/sh2_ots_backup`; 0 = no backups |
| `[Rooms] Exclude` | empty | room IDs | Comma-separated, like `0x02, 0x73`. The game camera keeps these rooms |
| `[Log] Enabled` | 1 | 0, 1 | Write `sh2_ots.log` beside `sh2pc.exe` |
| `Debug` | 0 | 0, 1 | More detail in the log: state changes, rooms, lookups, timings. For testing and bug reports |

The distances are starting points to tune in testing. The first rooms to check for the exclusion list are the ones sh2cammod had to patch: the Observation Deck (`0x02`) and the restrooms (`0x73`, R_PS_VISITATION_RESTROOMS). The log names every room as you enter it, with its ID.

## Minimap

A round map in a corner of the screen: you in the middle, the map turning with the camera so what the camera faces is always up. It is drawn from the game's own collision, the same walls the camera keeps out of, so a room shows on it as soon as you are in it.

- **Walls** are light lines and **floor** a dim fill; furniture shows as its outline.
- **Orange lines** are pieces the game adds and removes as things change: doors, barriers and the like. They show only while they are there.
- **The arrow** is the way James faces; the faint wedge above it is what the camera sees.
- **Floors above and below** stay off it: only what is near your own height is drawn.
- **Remembered.** Rooms you have been in stay on the map, kept in `sh2_ots_minimap.dat` beside `sh2pc.exe`. Delete that file to start a fresh map. Each building (the apartments, the hospital, the hotel and so on) is its own map, and the town outside is one.
- **Hidden** outside free play: menus, loading, cutscenes, movies and photo mode. F5 shows and hides it any time.

It is drawn over the frame through SH2EE's own Direct3D device. If it never shows, the `Display:` and `Minimap` lines in `sh2_ots.log` say why.

## Photo mode

Press F4 during play, or click both sticks (L3 and R3) on a pad. It opens whenever James is free to move: not in menus, cutscenes or scripted moments. The game stops, a panel opens at the top left, and the camera is yours. Press F4, Esc, B, or L3 and R3 again to go back to the game where you left it.

The panel works with the mouse (click a row, click or hold its arrows), the arrow keys and Enter, or the D-pad and A:

| Row | What it does |
|---|---|
| Camera speed | How fast the camera flies |
| Field of view | Zoom, 10 to 110 degrees (the mouse wheel does it too) |
| Roll | Tilts the camera up to 45 degrees either way |
| Walls | Solid stops the camera at walls; Pass through flies through them |
| Time | Stopped, or Running to catch things moving. James still ignores your input |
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

Photos go to `sh2_ots_photos` beside `sh2pc.exe` as `sh2_<date>_<time>.png`, at the game's full screen size. The camera stays within `Range` metres of where James stands.

A few things to know:

- Stopping time sets the game's time step to zero, the same way the game pauses itself in a few places, so the scene is still drawn but nothing moves. If something keeps moving or the picture misbehaves, press T and report it with `sh2_ots.log`.
- The game hears none of your keys, buttons or sticks while photo mode is open, as long as it reads them through DirectInput, and none until you let go of everything after leaving.
- Sound keeps playing while time is stopped.
- The game's text and markers are not hidden. In free play there is little of it.

## Saves

Silent Hill 2 keeps its saves in `data/save` in the game folder. Every time the game writes one of those files, a copy goes to `data/save/sh2_ots_backup`, named after the file (with its folder, as `Folder 01+<file>`) and the date and time. The newest 10 copies of each file stay (`Backups`).

To put one back, close the game and run the setup script with `-s` and the same `-b`, `-c` or `-p -g` you installed with:

1. `bash sh2_linux.sh -s` (with the default bottle; add your own `-b` or `-p -g`)
2. It lists every backup, newest first, with its date and time. Type the number of the one you want.

`-S NAME` restores the backup with that file name without asking; SHLM-Manager's Save backups tab does that for you. The file it replaces is backed up first, so running `-s` again can undo a restore. The saves stay in the game's own format, so they keep working with the plain game. Uninstalling leaves the backups, the minimap and your photos where they are.

## Controls advice

- The camera switches controls to 2D only while it runs and puts your own option back when the game's camera takes over, so a save never stores the change. Prefer 3D? Set `Force2DControls = 0` and pick 3D in the game.
- SH2EE's "Enhance mouse input" lets the mouse turn James in 3D controls (only with `Force2DControls = 0`). With this camera on, the mouse then turns both James and the camera. If that bothers you, turn "Enhance mouse input" off in `SH2EEconfig.exe` and turn James with the keyboard or the pad.
- Set SH2EE's "Controller type for search cam movement" to Disable. Otherwise the right stick also opens the game's search view, which hands the view back to the game's camera.
- If you launch through Steam, turn Steam Input off for the game, or set the right stick to act as a joystick. Steam Input can turn the right stick into mouse movement, which then reaches the game twice.

## Troubleshooting

Start with `sh2_ots.log` beside `sh2pc.exe`. It lists the Wine version, which `d3d8.dll` loaded, the game version, every address found or not, and each time the camera turns on or off and why.

- No `sh2_ots.log` at all: SH2EE did not load the plugin. Check `LoadPlugins = 1`, that both files sit beside `sh2pc.exe`, and the d3d8 override from SETUP_GAME step 6.
- Log says "SH2EE's d3d8.dll is not loaded": the plugin was loaded by something else, like Ultimate ASI Loader on a bare `sh2pc.exe`. It only runs under SH2EE.
- Log says "Unknown sh2pc.exe": SH2EE supports v1.0, v1.1 and the Director's Cut. The plugin refuses anything else and the game runs stock.
- Log says "OTS camera stays off. Missing: ...": your `sh2pc.exe` is v1.1 or the Director's Cut and the camera could not find what it needs there. Report it with the log attached; v1.0 is the build it is played on.
- Log says an address "FAILED": a game or SH2EE update moved code. Report it with the log attached.
- Camera off in one room for no clear reason: the log line "OTS camera off:" names the reason.
- Walls or enemies missing behind James: culling still follows the game's camera in that room. Add the room to `Exclude` and report it.
- Mouse stops working in menus after the camera was on: report it with the log. The "Raw mouse:" line in the log is what we need.
- Crashes near walls: set `Collision = 0` and report it.
- Minimap or photo mode missing: the log's `Display:`, `Minimap` and `Photo mode:` lines say what was not found. Both run from the camera's frame hook, so they need "OTS camera installed" in the log first.
- No save backups: the `Saves:` line says whether backups are on; a `backed up` line follows each save.

## Reporting a bug

Open an issue at [github.com/NullAngst/Silent_Hill_Linux_Mods/issues](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues) with:

1. `sh2_ots.log`, attached whole. With `Debug = 1` under `[Log]` it says much more; SHLM-Manager's Debug logging box sets that, and its Download logs button zips everything up.
2. Linux or Windows, and for Linux: Bottles Flatpak or native, the runner, DXVK on or off, and your GPU.
3. The room, what you did and what happened.

## Tested on

- Kubuntu (KDE Plasma, Wayland), AMD RX 6600 on Mesa RADV, Flatpak Bottles with GE-Proton11-1 (Wine 11.0), WineD3D, SH2EE 3.0, `sh2pc.exe` v1.0, mouse and keyboard plus pad through Xidi.

Not tested yet: DXVK, Windows 10 or 11, v1.1, the Director's Cut, Steam Deck, Nvidia.

## Credits and license

Address patterns and version detection come from Silent Hill 2 Enhancements (zlib). The camera's design follows ThirteenAG's SilentHill3.FusionFix modern camera (GPL-3.0). Hooks use MinHook (BSD-2-Clause, license in the zip); stb_image_write (public domain) writes the photo mode's PNGs. This mod is GPL-3.0.

The banner is ours, drawn by `art/make_banners.py` in the repo root with the Anton and Cardo fonts (SIL Open Font License).
