<p align="center"><img src="art/banner.png" alt="Silent Hill 3, Linux Friendly" width="800"></p>

# sh3_linux: Silent Hill 3 patched for Linux

sh3_linux is one patch of our own for the PC version of Silent Hill 3, built to run well under Wine in Bottles and still fine on Windows. It replaces both Steam006's PC Fix and SilentHill3.FusionFix.

It was built in phases. Phase 1 makes the game start, pace and sound right, and install with one script. Phase 1b adds the display: any resolution, widescreen, window modes, HUD, movies and cutscene borders. Phase 2 adds the over-the-shoulder camera, phase 3 quality settings and the stick fix. All of those are confirmed in game. Phase 4, Steam006's extras, is built and still being tested. Phase 5 adds photo mode and installing for Steam and Proton; it is built and not yet tested in game. [PLAN.md](PLAN.md) lists every feature of both old patches, where each one stands, and the few left out on purpose.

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
- **Extras.** Steam006's PC Fix had these. Ours are our own code, worked out from `sh3.exe` and, for a few, from looking at what Steam006's DLL changes in it. English text fixes (typos, a sewer line the English release left out, Wish House, the misprinted First Aid Kit box), setting the action and riddle levels of a loaded game (saves made after keep them), save backups, crash dumps, and the Harry and Heather photo as the menu background. The log names the game's current levels whenever they change.
- **Cheats.** God mode, items and ammo that never run out, and any password working on the Extra Costume screen. All off by default; see [Cheats and costumes](#cheats-and-costumes).
- **Restored audio.** The dialogue the PC release cut from Lisa's scene and the TV scene, and a sound cut from the ending, played from mp3 files you supply. See [Restored audio](#restored-audio).
- **Photo mode.** F4, or L3 and R3 together on a pad, stops the game and gives you a free camera with an on-screen panel: hide the interface, fly through walls or not, field of view, roll, a thirds grid, and PNG photos saved beside the game. See [Photo mode](#photo-mode). Our own addition; neither old patch had one.
- **Pad touches.** The small rumble motor gets a strength you can feel. Where the text says L1 or R1, you see the shoulder button icon after using a pad, or Page Up and Page Down after using the keyboard.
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
| Input | ButtonIcons | 1 | Where the text says L1 or R1: 1 Xbox-style icons, 2 PlayStation-style, 0 leave the text |
| Input | SmallMotor | 0.45 | Rumble strength of the small motor, 0 to 1; 0 keeps the game's own, too weak to feel |
| Keys | Toggle, SwapShoulder | F2, F3 | F1-F24, A-Z, 0-9, Insert, Delete, Home, End, PageUp, PageDown, Numpad0-9, Mouse4, Mouse5 |
| Keys | PhotoMode | F4 | Opens and closes photo mode; a pad opens it with L3 + R3 |
| Photo | Enabled | 1 | Photo mode available |
| Photo | Speed | 2.0 | Camera speed in metres per second, 0.1 to 20; Shift is 4 times faster, Ctrl 4 times slower |
| Photo | Range | 30 | Metres from Heather the camera may fly; 0 = no limit |
| Quality | ShadowResolution | 2048 | Soft shadows in pixels; 0 = the game's 256 |
| Quality | BlurResolution | 2048 | Blur and depth of field; 0 = the game's |
| Quality | PauseScreenResolution | 1024 | The picture behind the pause screens; 0 = the game's |
| Quality | FogDetail | 75 | Finer fog with higher values, up to 100; 0 = the game's |
| Quality | AnisotropicFiltering | 16 | 0 off, 2, 4, 8 or 16 |
| Extras | TextFixes | 1 | English text: typo fixes, the sewer line the English release left out, and the misprinted First Aid Kit box |
| Extras | WishHouse | 1 | English text: the orphanage is Wish House, as in the rest of the series |
| Extras | RestoredDialogue | 1 | Play Lisa.mp3 and TV.mp3 from `sh3_linux_sounds` in their scenes, if they are there |
| Extras | EndingBetaSound | 0 | Play SH3_20016.mp3 from `sh3_linux_sounds` during the ending, if it is there |
| Extras | UnmuteAtStart | 1 | If the game's volume is 0 at start (a crash during another patch's muted scene), set it back to full |
| Extras | SaveBackups | 10 | Copies kept of each save file, in `sh3_linux_backup` inside the save folder; 0 = no backups |
| Extras | MenuPhoto | 0 | 1: the main menu background is the photo of Harry and Heather from the apartment |
| Extras | GodMode | 0 | Heather's health never goes down |
| Extras | Infinite | 0 | Items and ammo are never used up (no reloading either); key items still get used |
| Extras | AnyCostumePassword | 0 | Any password works on the Extra Costume screen, giving the next costume each time |
| Extras | ActionLevel | 0 | 0 keeps the save's; 1 Easy, 2 Normal, 3 Hard, 4 to 13 Extreme 1 to X |
| Extras | RiddleLevel | 3 | 3 keeps the save's; 0 Easy, 1 Normal, 2 Hard |
| Fixes | FPSLimit | 60 | 60 or 30 keep the game's own pacing; any other number, 0 unlimited or -1 the monitor's rate run on real time |
| Fixes | MirrorRoomCap | 1 | Hold 30 FPS in the Nightmare Hospital storeroom |
| Fixes | SkipIntro | 1 | Start at the title menu, no logos or opening movie |
| Fixes | SH2References | 1 | Keep the Silent Hill 2 references in new games |
| Fixes | SoundFixes | 1 | Play sounds without reverb when DirectSound effects are missing, and let the sound worker run during startup waits |
| Checks | WarnConflicts | 1 | One message box when other patches' files are in the game folder |
| Log | Enabled | 1 | Write `sh3_linux.log` beside `sh3.exe` |
| Log | CrashDump | 1 | Write `sh3_linux_crash_<date-time>.dmp` beside `sh3.exe` if the game crashes, for bug reports |

Restart the game after changing anything.

## Cheats and costumes

Everything here is in `scripts/sh3_linux.ini`, under `[Extras]`. Set a value, save, and restart the game.

- **God mode:** `GodMode = 1`. Heather's health never goes down.
- **Infinite items and ammo:** `Infinite = 1`. Bullets, health drinks and the rest are never used up, so you never reload. Key items still get used where the story needs them.
- **Difficulty of a save:** `ActionLevel` (1 Easy, 2 Normal, 3 Hard, 4 to 13 Extreme 1 to X) and `RiddleLevel` (0 Easy, 1 Normal, 2 Hard). Load a save and it switches to those levels; saves you make afterwards keep them. Set them back to `ActionLevel = 0` and `RiddleLevel = 3` to stop changing saves.

**Costumes.** This is the game's own feature, the same as on PS2:

1. Finish the game once. The title screen then shows **Extra Costume**.
2. Pick **Extra Costume** and type a password. Some passwords are in the game, given out at the end-of-game results; the rest were printed in magazines and on Konami's sites back in 2003, so you look those up. With `AnyCostumePassword = 1` you don't need them: whatever you type gives you the next costume in turn, and one you already have just says so, so type again for the next one.
3. Start a new game. Costumes you have unlocked are items in the inventory: use one to change into it.

**Extra options.** On the game's Options screen, Page Up and Page Down (or the pad's shoulder buttons) switch to the extra options page once you have finished the game: bullet adjustment, beginner difficulty once you have earned it, the life display and so on.

