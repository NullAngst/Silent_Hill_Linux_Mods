# SH3 patch plan

Every feature of the two patches sh3_linux replaces, where ours comes from, and which phase brings it. One patch of our own replaces both SilentHill3.FusionFix and Steam006's PC Fix.

Where the code comes from:

- **FusionFix port.** ThirteenAG's SilentHill3.FusionFix (WidescreenFixesPack) is GPL-3.0, the same license as this repo, so we read its code and port it, with credit in the source file. Its patterns already match the common sh3.exe.
- **Own RE.** Steam006's PC Fix is closed source. Anything only it does, we work out from sh3.exe ourselves. Nothing of it is copied.
- **Tool.** A generic program we use as is: Xidi for the pad, in ThirteenAG's fork, since with upstream Xidi the game closes on the first pad input (confirmed in game). The fork's added force-feedback effects are the likely reason. The loader is ours (`common/loader/dinput8.cpp`, shared with SH4).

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
| Black bars, full-screen pause menu | Steam006 | Widescreen port; `Menus = Fill` for the full-screen pause menu | confirmed in game (menus stay 4:3 by choice) |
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
| Inventory, flame effect and "unknown" resolutions | Steam006 | Own RE | left out: only the inventory background's draw size was found, not its render target, and changing one without the other risks a broken inventory screen. Revisit with in-game testing |
| Stick dead zones | FusionFix | FusionFix port | confirmed in game |
| Pad button names | FusionFix | FusionFix port | done |
| Pad button icons | FusionFix | FusionFix port, our own icon art (`art/make_button_icons.py`) | done |
| Rumble small motor strength | FusionFix | FusionFix port, through the Xidi fork's XidiSendVibration | done |
| Father Vincent's glasses texture flaw | FusionFix | FusionFix port | done |
| Cutscene FOV | Steam006 | Covered by the widescreen port: cutscenes keep their framing | confirmed in game |

## Phase 4: Steam006's extras, our own code

Where each one acts in `sh3.exe` comes from our own reading of it and, for some, from looking at what Steam006's DLL changes there (RE_NOTES.md says which). None of its code is used.

| Feature | Status |
|---|---|
| Wish House (English) | done |
| The typo fixes, the missing sewer text (English) | done (our own review of the text) |
| Apartment entrance sign typo | done as text, like Steam006 (its DLL names only city_eng for it): "Daisy Villa Apartments". The sign texture's own "DaisyVilla" is left; it is in none of the archives checked |
| First Aid Kit label ("Fitst", "bandge", a texture) | done, found while looking for the sign (Steam006 never fixed it) |
| PulseEvent replacement | removed after testing: under Wine it slowed loading and made cutscenes freeze and resume; the game runs right with Wine's PulseEvent |
| Muted audio after a crash | done (`UnmuteAtStart`); our restored audio never mutes the whole game, so it cannot cause it |
| Audio sync to frame rate | left out: Steam006 calls it unnecessary on most PCs and it replaces the game's timing for the sound worker; revisit if audio drift shows up |
| Reverb type and depth per map | dropped: not in Steam006's current version |
| Credits and logo pictures at their real size, in 4:3 | covered: full-screen pictures stay 4:3 (`FullscreenImages = Normal`), and the logos are skipped with `SkipIntro` |
| Process affinity | covered by the FusionFix port: game threads free, sound workers on one core (`SoundFixes`) |
| Crash dumps | done (`CrashDump`) |
| God mode | done |
| Cheats: infinite items and ammo, costume password | done |
| Action and riddle level | confirmed in game (set on a loaded game, kept by later saves) |
| Save backups | done (`SaveBackups`), in the game's own save format |
| Unencrypted saves, extra options unlock | left out: both need the save format replaced, which stops old saves loading |
| Restored dialogue and ending sound, from files the player supplies | done (in-process, mutes only the game's sound buffers) |
| Hilltop beta sound, beta result music | left out: off by default in Steam006, and not found yet |
| New main menu background (unused Harry and Heather photo) | done (`MenuPhoto`) |

## Phase 5: beyond both patches

Neither old patch had these; they are ours.

| Feature | Status |
|---|---|
| Steam and Proton install (`sh3_linux.sh -p`) | done |
| Save restore (`sh3_linux.sh -s`) | done |
| Photo mode: free camera, stopped time, hidden interface, pass through walls, field of view, roll, thirds grid, PNG photos | done |
| Photo mode: hide Heather, depth of field | not planned yet: needs more of the renderer worked out |
| Minimap from the game's collision: walls, floor, live doors and barriers, height filter, turns with the camera, remembered between sessions | working in game; remembered rooms come back next session |
| Debug logging (`[Log] Debug = 1`) | built |

## Not planned

- Shipping the restored audio itself (Lisa, TV and the beta sounds are Konami audio).
- Achievements (Windows toast notifications) and the Direct3D 12 path: Windows-only plumbing with no use under Wine.
- Trial version support, file extraction and replacement from the .arc files, third-party DLL blocking, the file validator.
