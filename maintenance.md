# Maintenance

A checklist for every couple of months, so the mods keep working as SH2EE, Xidi, Bottles and Wine move on. It takes about an evening with both games installed.

## Prerequisites

- The repo cloned, and the build tools from the README's Building section.
- SH2 with SH2EE in a bottle (Silent_Hill_2_EE/SETUP_GAME.md), and SH3 with sh3_linux in a bottle (Silent_Hill_3/SETUP_GAME.md).
- `shellcheck` installed.

## Checklist

1. Pull the latest main and build: `cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake && cmake --build build`.
2. Run `bash tools/check_exports.sh build`. It fails if a plugin lost an export or picked up an import Wine handles badly.
3. Run the logic tests, the same five the check job runs: `g++ -std=c++20 -O2 -I common tests/camera_test.cpp common/camera.cpp -o camera_test && ./camera_test`, then `g++ -std=c++20 -O2 -I common tests/freecam_test.cpp common/freecam.cpp common/camera.cpp -o freecam_test && ./freecam_test`, then `g++ -std=c++20 -O2 -I common tests/sha256_test.cpp common/sha256.cpp -o sha256_test && ./sha256_test`, then `g++ -std=c++20 -O2 -I common -I Silent_Hill_3/src Silent_Hill_3/tests/logic_test.cpp Silent_Hill_3/src/logic.cpp common/camera.cpp -o sh3_logic_test && ./sh3_logic_test`, then `g++ -std=c++20 -O2 -I Silent_Hill_3/src Silent_Hill_3/tests/text_test.cpp Silent_Hill_3/src/text.cpp -o sh3_text_test && ./sh3_text_test`.
4. Run `find . -name '*.sh' -not -path './build/*' -exec shellcheck {} +` and fix anything it flags.
5. Read SH2EE's release notes since the last pass, at [enhanced.townofsilenthill.com/SH2](https://enhanced.townofsilenthill.com/SH2) and the SH2EE GitHub releases. Look for changes to `d3d8.ini`, the `[Plugins]` section, the ASI loader in `Common/LoadModules.cpp`, or the list of supported executables.
6. Update SH2EE in the bottle, launch SH2 with the camera, play a few minutes, and read `sh2_ots.log`. Every address should say found. A FAILED line means a pattern no longer matches: re-find it with the steps in `Silent_Hill_2_EE/src/RE_NOTES.md`.
7. Download `https://github.com/ThirteenAG/Xidi/releases/download/latest/Xidi.zip` and check it still holds a `Win32/Xidi.32.dll` that exports `dinput8_DirectInput8Create` (`i686-w64-mingw32-objdump -p Xidi.32.dll`), since `sh3_linux.sh` and our loader depend on both. Then look at upstream [samuelgr/Xidi](https://github.com/samuelgr/Xidi/releases): if it has picked up the fork's force-feedback effects, switch `XIDI_URL` back to upstream and test that pad input no longer closes the game. Skim FusionFix's SH3 commits since the last pass for fixes worth porting; `Silent_Hill_3/PLAN.md` says what we already took.
7.5. Check `SETUP_URL` in `Silent_Hill_2_EE/sh2_linux.sh` still downloads `SH2EEsetup.exe` (`curl -fIL` it), and that SH2EE's setup tool still installs into the folder it runs from. Then run `sh2_linux.sh` on a test bottle and read `sh2_ots.log` after a few minutes in game.
7.6. For the Steam and Proton paths (`-p` in both scripts): check Proton still ships its `proton` script at the top of each version folder in `steamapps/common` and `compatibilitytools.d`, that `proton run` still works with `STEAM_COMPAT_CLIENT_INSTALL_PATH` and `STEAM_COMPAT_DATA_PATH` set, and that Steam launch options still take the `WINEDLLOVERRIDES="...=n,b" %command%` line each script prints at the end. Install both games with `-p` once and start them from Steam.
8. Run `flatpak run --command=bottles-cli com.usebottles.bottles --help`, then `new --help`, `reg --help`, `add --help` and `programs --help`, and compare the flags with what `Silent_Hill_3/sh3_linux.sh` uses.
8.5. Run `sh3_linux.sh` on a test bottle, play a few minutes, open photo mode with F4, take a photo and close it again, and read `sh3_linux.log` and `sh3_loader.log`. A NOT FOUND or NOT SET line means a pattern stopped matching: re-find it with `Silent_Hill_3/src/RE_NOTES.md`. Walk into the subway station: the log should say `Text: 3 fixes in subway_station`. No line means the English message files no longer match the sizes and hashes in `Silent_Hill_3/src/text.cpp`, which only happens if the game data changed.
8.6. Silent Hill 4: check gogdb.org/product/1141086411 for a GOG build newer than v7. If there is one, get its `SILENT HILL 4.exe`, add its SHA-256 to `KNOWN_HASHES` in `Silent_Hill_4/sh4_linux.sh` and to `Known` in `Silent_Hill_4/src/checks.cpp`, and check every pattern in `Silent_Hill_4/src/game.cpp` still matches once (the lookups are listed in `Silent_Hill_4/src/RE_NOTES.md`). Skim ThirteenAG's SilentHill4.FusionFix (WidescreenFixesPack, `source/SilentHill4.FusionFix`) for input, camera or widescreen changes worth porting. Then run `sh4_linux.sh -p` on the Heroic install, play a few minutes outside the apartment and read `sh4_linux.log` and `sh4_loader.log`: no NOT FOUND lines, and the camera line says it drove the view.
8.62. Silent Hill 3 minimap: walk through a few rooms, up and down stairs, and through a door; the map should show the rooms, keep upper floors off, and turn with the camera. The `Minimap` lines in `sh3_linux.log` say how many walls each area has. After a restart the rooms should still be there. `tests/minimap_test.cpp` writes `minimap_test.ppm`; open it after any change to `common/minimap.cpp` to see the look.
8.65. Silent Hill 4 photo mode and saves: open photo mode with F4 outside and in the apartment, move the camera, take a photo, and close it; save once and run `sh4_linux.sh -s`. Read the `Photo mode:` and `Saves:` lines in `sh4_linux.log`.
8.7. Run each update script (`sh2_update.sh`, `sh3_update.sh`, `sh4_update.sh`) on an installed test folder: it should download, keep the settings files, write the `.new` examples and add an `updated=` line to the manifest.
9. Update Bottles, its default runner and DXVK, then run the full test pass in each game's README "Tested on" section, on WineD3D and DXVK.
10. Check the GitHub Actions check job is green on main. It runs on the current `ubuntu-latest` image and builds MinHook from its default branch, so a break in either shows up there first.
11. Review open issues.
11.5. If the art changes, rerun `python3 art/make_banners.py` (it draws all four banners: the repo's in `art/`, and SH2's, SH3's and SH4's in each game's `art/`; the seeds are fixed, so unchanged banners come out identical), `python3 Silent_Hill_3/art/make_button_icons.py` and `python3 Silent_Hill_3/art/make_photo_font.py` (Pillow and numpy, plus the fonts they name) and commit the PNG and `.a8` files they write; the build embeds `button_icons.a8` and `photo_font.a8` as they are.
11.6. Keep the READMEs written for players: what it does, how to install, settings, troubleshooting. Development history, test checklists and what is left to do go in each game's PLAN.md, `src/RE_NOTES.md` or changes.md.
12. Add a changes.md entry for anything you changed, then cut a release with the README's Making a release steps if users should get it.

## Tradeoffs to know about

- stb_image_write is not pinned: the build fetches stb's default branch for the SH3 photo mode's PNGs. One header, stable for years; a break fails the build and shows in step 10.
- minimp3 is not pinned either: the build fetches its default branch for the SH3 restored audio. It has been stable for years; an upstream break would fail the build and show in step 10.
- MinHook is not pinned. It always builds from its default branch, so fixes arrive without anyone bumping a version. The cost: an upstream break fails the check job until fixed. Step 10 catches it.
- Xidi is not pinned either: `sh3_linux.sh` always downloads the newest build of ThirteenAG's fork, which rebuilds on every push to its master. A bad push reaches users on their next run. A layout change in its zip stops the script with a clear error. Step 7 catches both.
- The text fixes only touch files whose size and hash match the original English release, so a different release or another mod's edited text is left alone, with no fixes. That is on purpose: rewriting text we have not read could break it.
- Address patterns are tied to the three `sh2pc.exe` builds SH2EE supports. Those executables do not change, but SH2EE's own patches can overwrite bytes our patterns match. Step 6 catches that.

When every step passes, both mods build, load and run on the current Bottles and Wine, and the next pass is due in two months.
