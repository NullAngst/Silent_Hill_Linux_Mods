<p align="center"><img src="art/banner.png" alt="Silent Hill, Linux Friendly Mods for 2, 3 and 4" width="800"></p>

# Silent Hill Linux Mods

Mods that make Silent Hill 2, 3 and 4 play well on Linux, through Bottles, Heroic or Steam's Proton, and still run fine on Windows. Each game gets a modern over-the-shoulder camera and the fixes it needs, and one script sets the whole thing up for you.

Nothing here ships the games themselves. You bring your own copy.

## The games

| Game | What you get | Set it up |
|---|---|---|
| **Silent Hill 2** (Enhanced Edition) | An over-the-shoulder camera behind James, with mouse and right stick look, aiming at what you look at, and the game's own camera kept for cutscenes and menus; a minimap, a photo mode and save backups | [Silent_Hill_2_EE](Silent_Hill_2_EE/) |
| **Silent Hill 3** | A full patch: steady 60 FPS, widescreen at any resolution, borderless window, working sound and pads under Wine, an over-the-shoulder camera, sharper effects, a minimap, a photo mode, save backups, cheats, restored dialogue and English text fixes | [Silent_Hill_3](Silent_Hill_3/) |
| **Silent Hill 4: The Room** (GOG) | Analog sticks again (walk or run by how far you push), rumble, any XInput pad, an over-the-shoulder camera outside the apartment, a minimap, a photo mode and save backups | [Silent_Hill_4](Silent_Hill_4/) |

## Getting started

The easy way is **[SHLM-Manager](gui/README.md)**, a small app with a tab for each game: it finds your games, installs and updates the mods, edits their settings and restores save backups. Download `SHLM-Manager-x86_64.AppImage` from the releases page, make it runnable and start it.

Or with the scripts, the way SHLM-Manager does it underneath:

1. Open your game's folder above and follow its `SETUP_GAME.md`. It walks you through one script, `sh2_linux.sh`, `sh3_linux.sh` or `sh4_linux.sh`, which installs everything.
2. Play. Each game's `README.md` lists the controls and settings.
3. To update later, run that game's update script on the game folder, for example `./sh3_update.sh "/path/to/Silent Hill 3"`. It only touches the mod and keeps your settings.

Every script and zip is on the [releases page](https://github.com/NullAngst/Silent_Hill_Linux_Mods/releases).

## What you need

- **Bottles:** Flatpak ([flathub.org/en/setup](https://flathub.org/en/setup)) and Bottles ([com.usebottles.bottles on Flathub](https://flathub.org/apps/com.usebottles.bottles)). Flatseal ([com.github.tchx84.Flatseal](https://flathub.org/apps/com.github.tchx84.Flatseal)) lets Bottles see the folder your game files are in.
- **Or Heroic**, for the GOG release of Silent Hill 4, with the game installed through it.
- **Or Steam with Proton**, the Steam Deck included, running the game as a non-Steam game.
- Your own copy of the game.

I play on Kubuntu with an AMD card, using the Flatpak build of Bottles and Heroic. For more on Silent Hill under Linux in general, see the [Silent Hill on Linux guide](https://borked.it/docs/linux/silent-hill.md).

## Something wrong?

Each game's README has a troubleshooting section. If that does not sort it, [open an issue](https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues) with the log files it names attached.

## Credits

- The Silent Hill 2 Enhancements team (elishacloud and contributors): the SH2EE plugin loader and the address patterns the SH2 camera reuses (zlib license).
- ThirteenAG and the WidescreenFixesPack contributors: SilentHill3.FusionFix and SilentHill4.FusionFix (GPL-3.0), whose work on the games' code these mods build on, with credit in each source file.
- Samuel Grossman's Xidi (BSD-3-Clause), in ThirteenAG's fork, for pads in SH3 and SH4.
- Tsuda Kageyu's MinHook (BSD-2-Clause).
- Polymega's SilentHillDatabase, for the SH3 memory notes.
- Steam006, whose SH3 PC Fix showed what the game needed. None of its code is used.

## For contributors

### Building

Everything cross-compiles on Linux. No Windows machine or Visual Studio is needed.

1. Install MinGW-w64, CMake and Ninja. On Debian or Ubuntu: `sudo apt install mingw-w64 cmake ninja-build`, or whichever package manager your distro uses.
2. `cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake`
3. `cmake --build build`
4. `bash tools/check_exports.sh build` to confirm each plugin exports what its loader calls and imports nothing Wine handles badly.

The plugins land in `build/`, for example `build/Silent_Hill_3/sh3_linux.asi`. MinHook, minimp3 and stb are fetched from their default branches at configure time, so the first configure needs internet. [maintenance.md](maintenance.md) has the regular checks, [CHANGELOG.md](CHANGELOG.md) the history.

### Making a release

GitHub Actions builds the release files. It never builds on a tag push; you start it by hand on a tag you made.

1. Go to Releases and click Draft a new release.
2. Create a new tag there, like `v1.2.0`, fill in the notes, and publish the release.
3. Go to Actions and click the build workflow.
4. Click Run workflow, pick that tag under "Use workflow from", and run it.

The workflow builds from that tag and attaches every game's zip, setup script and update script to the release: `SH2EE_OTS_Camera.zip`, `sh2_linux.sh`, `sh2_update.sh`, `SH3_Linux_Modernization.zip`, `sh3_linux.sh`, `sh3_update.sh`, `SH4_Linux_Modernization.zip`, `sh4_linux.sh` and `sh4_update.sh`, plus SHLM-Manager as `SHLM-Manager-x86_64.AppImage`. The scripts download from the newest release, so a change merged to main reaches players only once a release is made from it. Run it on a branch and it stops with an error; run it on a tag with no release and it tells you to make the release first. Rerunning on the same tag replaces the files.

Versions bump the minor number every release: v1.1.0, v1.2.0, v1.3.0. No patch releases.

## License

GPL-3.0, see [LICENSE](LICENSE). Konami's files and any closed-source mod files never go in this repo or its releases.