## Restored audio

The PC release cut the dialogue from two movies, Lisa's scene and the TV scene, and a sound from the ending. sh3_linux can play them back from mp3 files, but it does not ship them: they are Konami's audio. You need these, from wherever you got them (Steam006's PC Fix keeps them in `SH3FixData/Sounds`):

- `Lisa.mp3`: Lisa's scene
- `TV.mp3`: the TV scene
- `SH3_20016.mp3`: the ending sound (also set `EndingBetaSound = 1`)

They go in a folder named `sh3_linux_sounds` beside `sh3.exe`. `sh3_linux.sh` copies them there by itself if Steam006's files are in the game folder or in a backup it made. To do it by hand, I use Flatpak Bottles with a bottle named Silent-Hill-3, so in my case:

```
cd ~/.var/app/com.usebottles.bottles/data/bottles/bottles/Silent-Hill-3/drive_c/Program\ Files/Silent\ Hill\ 3
mkdir -p sh3_linux_sounds
cp _sh3_linux_backup/*/SH3FixData/Sounds/{Lisa,TV,SH3_20016}.mp3 sh3_linux_sounds/
```

It depends on your setup: a non-Flatpak Bottles keeps bottles in `~/.local/share/bottles/bottles/`, your bottle may have another name, and your mp3 files may be somewhere else. Point `cp` at wherever they are.

How it plays them: while one of the two movies runs, the game's own sound is muted and the mp3 plays in its place; when the movie ends or you skip it, the game's sound comes back. Steam006 muted the whole game from a separate program instead, so a crash in that scene could leave the game silent afterwards. `UnmuteAtStart = 1` repairs that if it happened to you. The `Restored audio:` lines in `sh3_linux.log` say what was found and played.

## Photo mode

Press F4 during play, or click both sticks (L3 and R3) on a pad. It opens anywhere Heather is free to move: not in menus, cutscenes or scripted events. The game stops, a panel opens at the top left, and the camera is yours. Press F4, Esc, B, or L3 and R3 again to go back to the game exactly where you left it.

The panel works with the mouse (click a row, click or hold its arrows), the arrow keys and Enter, or the D-pad and A:

| Row | What it does |
|---|---|
| Camera speed | How fast the camera flies |
| Field of view | Zoom, 10 to 110 degrees (the mouse wheel does it too) |
| Roll | Tilts the camera up to 45 degrees either way |
| Interface | Hides text, prompts, markers and the cursor. Fades and effects stay |
| Walls | Solid stops the camera at walls; Pass through flies through them |
| Time | Stopped, or Running to catch rain, fog and enemies moving. Heather still ignores your input |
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
| U, V, T, G | | Interface, Walls, Time, Grid |
| R or Backspace | View (Back) | Reset camera |
| F4 or Esc | B, or L3 + R3 | Leave photo mode |

Photos go to `sh3_linux_photos` beside `sh3.exe` as `sh3_<date>_<time>.png`, at the game's full screen size. The status line on the panel names each one when it is written. The camera stays within `Range` metres of where Heather stands, so it cannot wander off into parts of the map that are not loaded.

A few things to know:

- The game hears none of your keys, buttons or sticks while photo mode is open, and none until you let go of everything after leaving, so Esc does not also open the pause menu.
- Sound keeps playing while time is stopped.
- In exclusive full screen (`WindowMode = 0`) the game's gamma is set on the monitor, not in the picture, so a photo can look a little darker or brighter than the screen did. Borderless and window mode photos match the screen.
- Hiding Heather and depth-of-field are not there: both need more of the renderer worked out than this patch has.

## Saves

Every time the game writes a save, a copy goes to `sh3_linux_backup` inside the save folder, named after the save with the date and time added. The newest 10 copies of each file stay (`SaveBackups`). The log's `Saves:` line says where the save folder is.

To put one back, run the installer with `-s` and the same `-b`, `-c` or `-p -g` you installed with, with the game closed:

1. `./sh3_linux.sh -s`
2. It lists every backup, newest first, with its date and time. Type the number of the one you want.

The save it replaces is backed up first, so running `-s` again can undo a restore.

The saves themselves stay in the game's own format, so they keep working with the plain game. Steam006's unencrypted saves and its extra options unlock are not here: both need the save format changed, which stops old saves from loading.

## Uninstall

1. Run `./sh3_linux.sh -u` with the same `-b`, `-c` or `-p -g` you installed with.

It removes every file it placed, drops the `dinput8` override, and puts back the files it moved aside the first time. The backup folder stays until you delete it.

## Troubleshooting

- **Nothing changed in game.** Open `sh3_loader.log` beside `sh3.exe`. If it is missing, Wine did not load our `dinput8.dll`: check the bottle's DLL overrides list `dinput8` as native, then builtin. If it is there, it lists every plugin it loaded.
- **sh3_linux.log says another SH3 patch is installed.** Rerun `sh3_linux.sh`, which moves it aside, or remove the files the log names.
- **The picture is the wrong size or stretched.** Check the `Widescreen:` and `Display:` lines in `sh3_linux.log`. They give the size the device got and anything that did not go in. Try `WindowMode = 1` with a `Width` and `Height` to rule out the borderless window.
- **A line in sh3_linux.log says NOT FOUND or NOT SET.** That patch did not go in, usually because the `sh3.exe` is a different build. Send the log.
- **The camera does not take over.** Look for the `Camera:` lines in `sh3_linux.log`: anything NOT FOUND or NOT SET, and whether it says "driving the view". F2 may have turned it off.
- **No pad.** Check `sh3_loader.log` says `DirectInput: Xidi.32.dll`. If it says the system dinput8, `Xidi.32.dll` is missing from the game folder; rerun the script.
- **Silent footsteps or doors.** Check `SoundFixes = 1` and look for the `Sound:` lines in the log.
- **Photo mode does not open.** Read the `Photo mode:` lines in `sh3_linux.log`. It needs the camera hooks (`Camera:` lines with nothing NOT FOUND) and only opens during free play. "time cannot be stopped" means the frame timing hook is missing: the camera still works but the game keeps running.
- **A photo did not save.** The panel says so, and the log has a `Photo mode:` line. Check the game folder is writable.
- **No restored dialogue, or the scene's own audio plays as well.** Read the `Restored audio:` lines in `sh3_linux.log`. "not found" means the mp3 is not in `sh3_linux_sounds`. If both play at once, send the log: the mute did not reach the movie's sound.

## Reporting a bug

Open an issue at [github.com/NullAngst/Silent_Hill_Linux_Mods/issues](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues) with `sh3_linux.log` and `sh3_loader.log` attached, what you did, and what happened. Both logs sit beside `sh3.exe`. If the game crashed, attach the newest `sh3_linux_crash_<date-time>.dmp` too. Starting the game again keeps the crashed run's log as `sh3_linux.previous.log`, so send that one.

## Credits

- ThirteenAG and the WidescreenFixesPack contributors: SilentHill3.FusionFix (GPL-3.0) mapped most of the game code this patch changes. Its system, display and widescreen code is ported here, and its modern camera showed where the camera hooks in, with credit in each source file.
- Steam006, whose PC Fix showed which problems needed fixing, and where in `sh3.exe` some of its extras act. None of its code is used.
- minimp3 (CC0) decodes the restored audio; stb_image_write (public domain) writes the photo mode's PNGs.
- The banner, button icons and photo mode font are ours, drawn with the Anton, Cardo, DejaVu Sans and DejaVu Sans Mono fonts (all free licenses); `art/` has the scripts that draw them.
- Samuel Grossman's Xidi (BSD 3-Clause) for the pad, in ThirteenAG's fork (github.com/ThirteenAG/Xidi), which adds the effects and action mapping SH3 uses.
- MinHook (BSD 2-Clause) for the hooks.
- Polymega's SilentHillDatabase for the SH3 memory notes that pointed at the room number.
