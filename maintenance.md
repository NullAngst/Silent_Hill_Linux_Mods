# Maintenance

A checklist for every couple of months, so the mods keep working as SH2EE, Xidi, Bottles and Wine move on. It takes about an evening with both games installed.

## Prerequisites

- The repo cloned, and the build tools from the README's Building section.
- SH2 with SH2EE in a bottle (Silent_Hill_2_EE/SETUP_GAME.md), and SH3 with sh3_linux in a bottle (Silent_Hill_3/SETUP_GAME.md).
- `shellcheck` installed.

## Checklist

1. Pull the latest main and build: `cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake && cmake --build build`.
2. Run `bash tools/check_exports.sh build`. It fails if a plugin lost an export or picked up an import Wine handles badly.
3. Run the logic tests, the same four the check job runs: `g++ -std=c++20 -O2 -I common tests/camera_test.cpp common/camera.cpp -o camera_test && ./camera_test`, then `g++ -std=c++20 -O2 -I common tests/sha256_test.cpp common/sha256.cpp -o sha256_test && ./sha256_test`, then `g++ -std=c++20 -O2 -I common -I Silent_Hill_3/src Silent_Hill_3/tests/logic_test.cpp Silent_Hill_3/src/logic.cpp common/camera.cpp -o sh3_logic_test && ./sh3_logic_test`, then `g++ -std=c++20 -O2 -I Silent_Hill_3/src Silent_Hill_3/tests/text_test.cpp Silent_Hill_3/src/text.cpp -o sh3_text_test && ./sh3_text_test`.
4. Run `find . -name '*.sh' -not -path './build/*' -exec shellcheck {} +` and fix anything it flags.
5. Read SH2EE's release notes since the last pass, at [enhanced.townofsilenthill.com/SH2](https://enhanced.townofsilenthill.com/SH2) and the SH2EE GitHub releases. Look for changes to `d3d8.ini`, the `[Plugins]` section, the ASI loader in `Common/LoadModules.cpp`, or the list of supported executables.
6. Update SH2EE in the bottle, launch SH2 with the camera, play a few minutes, and read `sh2_ots.log`. Every address should say found. A FAILED line means a pattern no longer matches: re-find it with the steps in `Silent_Hill_2_EE/src/RE_NOTES.md`.
7. Download `https://github.com/ThirteenAG/Xidi/releases/download/latest/Xidi.zip` and check it still holds a `Win32/Xidi.32.dll` that exports `dinput8_DirectInput8Create` (`i686-w64-mingw32-objdump -p Xidi.32.dll`), since `sh3_linux.sh` and our loader depend on both. Then look at upstream [samuelgr/Xidi](https://github.com/samuelgr/Xidi/releases): if it has picked up the fork's force-feedback effects, switch `XIDI_URL` back to upstream and test that pad input no longer closes the game. Skim FusionFix's SH3 commits since the last pass for fixes worth porting; `Silent_Hill_3/PLAN.md` says what we already took.
8. Run `flatpak run --command=bottles-cli com.usebottles.bottles --help`, then `new --help`, `reg --help`, `add --help` and `programs --help`, and compare the flags with what `Silent_Hill_3/sh3_linux.sh` uses.
8.5. Run `sh3_linux.sh` on a test bottle, play a few minutes, and read `sh3_linux.log` and `sh3_loader.log`. A NOT FOUND or NOT SET line means a pattern stopped matching: re-find it with `Silent_Hill_3/src/RE_NOTES.md`. Walk into the subway station: the log should say `Text: 3 fixes in subway_station`. No line means the English message files no longer match the sizes and hashes in `Silent_Hill_3/src/text.cpp`, which only happens if the game data changed.
9. Update Bottles, its default runner and DXVK, then run the full test pass in each game's README "Tested on" section, on WineD3D and DXVK.
10. Check the GitHub Actions check job is green on main. It runs on the current `ubuntu-latest` image and builds MinHook from its default branch, so a break in either shows up there first.
11. Review open issues.
11.5. If the art changes, rerun `python3 art/make_banners.py` and `python3 Silent_Hill_3/art/make_button_icons.py` (Pillow and numpy, plus the fonts they name) and commit the PNG and `.a8` files they write; the build embeds `button_icons.a8` as it is.
12. Add a changes.md entry for anything you changed, then cut a release with the README's Making a release steps if users should get it.

## Tradeoffs to know about

- minimp3 is not pinned either: the build fetches its default branch for the SH3 restored audio. It has been stable for years; an upstream break would fail the build and show in step 10.
- MinHook is not pinned. It always builds from its default branch, so fixes arrive without anyone bumping a version. The cost: an upstream break fails the check job until fixed. Step 10 catches it.
- Xidi is not pinned either: `sh3_linux.sh` always downloads the newest build of ThirteenAG's fork, which rebuilds on every push to its master. A bad push reaches users on their next run. A layout change in its zip stops the script with a clear error. Step 7 catches both.
- The text fixes only touch files whose size and hash match the original English release, so a different release or another mod's edited text is left alone, with no fixes. That is on purpose: rewriting text we have not read could break it.
- Address patterns are tied to the three `sh2pc.exe` builds SH2EE supports. Those executables do not change, but SH2EE's own patches can overwrite bytes our patterns match. Step 6 catches that.

When every step passes, both mods build, load and run on the current Bottles and Wine, and the next pass is due in two months.
