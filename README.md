# Silent_Hill_Linux_Mods

Silent Hill mods built to run on Linux through Bottles first, and still fine on Windows.

Every mod here loads through a path Wine already handles well: no Direct3D 12 layers, no Windows toast notifications, no 64-bit helper processes, no MCI audio, and no extra proxy DLL when an existing loader can do the job.

## Mods

| Mod | Game | Folder | What it does | Status |
|---|---|---|---|---|
| SH2EE OTS Camera | Silent Hill 2 Enhanced Edition | [Silent_Hill_2_EE](Silent_Hill_2_EE/) | Over-the-shoulder camera, loaded by SH2EE's own plugin loader | First testable build. Runs on `sh2pc.exe` v1.0, not yet confirmed in game. No collision or aim framing yet, see [RE_NOTES.md](Silent_Hill_2_EE/src/RE_NOTES.md) |
| SH3 Linux Modernization | Silent Hill 3 | Silent_Hill_3 | One-command Bottles setup with ThirteenAG's SilentHill3.FusionFix plus a small companion plugin | Planned |

## Prerequisites

Every mod here assumes the same base:

- Flatpak: [flathub.org/en/setup](https://flathub.org/en/setup)
- Bottles: [com.usebottles.bottles on Flathub](https://flathub.org/apps/com.usebottles.bottles)
- Flatseal, to let Bottles see the folder your game files are in: [com.github.tchx84.Flatseal on Flathub](https://flathub.org/apps/com.github.tchx84.Flatseal)
- Your own copy of the game. Nothing here downloads or ships game files.

I run the Flatpak build of Bottles on Kubuntu with an AMD card. The native Bottles package works too, it just keeps its bottles in a different folder.

The general Silent Hill on Linux guide covers every game in the series: [borked.it/docs/linux/silent-hill.md](https://borked.it/docs/linux/silent-hill.md)

## Pick your game

1. Read the game folder's `SETUP_GAME.md` first. It gets the game itself running in a bottle.
2. Then that folder's `README.md`, which installs and explains the mod.

- Silent Hill 2: [SETUP_GAME.md](Silent_Hill_2_EE/SETUP_GAME.md), then [README.md](Silent_Hill_2_EE/README.md)

## Building

Everything cross-compiles on Linux. No Windows machine or Visual Studio is needed.

1. Install MinGW-w64, CMake and Ninja. On Debian or Ubuntu: `sudo apt install mingw-w64 cmake ninja-build`, or whichever package manager your distro uses.
2. `cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake`
3. `cmake --build build`
4. `bash tools/check_exports.sh build` to confirm each plugin exports what its loader calls and imports nothing Wine handles badly.

The plugins land in `build/`, for example `build/Silent_Hill_2_EE/sh2_ots.asi`. MinHook is fetched from its default branch at configure time, so the first configure needs internet.

## Making a release

GitHub Actions builds the zips. It never builds on a tag push; you start it by hand on a tag you made.

1. Go to Releases and click Draft a new release.
2. Create a new tag there, like `v0.2.0`, fill in the notes, and publish the release.
3. Go to Actions and click the build workflow.
4. Click Run workflow, pick that tag under "Use workflow from", and run it.

The workflow builds from that tag and attaches `SH2EE_OTS_Camera.zip` (and later `SH3_Linux_Modernization.zip`) to the release you just made. Run it on a branch and it stops with an error; run it on a tag with no release and it tells you to make the release first. Rerunning on the same tag replaces the files.

Versions bump the minor number every release: v0.1.0, v0.2.0, v0.3.0. No patch releases.

## Credits

- Silent Hill 2 Enhancements team (elishacloud and contributors): the SH2EE plugin loader, version detection and the address patterns `sh2_ots` reuses (zlib license).
- ThirteenAG and the WidescreenFixesPack contributors: the SilentHill3.FusionFix modern camera that `sh2_ots` follows in design (GPL-3.0).
- Tsuda Kageyu: MinHook (BSD-2-Clause).
- Xidi by Samuel Grossman, which ships inside FusionFix (BSD-3-Clause).

## License

GPL-3.0, see [LICENSE](LICENSE). Konami's files, Steam006's files and any other closed-source mod files never go in this repo or its releases.
