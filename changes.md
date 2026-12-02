# Changes

2026.12.01 - Initial build

* SH2EE OTS Camera: sh2_ots.asi, loaded by SH2EE's own plugin loader, with version detection, SH2EE's address patterns, the camera itself, Raw Input mouse, right stick, hotkeys, room exclusion list and a log beside sh2pc.exe
* The camera stays off until the remaining sh2pc.exe addresses are found; RE_NOTES.md lists them
* Shared plugin code in common/: pattern scanner, MinHook wrapper, INI reader, log, Raw Input mouse, XInput, Wine detection
* Repo skeleton: README, LICENSE (GPL-3.0), maintenance.md, build workflow, export and import checks, packaging, camera math test

Reasons for changes: sh2cammod is closed source and fails under Wine. This replaces it with code we can maintain, and lays down the build, docs and release flow both mods share.
