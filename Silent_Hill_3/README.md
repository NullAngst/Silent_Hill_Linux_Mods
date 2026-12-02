# sh3_linux: Silent Hill 3 patched for Linux

sh3_linux is one patch of our own for the PC version of Silent Hill 3, built to run well under Wine in Bottles and still fine on Windows. It replaces both Steam006's PC Fix and SilentHill3.FusionFix.

It lands in phases. This is phase 1: the game starts, paces and sounds right, and installs with one script. Display and widescreen, the over-the-shoulder camera, quality settings and Steam006's extras follow. [PLAN.md](PLAN.md) lists every feature of both old patches and where each one stands.

Install it with [SETUP_GAME.md](SETUP_GAME.md). That runs `sh3_linux.sh`, which does everything below for you.

## What phase 1 does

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

Resolution still comes from the game's own launcher, `SH3Config.exe`, until phase 1b.

## Settings

`scripts/sh3_linux.ini`, beside `sh3_linux.asi`. The installer never overwrites it once it exists.

| Section | Key | Default | What it does |
|---|---|---|---|
| Fixes | FPSLimit | 60 | 60 or 30, the game's own rates. Other limits arrive with phase 1b |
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
- **A line in sh3_linux.log says NOT FOUND or NOT SET.** That patch did not go in, usually because the `sh3.exe` is a different build. Send the log.
- **No pad.** Check `sh3_loader.log` says `DirectInput: Xidi.32.dll`. If it says the system dinput8, `Xidi.32.dll` is missing from the game folder; rerun the script.
- **Silent footsteps or doors.** Check `SoundFixes = 1` and look for the `Sound:` lines in the log.

## Reporting a bug

Open an issue at [github.com/NullAngst/Silent_Hill_Linux_Mods/issues](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues) with `sh3_linux.log` and `sh3_loader.log` attached, what you did, and what happened. Both logs sit beside `sh3.exe`.

## Credits

- ThirteenAG and the WidescreenFixesPack contributors: SilentHill3.FusionFix (GPL-3.0) mapped most of the game code this patch changes, and its system fixes are ported here with credit in each source file.
- Steam006, whose PC Fix showed which problems needed fixing. None of its code is used.
- Samuel Grossman's Xidi (BSD 3-Clause) for the pad, in ThirteenAG's fork (github.com/ThirteenAG/Xidi), which adds the effects and action mapping SH3 uses.
- MinHook (BSD 2-Clause) for the hooks.
- Polymega's SilentHillDatabase for the SH3 memory notes that pointed at the room number.
