# Silent_Hill_Linux_Mods

Silent Hill mods built to run on Linux through Bottles or Steam's Proton first, and still fine on Windows. Each game has one script that sets up the game, its fixes and the mod, and one that updates the mod.

Every mod here loads through a path Wine already handles well: no Direct3D 12 layers, no Windows toast notifications, no 64-bit helper processes, no MCI audio. SH2 uses SH2EE's own plugin loader; SH3 and SH4 have none, so their patches bring a small one.

## Mods

| Mod | Game | Folder | What it does | Status |
|---|---|---|---|---|
| SH2EE OTS Camera | Silent Hill 2 Enhanced Edition | [Silent_Hill_2_EE](Silent_Hill_2_EE/) | Over-the-shoulder camera, loaded by SH2EE's own plugin loader | Working on `sh2pc.exe` v1.0, confirmed in game: framing, collision, aim framing, auto-aim, glue. v1.1 and the Director's Cut untested |
| sh3_linux | Silent Hill 3 | [Silent_Hill_3](Silent_Hill_3/) | Our own SH3 patch, replacing Steam006's PC Fix and FusionFix, set up in Bottles or Proton by one script | Phases 1 to 3 confirmed in game: loader, pacing, sound, installer, widescreen, camera, quality, sticks. Phase 4 (Steam006's extras: text fixes, cheats, restored audio, save backups, rumble, button icons) built, in testing. Phase 5 (photo mode, Steam and Proton install, save restore) built, untested. See [PLAN.md](Silent_Hill_3/PLAN.md) |
| sh4_linux | Silent Hill 4: The Room (GOG) | [Silent_Hill_4](Silent_Hill_4/) | Our own SH4 patch for the GOG release: analog sticks, rumble through Xidi, an over-the-shoulder camera outside the apartment, set up in Heroic, Bottles or Steam by one script | Built, not yet tested in game; widescreen, picture and sound get in-game checks first. See [PLAN.md](Silent_Hill_4/PLAN.md) |

## Prerequisites

Every mod here assumes one of two bases:

- **Bottles:** Flatpak ([flathub.org/en/setup](https://flathub.org/en/setup)), Bottles ([com.usebottles.bottles on Flathub](https://flathub.org/apps/com.usebottles.bottles)), and Flatseal to let Bottles see the folder your game files are in ([com.github.tchx84.Flatseal on Flathub](https://flathub.org/apps/com.github.tchx84.Flatseal)).
- **Steam and Proton,** the Steam Deck included: Steam with Proton Experimental or GE-Proton. The game runs as a non-Steam game, and each script's `-p` option sets it up and prints the launch options to paste.
- **Heroic** (for GOG games, SH4 here): Heroic with the game installed through it. The SH4 script's `-p` installs into that folder and prints the one setting to add in Heroic.
- Either way, your own copy of the game. Nothing here downloads or ships game files.

I run the Flatpak build of Bottles on Kubuntu with an AMD card. The native Bottles package works too, it just keeps its bottles in a different folder.

The general Silent Hill on Linux guide covers every game in the series: [borked.it/docs/linux/silent-hill.md](https://borked.it/docs/linux/silent-hill.md)

## Pick your game

1. Read the game folder's `SETUP_GAME.md` first. Its script (`sh2_linux.sh`, `sh3_linux.sh` or `sh4_linux.sh`) gets the game, its fixes and the mod running in one go. Each game also has an update script (`sh2_update.sh`, `sh3_update.sh`, `sh4_update.sh`) that takes the game folder and updates the mod in it, nothing else.
2. Then that folder's `README.md`, which installs and explains the mod.

- Silent Hill 2: [SETUP_GAME.md](Silent_Hill_2_EE/SETUP_GAME.md), then [README.md](Silent_Hill_2_EE/README.md)
- Silent Hill 3: [SETUP_GAME.md](Silent_Hill_3/SETUP_GAME.md), then [README.md](Silent_Hill_3/README.md)
- Silent Hill 4: [SETUP_GAME.md](Silent_Hill_4/SETUP_GAME.md), then [README.md](Silent_Hill_4/README.md)

## Building

Everything cross-compiles on Linux. No Windows machine or Visual Studio is needed.

1. Install MinGW-w64, CMake and Ninja. On Debian or Ubuntu: `sudo apt install mingw-w64 cmake ninja-build`, or whichever package manager your distro uses.
2. `cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake`
3. `cmake --build build`
4. `bash tools/check_exports.sh build` to confirm each plugin exports what its loader calls and imports nothing Wine handles badly.

The plugins land in `build/`, for example `build/Silent_Hill_2_EE/sh2_ots.asi`, `build/Silent_Hill_3/sh3_linux.asi` and the SH3 loader `build/Silent_Hill_3/dinput8.dll`. MinHook is fetched from its default branch at configure time, so the first configure needs internet.

## Making a release

GitHub Actions builds the zips. It never builds on a tag push; you start it by hand on a tag you made.

1. Go to Releases and click Draft a new release.
2. Create a new tag there, like `v0.2.0`, fill in the notes, and publish the release.
3. Go to Actions and click the build workflow.
4. Click Run workflow, pick that tag under "Use workflow from", and run it.

The workflow builds from that tag and attaches every game's zip, setup script and update script to the release you just made: `SH2EE_OTS_Camera.zip`, `sh2_linux.sh`, `sh2_update.sh`, `SH3_Linux_Modernization.zip`, `sh3_linux.sh`, `sh3_update.sh`, `SH4_Linux_Modernization.zip`, `sh4_linux.sh` and `sh4_update.sh`. The scripts download from the newest release, so a change merged to main reaches players only once a release is made from it. Run it on a branch and it stops with an error; run it on a tag with no release and it tells you to make the release first. Rerunning on the same tag replaces the files.

Versions bump the minor number every release: v0.1.0, v0.2.0, v0.3.0. No patch releases.

## Credits

- Silent Hill 2 Enhancements team (elishacloud and contributors): the SH2EE plugin loader, version detection and the address patterns `sh2_ots` reuses (zlib license).
- ThirteenAG and the WidescreenFixesPack contributors: SilentHill3.FusionFix (GPL-3.0), whose modern camera `sh2_ots` follows in design and whose SH3 code `sh3_linux` ports, with credit in each source file.
- Tsuda Kageyu: MinHook (BSD-2-Clause).
- Xidi by Samuel Grossman (BSD-3-Clause), in ThirteenAG's fork, which `sh3_linux.sh` downloads for pad support.
- Polymega's SilentHillDatabase, for the SH3 memory notes.
- Steam006, whose PC Fix showed what SH3 needed. None of its code is used.

## License

GPL-3.0, see [LICENSE](LICENSE). Konami's files, Steam006's files and any other closed-source mod files never go in this repo or its releases.
