# sh3_linux: Silent Hill 3 patched for Linux

sh3_linux is one patch of our own for the PC version of Silent Hill 3, built to run well under Wine in Bottles and still fine on Windows. It replaces both Steam006's PC Fix and SilentHill3.FusionFix.

It lands in phases. Phase 1 makes the game start, pace and sound right, and install with one script. Phase 1b adds the display: any resolution, widescreen, window modes, HUD, movies and cutscene borders. Both are confirmed in game. Phase 2 adds the over-the-shoulder camera, also confirmed. Phase 3, in this build and not yet tested in game, adds quality settings and the stick fix. Steam006's extras follow. [PLAN.md](PLAN.md) lists every feature of both old patches and where each one stands.

Install it with [SETUP_GAME.md](SETUP_GAME.md). That runs `sh3_linux.sh`, which does everything below for you.

## What it does

- **Its own loader.** `dinput8.dll` loads `scripts\*.asi` just before the game starts, and hands the pad to Xidi.
- **Pads through Xidi.** An Xbox pad, or anything Steam Input presents as one, works with the game's default layout. See `Xidi.ini` for the buttons. The installer uses ThirteenAG's Xidi fork, since with upstream Xidi the game closes on the first pad input. The fork adds force-feedback effects and action mapping that upstream lacks, the likely reason.
- **No registry needed.** The game finds its folders, saves and movies from where `sh3.exe` sits.
- **No safe mode.** A crash or Alt+F4 no longer wipes your display settings and shows a warning next start.
- **Steady 60 FPS.** The game's pacing counted a frame late and kept dropping to 30. Fixed.
- **Mirror room at 30 FPS.** The Nightmare Hospital storeroom's effects and audio were timed for 30, so the patch holds 30 there and goes back after.
- **Sounds under Wine.** Wine's DirectSound has no effects, and the game dropped every sound that asked for reverb. Those sounds now play without it.
- **Starts at the title menu**, and keeps the Silent Hill 2 references in new games. Both can be turned off.
- **A log.** `sh3_linux.log` beside `sh3.exe` names the Wine version, the Direct3D 8 path (DXVK or WineD3D), the loader, Xidi, and the SHA-256 of `sh3.exe`, then every patch and whether it went in.
- **A crash log.** If the game crashes, `sh3_linux.log` ends with an EXCEPTION line naming the DLL and offset, the registers, and the call chain.
- **A conflict check.** Files left by other SH3 patches or DLL loaders are logged, with one message box. If FusionFix or Steam006's fix is still there, sh3_linux stays off, since two patches on the same code crash the game.

- **Any resolution, widescreen.** The 3D view widens (Hor+) to fit the screen, with an optional FOV multiplier for gameplay. Menus, text and the HUD stay in a centred 4:3 area, while fades, particles, blood and lens flares cover the whole screen.
- **Borderless, window or full screen.** Borderless by default, covering the monitor. Alt+Enter switches between exclusive full screen and the window mode you picked. At the desktop's size, borderless and full screen look the same, so Alt+Enter only blinks the screen; it matters with `WindowMode = 1` and a set size. The 3D scene can render at its own size, smaller for speed or larger for sharpness.
- **Menus stay 4:3.** The main menu, pause, inventory and save/load screens keep their 4:3 shape with black bars at the sides, on purpose: their art was drawn for 4:3, and filling the screen means cropping it, which looks odd. `Menus = Fill` does it anyway.
- **Movies and cutscenes.** Movies keep their intended shape, fitted to the screen or to the 4:3 area. Cutscenes keep their original framing with borders, or fill the screen.
- **Other frame limits.** Besides the game's own 60 and 30: any number, unlimited, or the monitor's rate. The game then runs on real time instead of fixed ticks. In-engine cutscenes keep the native pacing.
- **Over-the-shoulder camera.** The same camera as `sh2_ots` for Silent Hill 2: right stick or mouse to look, movement relative to the camera, the camera steering Heather while she walks, collision with walls, a closer framing while aiming, and auto-aim that picks the enemy nearest the centre of the screen. Standing still the camera orbits Heather freely; moving, she goes where it faces. `GlueToCamera = 1` also turns her while standing. Right stick click or the middle mouse button swings it back behind her. Cutscenes, scripted camera moves, item and death cameras and menus keep the game's own camera. F2 switches to the game's camera and back, F3 swaps shoulders.
- **Sharper effects.** Soft shadows, blur and depth of field, and the picture behind the pause screens render at modern sizes; the fog is finer; textures get anisotropic filtering. The green and purple specks on Father Vincent's glasses are painted over.
- **Sticks that respond.** The game stacked two square dead zones and then jumped to 43 %. One round dead zone with smooth response replaces them. The button configuration screen names pad buttons instead of "btn02".
- **Extras.** Steam006's PC Fix had these; ours come from our own reading of the game. A fix for the sound worker missing wake-ups, English text fixes (typos, a sewer line the English release left out, Wish House), god mode, and setting the action and riddle levels of a loaded game (saves made after keep them). The log names the game's current levels whenever they change.
- **Gamma in a window**, which Direct3D ignores otherwise, **pause in the background** and **the cursor kept inside the window**.

