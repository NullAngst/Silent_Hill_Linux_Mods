# Setting up Silent Hill 3 in Bottles

This gets Silent Hill 3 into a Bottles bottle on Linux with the sh3_linux patch, using one script. It links everything you need except the game itself.

When you are done here, [README.md](README.md) explains what the patch does, its settings, and how to report a problem.

## Where the game files come from

Nothing here ships or downloads the game. `sh3_linux.sh` gets your own copy in one of three ways:

- **Copied into a bottle:** `-g` points at the folder holding your `sh3.exe`. The script makes the bottle if it does not exist and copies that folder into it. It copies once: run it again and it uses the copy in the bottle, so the saves you made since stay.
- **Already in a bottle:** you installed the game into a bottle yourself. Leave out `-g` and name the bottle with `-b` (or point `-c` at its `drive_c`); the script finds `sh3.exe` inside it. With no game in the bottle and no `-g`, it asks for the folder and copies it in.
- **In place, for Steam and Proton:** `-p -g` uses the folder where it is and copies nothing.

## Prerequisites

- Flatpak: [flathub.org/en/setup](https://flathub.org/en/setup)
- Bottles: [com.usebottles.bottles on Flathub](https://flathub.org/apps/com.usebottles.bottles)
- Your Silent Hill 3 PC files: a folder holding `sh3.exe` and a `data` folder. Use the plain (no-DVD) `sh3.exe`, since the disc one is wrapped in SecuROM, which neither Wine nor the patch can see through.
- `curl` and `unzip`, which most distros ship. If not: `sudo apt install curl unzip`, or whichever package manager your distro uses.

The Silent Hill on Linux guide covers where to get the PC files and more background: [borked.it/docs/linux/silent-hill.md](https://borked.it/docs/linux/silent-hill.md)

## Steps

1. Install Flatpak, then Bottles from the links above, and open Bottles once so it finishes its first-run setup.
2. Download `sh3_linux.sh` from this repo's releases: [github.com/NullAngst/Silent_Hill_Linux_Mods/releases](https://github.com/NullAngst/Silent_Hill_Linux_Mods/releases).
3. Make it runnable: `chmod +x sh3_linux.sh`
4. Run it, pointing `-g` at your game folder, since that copies the game into a new bottle: `./sh3_linux.sh -g ~/Games/Silent\ Hill\ 3`. I keep mine in `~/Games`, so in my case that is the path. Use whichever folder yours is in.
4.5. Already have the game in a bottle? Leave out `-g` and name the bottle instead: `./sh3_linux.sh -b "Silent-Hill-3"` or whatever it is called in Bottles. The script finds `sh3.exe` inside it.
5. Answer the questions it asks, or add `-y` to take the defaults. It finds or creates the bottle, moves other SH3 patches into a backup folder, downloads the patch and Xidi, sets the one DLL override, and adds shortcuts.
6. Open Bottles, pick the bottle, and run the "Silent Hill 3" shortcut. The game starts borderless at your desktop's resolution.
6.5. Want a window or a set size instead? Edit `scripts/sh3_linux.ini` in the game folder, `[Display]` section. The README lists every setting.

Now Silent Hill 3 runs in its own bottle with sh3_linux loaded, a pad works through Xidi, and `sh3_linux.log` beside `sh3.exe` says what the patch found.

## Steam and Proton instead (Steam Deck too)

1. Put the game files in a folder of your own, outside any bottle. I keep mine in `~/Games/Silent Hill 3`, so that is my path in the next step; use yours.
2. Run `./sh3_linux.sh -p -g ~/Games/Silent\ Hill\ 3`. With `-p` the script installs into that folder where it is, and skips everything about Bottles.
3. Do the three things it prints at the end: add `sh3.exe` to Steam as a non-Steam game, force Proton Experimental (or GE-Proton) in its Compatibility settings, and paste `WINEDLLOVERRIDES="dinput8=n,b" %command%` into its launch options. WITHOUT THAT LAUNCH OPTION THE PATCH NEVER LOADS.
4. Start it from Steam.

Updates and `-u` work the same way, with `-p -g` and the same folder.

## What the script changes

- Moves Steam006's PC Fix, FusionFix, sh3proxy and other DLL loaders out of the game folder into `_sh3_linux_backup/<date-time>/`. Nothing is deleted.
- Puts `dinput8.dll`, `Xidi.32.dll`, `Xidi.ini` and `scripts/sh3_linux.asi` with `scripts/sh3_linux.ini` into the game folder. Your `sh3_linux.ini` and `Xidi.ini` are kept on later runs.
- Sets `dinput8` to native, then builtin, since that is how Wine picks our loader over its own.
- Writes the game's install paths to the bottle's registry, since `SH3Config.exe` reads them.
- Writes `_sh3_linux_manifest.txt` in the game folder, which `-u` reads to undo all of it.

THE GAME MUST BE THE PLAIN sh3.exe. The SecuROM disc exe starts encrypted, so the patch finds none of the code it needs.

## All options

```
./sh3_linux.sh [-b "Bottle Name"] [-c /path/to/drive_c] [-g /path/to/game]
               [-p] [-r dxvk|wined3d] [-z patch.zip] [-x xidi.zip]
               [-s] [-u] [-y] [-h]
```

- `-b` bottle name, default `Silent Hill 3`. Created if it does not exist.
- `-c` the bottle's `drive_c` folder, if the script cannot find the bottle by name.
- `-g` the game folder to copy into `drive_c/Program Files/Silent Hill 3/`. A folder already inside the bottle's `drive_c` is used where it is.
- `-p` Steam and Proton: install into the `-g` folder itself, no bottle; prints the Steam launch options.
- `-r` renderer for a new bottle: `dxvk` (default) or `wined3d`.
- `-z` install from a local `SH3_Linux_Modernization.zip` instead of the latest release.
- `-x` install Xidi from a local `Xidi.zip` from [ThirteenAG's Xidi releases](https://github.com/ThirteenAG/Xidi/releases) instead of downloading it.
- `-s` restore a save: lists the backups the patch made of your saves, newest first, and puts back the one you pick.
- `-S NAME` restore the backup with that file name (as in `savedata/sh3_linux_backup`) without asking; SHLM-Manager uses this.
- `-u` uninstall: removes what the manifest lists, puts the first backup back, drops the override.
- `-y` no questions, take the defaults.

## Updating

`sh3_update.sh` (in the releases, beside `sh3_linux.sh`) updates an install that `sh3_linux.sh` already set up, and touches nothing else:

```
./sh3_update.sh "$HOME/.var/app/com.usebottles.bottles/data/bottles/bottles/Silent-Hill-3/drive_c/Program Files/Silent Hill 3"
```

That is my bottle's game folder; give yours, in quotes since it has spaces. It downloads the newest patch and the newest Xidi, keeps `scripts/sh3_linux.ini` and `Xidi.ini` as they are, and puts the newest examples beside them as `.new`, so new settings are easy to spot. Rerunning `sh3_linux.sh` the same way as the first time also works.

## Notes

- Bottles names the folder after the bottle with spaces swapped for hyphens, so a bottle called `Silent Hill 3` lives in `~/.var/app/com.usebottles.bottles/data/bottles/bottles/Silent-Hill-3/` with Flatpak Bottles. The native package uses `~/.local/share/bottles/bottles/` instead.
- The SH3 Definitive Edition files can stay in the folder. They run from their own `SH3_Definitive.exe` and do not touch `sh3.exe`.
- No Flatseal step is needed. The script copies the game from outside the sandbox into the bottle's own folder, which Bottles can always see.
