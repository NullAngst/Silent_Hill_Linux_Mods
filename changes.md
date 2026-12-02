# Changes

2026.12.02 - Backend overhaul

* Found the camera pipeline in sh2pc.exe v1.0 by static analysis: the view build (FrameHook), the camera world matrix (ViewMatrix), the game camera's look-at point (CameraTarget), the camera mode switch (CameraMode) and James's heading (JamesYaw)
* The frame hook is now an inline hook at the start of the view build that writes our matrix first, instead of a call-site patch after it
* The camera hands back to the game for scripted camera modes, and restarts from where the game camera was looking after menus and loads
* World axes confirmed from code; world scale set to 1000 units per metre, provisional
* RE_NOTES.md: the v1.0 camera pipeline, how each entry was found, and the checks for the first test

Reasons for changes: the camera could not turn on without these addresses. With them it runs on v1.0, so the next step is testing in game.

2026.12.01 - Initial build

* SH2EE OTS Camera: sh2_ots.asi, loaded by SH2EE's own plugin loader, with version detection, SH2EE's address patterns, the camera itself, Raw Input mouse, right stick, hotkeys, room exclusion list and a log beside sh2pc.exe
* The camera stays off until the remaining sh2pc.exe addresses are found; RE_NOTES.md lists them
* Shared plugin code in common/: pattern scanner, MinHook wrapper, INI reader, log, Raw Input mouse, XInput, Wine detection
* Repo skeleton: README, LICENSE (GPL-3.0), maintenance.md, build workflow, export and import checks, packaging, camera math test

Reasons for changes: sh2cammod is closed source and fails under Wine. This replaces it with code we can maintain, and lays down the build, docs and release flow both mods share.
