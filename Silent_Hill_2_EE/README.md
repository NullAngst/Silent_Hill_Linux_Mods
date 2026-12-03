<p align="center"><img src="art/banner.png" alt="Silent Hill 2, Linux Friendly" width="800"></p>

# SH2EE OTS Camera

An over-the-shoulder camera for Silent Hill 2 Enhanced Edition, made to run under Wine in Bottles first and on Windows too. It is for people who want to play SH2 with a third-person camera behind James instead of the fixed angles, without the crashes sh2cammod has under Wine.

## Status: working on v1.0

On v1.0 of `sh2pc.exe` everything below runs and has been played: the camera, glued and free-orbit controls, collision, aim framing, auto-aim and the hand-offs to the game camera. The hooks were found by static analysis of v1.0. v1.1 and the Director's Cut fall back to searching for the same code, which may or may not find it; the log says which. Reports from those builds are welcome. [src/RE_NOTES.md](src/RE_NOTES.md) has the details.

## What it does

- The camera sits over James's right shoulder. The mouse or the right stick turns it.
- Right-stick click or middle mouse swings it back behind James.
- While the camera runs, controls are 2D (camera-relative) by default, whatever the game's own option says (`Force2DControls = 1`): standing still the camera orbits James, and walking he goes where the camera faces. Nothing to set in the game. Your own control option comes back whenever the game's camera takes over (cutscenes, menus, F2), so the options screen and your saves keep it. SH2's 2D mode keeps the direction you started walking in until you change the stick, so turning the camera mid-walk does not steer him; let go and push again.
- With `Force2DControls = 0` the game's own option decides. With 3D controls James then faces where the camera looks, so the mouse or right stick steers him and forward walks that way (`GlueToCamera = 1`). Set that to 0 for a free orbit around him: he turns to the camera's direction as he starts walking and the camera steers him while he walks (`TurnWithCamera`). In free orbit, starting from pressed against a wall does not turn him, since he does not move.
- Readying a weapon pulls the camera in to aim distance. With no target locked, James turns to face where the camera looks.
- Auto-aim picks the enemy nearest the middle of your view instead of the one nearest James. Switching targets works as before.
- The game's own camera takes over for cutscenes, FMVs, menus, inventory, map, memos, save screens, item pickups, death, scripted camera moves, the boat, the game's search view and any room on your exclusion list.
- Camera collision against walls, with an off switch.
- Works at SH2EE's 30 and 60 FPS. Smoothing runs on real frame time.
- F2 turns the mod on and off. F3 swaps shoulders. Both can be rebound.

It does not do first-person, a free camera, a fog toggle, free manual aiming, an in-game menu or a separate config program.

## Prerequisites

- Silent Hill 2 with SH2EE set up and plugin loading turned on. [SETUP_GAME.md](SETUP_GAME.md) covers that start to finish, including step 9.
- `SH2EE_OTS_Camera.zip` from this repo's releases: [github.com/NullAngst/Silent_Hill_Linux_Mods/releases](https://github.com/NullAngst/Silent_Hill_Linux_Mods/releases)
- Remove sh2cammod first if you had it: delete its DLL and INI from the game folder. Two camera mods at once will fight.

## Install

`sh2_linux.sh` installs the camera along with SH2EE; see [SETUP_GAME.md](SETUP_GAME.md). By hand:

1. Extract `sh2_ots.asi` and `sh2_ots.ini` from the zip.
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
| `[Rooms] Exclude` | empty | room IDs | Comma-separated, like `0x02, 0x73`. The game camera keeps these rooms |
| `[Log] Enabled` | 1 | 0, 1 | Write `sh2_ots.log` beside `sh2pc.exe` |

The distances are starting points to tune in testing. The first rooms to check for the exclusion list are the ones sh2cammod had to patch: the Observation Deck (`0x02`) and the restrooms (`0x73`, R_PS_VISITATION_RESTROOMS). The log names every room as you enter it, with its ID.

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
- Log says "OTS camera stays off. Missing: ...": expected for now, see Status above.
- Log says an address "FAILED": a game or SH2EE update moved code. Report it with the log attached.
- Camera off in one room for no clear reason: the log line "OTS camera off:" names the reason.
- Walls or enemies missing behind James: culling still follows the game's camera in that room. Add the room to `Exclude` and report it.
- Mouse stops working in menus after the camera was on: report it with the log. The "Raw mouse:" line in the log is what we need.
- Crashes near walls: set `Collision = 0` and report it.

## Reporting a bug

Open an issue at [github.com/NullAngst/Silent_Hill_Linux_Mods/issues](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues) with:

1. `sh2_ots.log`, attached whole.
2. Linux or Windows, and for Linux: Bottles Flatpak or native, the runner, DXVK on or off, and your GPU.
3. The room, what you did and what happened.

## Tested on

- Kubuntu (KDE Plasma, Wayland), AMD RX 6600 on Mesa RADV, Flatpak Bottles with GE-Proton11-1 (Wine 11.0), WineD3D, SH2EE 3.0, `sh2pc.exe` v1.0, mouse and keyboard plus pad through Xidi.

Not tested yet: DXVK, Windows 10 or 11, v1.1, the Director's Cut, Steam Deck, Nvidia.

## Credits and license

Address patterns and version detection come from Silent Hill 2 Enhancements (zlib). The camera's design follows ThirteenAG's SilentHill3.FusionFix modern camera (GPL-3.0). Hooks use MinHook (BSD-2-Clause, license in the zip). This mod is GPL-3.0.

The banner is ours, drawn by `art/make_banners.py` in the repo root with the Anton and Cardo fonts (SIL Open Font License).
