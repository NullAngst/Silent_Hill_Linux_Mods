# SH3 patch plan

Every feature of the two patches sh3_linux replaces, where ours comes from, and which phase brings it. One patch of our own replaces both SilentHill3.FusionFix and Steam006's PC Fix.

Where the code comes from:

- **FusionFix port.** ThirteenAG's SilentHill3.FusionFix (WidescreenFixesPack) is GPL-3.0, the same license as this repo, so we read its code and port it, with credit in the source file. Its patterns already match the common sh3.exe.
- **Own RE.** Steam006's PC Fix is closed source. Anything only it does, we work out from sh3.exe ourselves. Nothing of it is copied.
- **Tool.** A generic program we use as is: Xidi for the pad, in ThirteenAG's fork, since with upstream Xidi the game closes on the first pad input (confirmed in game). The fork's added force-feedback effects are the likely reason. The loader is ours (`loader/dinput8.cpp`).

Status: **done** means built and in the zip, not yet checked in game. **Confirmed in game** means a test pass on Kubuntu, Flatpak Bottles, Wine 9.0 and DXVK at 1920x1200 showed it working.

## Phase 1: the game runs right

| Feature | Was in | Ours from | Status |
|---|---|---|---|
| Plugin loader (dinput8.dll) | FusionFix (Ultimate ASI Loader) | Own | confirmed in game |
| Pad bridge (Xidi) and layout | FusionFix | Tool (ThirteenAG's Xidi fork), our Xidi.ini | done, pad confirmed in game |
| Install paths without registry | FusionFix | FusionFix port | confirmed in game |
| Safe mode reset after a crash | Both | FusionFix port | done |
| White window edge | FusionFix | FusionFix port | done |
| Steady 60 FPS pacing | Both | FusionFix port | confirmed in game |
| 30 FPS option | Both | FusionFix port | done |
| Mirror room 30 FPS | Steam006 | Own RE (the game's mirror-room check) | done |
| Skip intro | FusionFix | FusionFix port | done |
| SH2 references in new games | Both | FusionFix port | done |
| Sounds missing without DirectSound effects (Wine) | FusionFix | FusionFix port | confirmed in game |
| Startup sound waits, audio thread affinity | Both | FusionFix port | done |
| Options menu freeze | Both | FusionFix port (its system fixes, all ported) | done, confirm in game |
| Diagnostics log | New | Own | confirmed in game |
| Conflict check | New | Own | confirmed in game |
| Bottles installer | New | Own | confirmed in game |
| Resolution, render resolution | Both | FusionFix port | confirmed in game |
| Window, borderless, full screen | Both | FusionFix port | confirmed in game |
| Widescreen, FOV, FOV multiplier | Both | FusionFix port | confirmed in game |
| HUD and 2D at 4:3, HUD aspect constraint | Both | FusionFix port | confirmed in game |
| FMV framing, cutscene borders, full-screen images | Both | FusionFix port | movies and borders confirmed in game |
| Gamma in a window, Alt+Enter, all display modes in the options screen | FusionFix | FusionFix port | confirmed in game |
| Black bars, full-screen pause menu | Steam006 | Check in game whether the widescreen port already covers them; own RE if not | phase 1b, check |
| Other frame limits (unlimited, monitor rate, any number) | FusionFix | FusionFix port | done |
| Pause in background, confine cursor | FusionFix | FusionFix port | done |
| VSync | New | Own | done |

## Phase 2: camera

| Feature | Was in | Ours from | Status |
|---|---|---|---|
| Over-the-shoulder camera with our SH2 framing | FusionFix | sh2_ots camera (common/camera.cpp), FusionFix's hook points | confirmed in game |
| Camera-relative movement, steering | FusionFix | FusionFix port | confirmed in game |
| Glue: Heather faces the camera when standing | New | Own (`logic.cpp`, tested) | done, off by default (the free orbit was preferred in game) |
| Wall collision | FusionFix | Our camera, game's segment query | confirmed in game |
| Aim framing, centre-weighted auto-aim, facing while aiming | FusionFix | FusionFix port | done |
| Mouse (the game's own DirectInput mouse), right stick | FusionFix | Own, common/pad | done |

## Phase 3: quality and input

| Feature | Was in | Ours from | Status |
|---|---|---|---|
| Shadow resolution | Both | FusionFix port | confirmed in game |
| DOF and blur resolution | Both | FusionFix port | confirmed in game |
| Status (pause) screen resolution | Both | FusionFix port | done |
| Fog complexity | Both | FusionFix port | confirmed in game |
| Anisotropic filtering | Both | FusionFix port | confirmed in game |
| Inventory, flame effect and "unknown" resolutions | Steam006 | Own RE | phase 3 |
| Stick dead zones | FusionFix | FusionFix port | confirmed in game |
| Pad button names | FusionFix | FusionFix port | done |
| Pad button icons | FusionFix | Our own icon art needed (FusionFix's atlas is its own) | later |
| Rumble small motor strength | FusionFix | Needs Xidi's vibration API | later |
| Father Vincent's glasses texture flaw | FusionFix | FusionFix port | done |
| Cutscene FOV | Steam006 | Own RE | phase 3 |

## Phase 4: Steam006's extras, from our own RE

| Feature | Status |
|---|---|
| Wish House (English) | done |
| The typo fixes, the missing sewer text (English) | done (our own review of the text; the apartment sign typo is in a texture, later) |
| PulseEvent replacement | done |
| Audio sync to frame rate, muted audio after a crash | phase 4 |
| Reverb type and depth per map | phase 4 |
| Credits and logo pictures at their real size, in 4:3 | phase 4 |
| Process affinity | phase 4 |
| Crash dumps | phase 4 |
| God mode | done |
| Cheats: infinite items and ammo, costume password | phase 4 |
| Action and riddle level | confirmed in game (set on a loaded game, kept by later saves) |
| Save tools: unencrypted saves with backups, extra options unlock | phase 4 |
| Restored dialogue and beta sounds, from files the player supplies | phase 4 |
| New main menu background (unused Harry and Heather photo) | phase 4 |

## Not planned

- Shipping the restored audio itself (Lisa, TV and the beta sounds are Konami audio).
- Achievements (Windows toast notifications) and the Direct3D 12 path: Windows-only plumbing with no use under Wine.
- Trial version support, file extraction and replacement from the .arc files, third-party DLL blocking, the file validator.
