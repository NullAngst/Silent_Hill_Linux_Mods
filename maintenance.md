# Maintenance

A checklist for every couple of months, so the mods keep working as SH2EE, FusionFix, Bottles and Wine move on. It takes about an evening with both games installed.

## Prerequisites

- The repo cloned, and the build tools from the README's Building section.
- SH2 with SH2EE in a bottle (Silent_Hill_2_EE/SETUP_GAME.md), and SH3 once Run 2 lands.
- `shellcheck` installed.

## Checklist

1. Pull the latest main and build: `cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake && cmake --build build`.
2. Run `bash tools/check_exports.sh build`. It fails if a plugin lost an export or picked up an import Wine handles badly.
3. Run the camera math test: `g++ -std=c++20 -O2 -I Silent_Hill_2_EE/src Silent_Hill_2_EE/tests/camera_test.cpp Silent_Hill_2_EE/src/camera.cpp -o camera_test && ./camera_test`.
4. Run `find . -name '*.sh' -not -path './build/*' -exec shellcheck {} +` and fix anything it flags.
5. Read SH2EE's release notes since the last pass, at [enhanced.townofsilenthill.com/SH2](https://enhanced.townofsilenthill.com/SH2) and the SH2EE GitHub releases. Look for changes to `d3d8.ini`, the `[Plugins]` section, the ASI loader in `Common/LoadModules.cpp`, or the list of supported executables.
6. Update SH2EE in the bottle, launch SH2 with the camera, play a few minutes, and read `sh2_ots.log`. Every address should say found. A FAILED line means a pattern no longer matches: re-find it with the steps in `Silent_Hill_2_EE/src/RE_NOTES.md`.
7. Check the FusionFix SH3 release still exists at `github.com/ThirteenAG/WidescreenFixesPack/releases/tag/sh3`, that its zip still has the loader at the top level, and that nothing this repo adds (the mirror room cap) has landed upstream. If it has, delete ours. (From Run 2 on.)
8. Run `flatpak run --command=bottles-cli com.usebottles.bottles --help`, then `new --help`, `reg --help` and `add --help`, and compare the flags with what `Silent_Hill_3/sh3_linux.sh` uses. (From Run 2 on.)
9. Update Bottles, its default runner and DXVK, then run the full test pass in each game's README "Tested on" section, on WineD3D and DXVK.
10. Check the GitHub Actions check job is green on main. It runs on the current `ubuntu-latest` image and builds MinHook from its default branch, so a break in either shows up there first.
11. Review open issues.
12. Add a changes.md entry for anything you changed, then cut a release with the README's Making a release steps if users should get it.

## Tradeoffs to know about

- MinHook is not pinned. It always builds from its default branch, so fixes arrive without anyone bumping a version. The cost: an upstream break fails the check job until fixed. Step 10 catches it.
- FusionFix is pre-release software and the SH3 script always downloads the newest build. Same tradeoff, caught by step 7 and the test pass.
- Address patterns are tied to the three `sh2pc.exe` builds SH2EE supports. Those executables do not change, but SH2EE's own patches can overwrite bytes our patterns match. Step 6 catches that.

When every step passes, both mods build, load and run on the current Bottles and Wine, and the next pass is due in two months.