`SH3Config.exe` is not needed any more: the screen size comes from `sh3_linux.ini`, and the game's own options screen lists every mode the monitor offers.

## Settings

`scripts/sh3_linux.ini`, beside `sh3_linux.asi`. The installer never overwrites it once it exists.

| Section | Key | Default | What it does |
|---|---|---|---|
| Display | WindowMode | 2 | 0 full screen, 1 window, 2 borderless. Alt+Enter switches |
| Display | Width, Height | 0 | Screen size in pixels, 0 = the desktop's. Borderless always uses the desktop's |
| Display | RenderWidth, RenderHeight | 0 | Size the 3D scene is drawn at, 0 = the screen size |
| Display | FOVFactor | 1.0 | Gameplay field of view multiplier, 0.5 to 2 |
| Display | HudAspectRatio | Auto | Auto puts the side HUD at the screen edge; a ratio like `16:9` at the edge of a centred box that wide |
| Display | CutsceneBorders | 3 | 0 off, 1 letterbox, 2 pillarbox, 3 both (original framing) |
| Display | Movies | 1 | 0 inside the 4:3 area, 1 fit to the whole screen |
| Display | FullscreenImages | Normal | Normal keeps full-screen notes and pictures 4:3; Fill crops their top and bottom to fill the screen |
| Display | Menus | Normal | Normal keeps the main menu, pause, inventory and save/load 4:3; Fill scales them up to fill the screen, cropping top and bottom (not tested in game) |
| Display | VSync | 0 | 1 waits for the monitor's refresh: no tearing, a little more input delay |
| Display | PauseOnFocusLoss | 1 | Pause while another window is in front |
| Display | ConfineCursor | 1 | Keep the cursor inside the window while it is in front |
| Camera | Enabled | 1 | Over-the-shoulder camera on at start; F2 flips it |
| Camera | Distance | 3.2 | Metres behind Heather, 0.3 to 6 |
| Camera | Height | 0.25 | Metres above her shoulders, -1 to 1.5 |
| Camera | Shoulder | 0.45 | Metres to the side, negative for the left shoulder |
| Camera | AimDistance, AimShoulder | 0.9, 0.55 | Framing while a weapon is readied |
| Camera | FieldOfView | 0 | Vertical degrees, 30 to 110; 0 keeps the game's own |
| Camera | Smoothing, SmoothingSpeed | 1, 12 | Ease framing changes, and how fast |
| Camera | Collision | 1 | Pull the camera in front of walls |
| Camera | GlueToCamera | 0 | 0: standing still the camera orbits Heather, moving she goes where it faces. 1: standing still she also turns to face where it looks |
| Input | MouseSensitivity, StickSensitivity | 1.0 | 0.05 to 10 |
| Input | InvertX, InvertY | 0 | Invert the look axes |
| Input | StickDeadzone | 0.18 | Dead zone of both sticks, 0 to 0.9 |
| Keys | Toggle, SwapShoulder | F2, F3 | F1-F24, A-Z, 0-9, Insert, Delete, Home, End, PageUp, PageDown, Numpad0-9, Mouse4, Mouse5 |
| Quality | ShadowResolution | 2048 | Soft shadows in pixels; 0 = the game's 256 |
| Quality | BlurResolution | 2048 | Blur and depth of field; 0 = the game's |
| Quality | PauseScreenResolution | 1024 | The picture behind the pause screens; 0 = the game's |
| Quality | FogDetail | 75 | Finer fog with higher values, up to 100; 0 = the game's |
| Quality | AnisotropicFiltering | 16 | 0 off, 2, 4, 8 or 16 |
| Extras | AudioWakeFix | 1 | The sound worker never misses a wake-up (replaces the game's PulseEvent) |
| Extras | TextFixes | 1 | English text: typo fixes, and the sewer line the English release left out |
| Extras | WishHouse | 1 | English text: the orphanage is Wish House, as in the rest of the series |
| Extras | GodMode | 0 | Heather's health never goes down |
| Extras | ActionLevel | 0 | 0 keeps the save's; 1 Easy, 2 Normal, 3 Hard, 4 to 13 Extreme 1 to X |
| Extras | RiddleLevel | 3 | 3 keeps the save's; 0 Easy, 1 Normal, 2 Hard |
| Fixes | FPSLimit | 60 | 60 or 30 keep the game's own pacing; any other number, 0 unlimited or -1 the monitor's rate run on real time |
| Fixes | MirrorRoomCap | 1 | Hold 30 FPS in the Nightmare Hospital storeroom |
| Fixes | SkipIntro | 1 | Start at the title menu, no logos or opening movie |
| Fixes | SH2References | 1 | Keep the Silent Hill 2 references in new games |
| Fixes | SoundFixes | 1 | Play sounds without reverb when DirectSound effects are missing, and let the sound worker run during startup waits |
| Checks | WarnConflicts | 1 | One message box when other patches' files are in the game folder |
| Log | Enabled | 1 | Write `sh3_linux.log` beside `sh3.exe` |

Restart the game after changing anything.

## Uninstall

1. Run `./sh3_linux.sh -u` with the same `-b` or `-c` you installed with.

It removes every file it placed, drops the `dinput8` override, and puts back the files it moved aside the first time. The backup folder stays until you delete it.

## Troubleshooting

- **Nothing changed in game.** Open `sh3_loader.log` beside `sh3.exe`. If it is missing, Wine did not load our `dinput8.dll`: check the bottle's DLL overrides list `dinput8` as native, then builtin. If it is there, it lists every plugin it loaded.
- **sh3_linux.log says another SH3 patch is installed.** Rerun `sh3_linux.sh`, which moves it aside, or remove the files the log names.
- **The picture is the wrong size or stretched.** Check the `Widescreen:` and `Display:` lines in `sh3_linux.log`. They give the size the device got and anything that did not go in. Try `WindowMode = 1` with a `Width` and `Height` to rule out the borderless window.
- **A line in sh3_linux.log says NOT FOUND or NOT SET.** That patch did not go in, usually because the `sh3.exe` is a different build. Send the log.
- **The camera does not take over.** Look for the `Camera:` lines in `sh3_linux.log`: anything NOT FOUND or NOT SET, and whether it says "driving the view". F2 may have turned it off.
- **No pad.** Check `sh3_loader.log` says `DirectInput: Xidi.32.dll`. If it says the system dinput8, `Xidi.32.dll` is missing from the game folder; rerun the script.
- **Silent footsteps or doors.** Check `SoundFixes = 1` and look for the `Sound:` lines in the log.

## Reporting a bug

Open an issue at [github.com/NullAngst/Silent_Hill_Linux_Mods/issues](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues) with `sh3_linux.log` and `sh3_loader.log` attached, what you did, and what happened. Both logs sit beside `sh3.exe`.

## Credits

- ThirteenAG and the WidescreenFixesPack contributors: SilentHill3.FusionFix (GPL-3.0) mapped most of the game code this patch changes. Its system, display and widescreen code is ported here, and its modern camera showed where the camera hooks in, with credit in each source file.
- Steam006, whose PC Fix showed which problems needed fixing. None of its code is used.
- Samuel Grossman's Xidi (BSD 3-Clause) for the pad, in ThirteenAG's fork (github.com/ThirteenAG/Xidi), which adds the effects and action mapping SH3 uses.
- MinHook (BSD 2-Clause) for the hooks.
- Polymega's SilentHillDatabase for the SH3 memory notes that pointed at the room number.
