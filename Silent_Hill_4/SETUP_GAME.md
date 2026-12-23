# Setting up Silent Hill 4 on Linux

This puts the sh4_linux patch into your GOG copy of Silent Hill 4: The Room, in a Bottles bottle, or in place where Steam (Proton) or Heroic runs it. One script does it. It is made for the GOG release, version 1.0 v7 (December 2025); other builds are untested.

When you are done here, [README.md](README.md) explains what the patch does and its settings.

## Where the game files come from

Nothing here ships or downloads the game. `sh4_linux.sh` gets your own GOG copy in one of three ways:

- **In place, for Heroic or Steam:** `-p -g` uses the folder where it is and copies nothing. Most GOG players on Linux are here, through Heroic.
- **Copied into a bottle:** `-g` points at the folder holding `SILENT HILL 4.exe`. The script makes the bottle if it does not exist and copies that folder into it. It copies once: run it again and it uses the copy in the bottle, so the saves you made since stay.
- **Already in a bottle:** you ran GOG's installer in a bottle yourself. Leave out `-g` and name the bottle with `-b` (or point `-c` at its `drive_c`). With no game in the bottle and no `-g`, the script asks for the folder and copies it in.

A copied folder has no GOG registry entries; the patch answers for them, so the game still starts.

## Prerequisites

- Your GOG copy of Silent Hill 4: a folder holding `SILENT HILL 4.exe`, `data`, and GOG's `d3d8.dll` and `dshow.dll`.
- For Heroic: Heroic with the game installed. For Bottles: Flatpak and Bottles ([com.usebottles.bottles on Flathub](https://flathub.org/apps/com.usebottles.bottles)). For Steam: Steam with Proton Experimental or GE-Proton.
- `curl` and `unzip`, which most distros ship. If not: `sudo apt install curl unzip`, or whichever package manager your distro uses.

## Heroic (or Steam)

1. Download `sh4_linux.sh` from this repo's releases: [github.com/NullAngst/Silent_Hill_Linux_Mods/releases](https://github.com/NullAngst/Silent_Hill_Linux_Mods/releases).
2. Make it runnable: `chmod +x sh4_linux.sh`
3. Run it on the game folder: `./sh4_linux.sh -p -g ~/Games/Heroic/Silent\ Hill\ 4`. That is where Heroic put mine; use wherever yours is.
4. Add the one setting it prints. In Heroic: the game's Settings > Advanced > Environment Variables, `WINEDLLOVERRIDES` = `dinput8,d3d8=n,b`. In Steam: launch options `WINEDLLOVERRIDES="dinput8,d3d8=n,b" %command%`. WITHOUT IT THE PATCH NEVER LOADS, and Wine skips GOG's graphics wrapper too.
5. Start the game as usual.

## Bottles

1. Steps 1 and 2 above.
2. Run `./sh4_linux.sh -g ~/Games/Silent\ Hill\ 4` to copy the game into a new bottle, or `./sh4_linux.sh -b "Bottle Name"` for a bottle that already has it.
3. Open Bottles, pick the bottle, and run the "Silent Hill 4" shortcut. The script set the two DLL overrides already.

## What the script changes

- Moves GOG's `dinput8.dll` (its controller wrapper) into `_sh4_linux_backup`, and puts this repo's loader in its place, with `scripts/sh4_linux.asi`, `scripts/sh4_linux.ini`, `Xidi.32.dll` (ThirteenAG's fork, newest build) and our `Xidi.ini`.
- Leaves GOG's `d3d8.dll` (graphics) and `dshow.dll` (movies) alone: the game uses them.
- Moves other SH4 patches (Steam006's PC Fix, FusionFix, the Widescreen Fix, other DLL loaders) into the backup folder too.
- In Bottles: sets `dinput8` and `d3d8` to native, then builtin, and adds the shortcuts.
- Writes `_sh4_linux_manifest.txt`, so `-u` removes exactly what it placed and puts GOG's `dinput8.dll` back.

## Updating

`sh4_update.sh` updates an install `sh4_linux.sh` already set up, and touches nothing else:

```
./sh4_update.sh ~/Games/Heroic/Silent\ Hill\ 4
```

It downloads the newest patch and Xidi, keeps your `scripts/sh4_linux.ini` and `Xidi.ini`, and puts the newest examples beside them as `.new`.

## All options

```
-b NAME   bottle name (default: "Silent Hill 4"); created if missing
-c PATH   the bottle's drive_c folder, when the script cannot find the bottle
-g PATH   folder holding "SILENT HILL 4.exe" and data/ (one already inside the bottle is used
          where it is); with -p, the folder Steam or Heroic runs
-p        in place, for Steam (Proton) or Heroic
-r NAME   renderer for a new bottle: dxvk (default) or wined3d
-z PATH   install from a local SH4_Linux_Modernization.zip
-x PATH   install Xidi from a local Xidi.zip
-s        put back a save backup (README, Saves)
-S NAME   put back the backup with that file name, without asking
-u        uninstall, and put GOG's dinput8.dll back
-y        no prompts, take the defaults
-h        help
```

## Notes

- With GOG's controller wrapper set aside, pads go through Xidi, which works with anything XInput: Xbox pads, and anything Steam Input or Wine presents as one. GOG's list of supported pads no longer applies.
- `SH4Config.exe` still sets the controls. Our `Xidi.ini` gives the same button numbers GOG's wrapper did, so GOG's `input.ini` works as it is.
