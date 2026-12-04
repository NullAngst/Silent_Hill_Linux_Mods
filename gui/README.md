# SHLM-Manager

A small app for installing, updating and setting up the Silent Hill Linux Mods without a terminal. It has a tab for each game: point it at your game, press Install, and change the mod's settings in a form. Linux only.

It runs the same scripts the READMEs describe (`sh2_linux.sh`, `sh3_update.sh` and the rest) with the right options, and shows what they print. Anything it does, the scripts can do by hand too.

## What you need

- A 64-bit Linux desktop. KDE, GNOME and the rest all work, on Wayland or X11.
- `curl` and `unzip`, which the scripts use. Most distros have both.
- For games in Bottles: Bottles from Flathub. For Heroic or Steam games: the game installed there.
- Your own copy of the game.

## Install

1. Download `SHLM-Manager-x86_64.AppImage` from the [releases page](https://github.com/NullAngst/Silent_Hill_Linux_Mods/releases).
2. Make it runnable: `chmod +x SHLM-Manager-x86_64.AppImage`, or tick "Allow executing file as program" in its file properties.
3. Run it.

If it does not start and says something about FUSE, your system lacks libfuse2. Install it (`sudo apt install libfuse2`, or whichever your package manager calls it), or run it with `--appimage-extract-and-run` on the end.

## Using it

Each game's tab, from the top:

1. **Game folder.** On first start it looks in Bottles, Heroic, Steam and `~/Games` and fills in what it finds. Find looks again and lists every copy; Browse picks a folder yourself. The line under it says whether the game is in a Bottles bottle and whether the mod is installed, and which version.
2. **Install.** For a game already in a Bottles bottle, it installs there. Anywhere else (Heroic, Steam, another prefix), it asks: install in that folder, or copy the game into a new Bottles bottle first. The script's output appears under Output, including anything you still need to do in Heroic or Steam.
3. **Update.** Puts the newest release in place and keeps your settings. When a newer release is out, the status line says so and Update turns red.
4. **Uninstall.** Takes the mod out and puts back the files it replaced. Your saves, photos and backups stay.
5. **Settings.** Every option in the mod's ini, grouped like the file, with its own explanation under it. Save writes only what you changed and keeps the file's comments and layout. Reset to defaults fills in the mod's defaults; nothing is written until you save. Open the file opens the ini in your text editor if you would rather.
6. **Save backups.** Every backup the mod made, newest first. Pick one and press Restore, with the game closed. The save it replaces is kept as a backup too.
7. **Game folder, Photos, Log** open those in your file manager or text editor. **Clear minimap** forgets the rooms the minimap remembers.
8. **Debug logging** makes the mod write much more to its log: state changes, what it looked up, camera and minimap decisions, how long things took. It sets `Debug = 1` under `[Log]` in the mod's settings and takes effect the next time the game starts. Leave it off for everyday play.
9. **Download logs** saves a zip to your Downloads folder (your home folder if there is none) with the logs, the settings, the install record and the newest crash report, named after the game, the mod's version and the time, like `sh3-v1.4.0-1764850000.zip`. Attach it to an [issue](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues). The logs name your folders, so look through it first if that matters to you.

At the top: the theme (Fog is dark, Mist is light) and Check for updates, which also runs once at start. When a newer SHLM-Manager is out it tells you and links to the release page; download the new AppImage and use it in place of the old one.

It does not start the games. Use Bottles, Heroic or Steam as usual.

## Troubleshooting

- **The script stopped with an error.** The last lines under Output say why; they are the same messages the script gives in a terminal, and the game's SETUP_GAME.md explains them.
- **It did not find my game.** Use Browse and pick the folder holding the game's exe (`sh2pc.exe`, `sh3.exe` or `SILENT HILL 4.exe`).
- **Settings say to install first.** The form needs the mod's ini, which the install puts in place.
- **Bottles cannot see my game files.** Flatpak Bottles only sees some folders. Give it access to yours with Flatseal, then install again.

## Running it from source

With Python 3 and PyQt6 (`pip install PyQt6`): `cd gui && python3 -m shlm_manager`. It uses the scripts and files from the checkout.

To build the AppImage yourself: `bash gui/build_appimage.sh v1.4.0 dist`, which installs PyInstaller with pip if needed and fetches appimagetool. The build workflow does the same on every release.
