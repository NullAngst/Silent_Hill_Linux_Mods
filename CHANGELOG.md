# Changelog

Format: https://github.com/NullAngst/Better_Changelogs

## 2026.12.23 - Bug fixes for the scripts, SHLM-Manager and the plugins

* Fixed SHLM-Manager closing when you clicked a setting while the cursor was in the game folder box, which is where it is at start
* Fixed SHLM-Manager dropping unsaved settings when you left the folder box or a script finished; it now keeps them, and asks before going to another folder
* Fixed values typed into a list, like FPSLimit = 75, being saved as "None" after Enter
* Fixed SHLM-Manager turning Windows line endings into Linux ones and damaging characters that are not UTF-8 when it saves an ini
* Fixed Stop in SHLM-Manager leaving the running copy or download going, and the app crashing when closed while Find was looking
* Fixed the settings form offering values the plugins cut down: shoulder distance is 1.5 at most in SH2 and SH3, SaveBackups 100, BlurResolution 4096, PauseScreenResolution 2048
* Fixed Download logs failing when a file in the zip is dated before 1980
* Fixed the settings and save backups of the last folder staying up after picking a folder without the game
* Fixed rerunning an install script with -g on your original game folder: it copied the old files, saves included, over the bottle's copy. It now keeps using the copy it made
* Fixed a second uninstall not putting GOG's dinput8.dll, or another mod's files, back
* Fixed a failed download leaving the game without the files the script had already moved aside; nothing in the game folder changes until every download is checked
* Fixed the update scripts stopping without a word when GitHub's API refuses to answer
* Fixed save backups 08 and 09 being refused as numbers in the -s list
* Fixed sh2_linux.sh -y -e waiting up to 30 minutes for itself, and failing when -e names the setup tool already in the game folder
* Fixed install scripts not leaving the newest settings example (.new) when they keep your settings file, and uninstall leaving those examples behind after an update
* Fixed the minimap leaving out or fading away floors and walls longer than the map is wide
* Fixed the SH4 minimap keeping the last room's map when the next room loads at the same place in memory
* Fixed the minimap key working while another window is in front
* Fixed rumble staying on when photo mode opens during it (SH3, SH4) or when SH3 pauses in the background. In SH3 this covers the rumble the patch sends, not effects the game runs through DirectInput itself
* Fixed SH2's first frame after a menu turning James when Force2DControls is on
* Fixed sh4_linux.log not naming the settings it had to correct
* Fixed SH3 and SH4 counting backups of a longer save name that starts the same towards the number to keep
* Fixed a replaced controller, mouse or keyboard sometimes being taken for the old one, and mouse look running out of windows to watch after many device resets
* Fixed the crash log naming sh3.exe in every game; it now gives the dump's full path
* Added tests/scripts_test.sh (install, update and uninstall on made-up game folders) and gui/tests/test_window.py (SHLM-Manager's window), both run by the build workflow
* Changed the build workflow to the actions' newest versions, with write access only for the release job
* Changed changes.md to CHANGELOG.md, in the Better Changelogs format

Why: A review of the whole repo found these. The script, SHLM-Manager and minimap drawing fixes are covered by tests; the other plugin fixes come from reading the code and still need a run in each game.

## 2026.12.04 - v1.5.0 - SH2 minimap, photo mode and save backups, SH4 minimap, debug logging

* Silent Hill 2: the minimap, the same as SH3's, drawn from SH2's collision (which is laid out like SH3's) through SH2EE's own Direct3D device. Rooms are grouped into areas by building, and remembered in sh2_ots_minimap.dat. [Minimap] settings and Keys.Minimap (F5) as in SH3
* Silent Hill 2: photo mode (F4, or L3 + R3), the same panel, camera, controls and PNG photos (sh2_ots_photos) as SH3 and SH4. Time stops by zeroing the game's frame time step, the way the game pauses itself. [Photo] Enabled, Speed, Range, StopTime
* Silent Hill 2: save backups. Each file the game writes under data/save is copied to data/save/sh2_ots_backup, the newest 10 of each kept ([Saves] Backups). sh2_linux.sh -s lists them and puts one back; -S NAME does it without asking
* Silent Hill 4: the minimap, from the polygons in the game's collision file and the extra polygon lists the game adds and removes. Remembered in sh4_linux_minimap.dat. [Minimap] settings and Keys.Minimap (F5)
* Debug logging in all three plugins: [Log] Debug = 1 logs camera hand-offs and why, rooms and areas, minimap reads and timings, photo mode's start, input devices and save files opened. Off by default. Debug lines are written on changes only, never every frame
* SHLM-Manager: a Debug logging checkbox per game, which sets [Log] Debug in the mod's settings; Download logs replaces Bug report and saves <game>-<version>-<unix time>.zip to Downloads with the logs, settings, install record and newest crash report; a Save backups tab and Clear minimap for SH2, and Clear minimap for SH4
* RE_NOTES for SH2 (device, map pieces, scripted lists, frame time step) and SH4 (collision file, box tree, polygon lists)
* gui/tests/test_settings.py checks the logs zip's name and contents and finding data/save whatever its case

Why: Requested, to finish the feature list before testing. Debug logging and Download logs make that testing and later bug reports easier to act on. Bug report is gone in favour of Download logs, which does the same with a name that says which game and version it came from.

## 2026.12.03 - v1.4.0 - SHLM-Manager

* SHLM-Manager, an app for the mods: a tab per game that finds the game in Bottles, Heroic, Steam or ~/Games, shows whether the mod is installed, its version and whether an update is out, and installs, updates and uninstalls by running the game's own scripts with their output shown
* A settings form built from each mod's ini: every option grouped by section with its comment as help, checkboxes, number boxes and lists where they fit, reset to defaults, and saving that changes only the values and keeps the file's comments and layout
* Save backups listed newest first with a Restore button (SH3, SH4); buttons for the game folder, photos, the log, clearing the SH3 minimap, and a bug report zip of the logs, settings and newest crash report
* Two themes, Fog (dark) and Mist (light), in the banners' rust red and Anton; checks for a newer SHLM-Manager at start and links to it
* Built by the build workflow as SHLM-Manager-x86_64.AppImage (PyInstaller and appimagetool, on ubuntu-22.04 for older systems) and attached to every release; every push keeps a test build as an artifact
* Scripts: -g pointing at a folder already inside the bottle now uses it where it is instead of copying it; -S NAME restores a named save backup without asking (sh3_linux.sh, sh4_linux.sh); the install scripts write version= into the manifest, and the update scripts keep it current
* gui/tests/test_settings.py checks the ini handling and the schemas against the shipped inis; the check job runs it
* art/make_banners.py also draws SHLM-Manager's icon, gui/shlm-manager.png

Why: Requested. The scripts already do the work; SHLM-Manager is a front end so installing, updating, settings and save restores need no terminal or text editor. The script options it needed (-g inside the bottle, -S, version=) also make the scripts easier to use by hand.

## 2026.12.03 - SH3 minimap and photo mode fixes

* The minimap no longer shows on the title menu or its attract movie: it now waits for Heather's own update to be running, which those screens never do, on top of the pause, cutscene and event checks
* Photo mode opens on the same check, so it cannot open on the title menu either
* The minimap reads the loaded rooms once per change, and only after a second of free play, instead of every 5 seconds; saving the map waits for a second of free play too. Nothing it does can land on the frame a cutscene, menu or load starts
* Anything the minimap does that takes over 4 ms is logged with its time

Why: The minimap showed over the title menu and its movie, and a cutscene ended after one frame in the first test. That cutscene's cause is not proven; a slow frame at its start, with variable ticks, could push it forward, and the minimap no longer does any work there.

## 2026.12.03 - v1.3.0 - SH3 minimap

* Silent Hill 3 minimap: a round map in a corner, drawn from the game's own collision as you go. Walls as lines, floor as a dim fill, doors and barriers the game adds and removes in orange, an arrow for Heather and a wedge for what the camera sees. It turns with the camera, shows only what is near your height, and fades at the edge
* Rooms you have been in are remembered per stage in sh3_linux_minimap.dat and come back next session ([Minimap] Remember)
* Settings: [Minimap] Enabled, Position (four corners), Size (Small, Medium, Large), Range, Opacity, Remember, and Keys.Minimap (F5) to show and hide it. Hidden during menus, cutscenes, events and photo mode
* common/minimap.cpp holds the drawing and the remembering for every game; Silent_Hill_3/src/automap.cpp reads SH3's collision (RE_NOTES.md, Collision)
* tests/minimap_test.cpp checks the sorting, the duplicate check, the height filter, the turning and the saved file on Linux, and draws a test picture; the build workflow runs it

Why: Requested. A map from the game's own walls needs no map art from the game files and no lining up per map, costs next to nothing to draw, and can be done the same way in SH4 and SH2 next.

## 2026.12.03 - SH4 photo mode and save backups

* SH4 photo mode (F4, or L3 + R3): stops the game, a free camera with walls on or off, field of view, roll, a thirds grid, and PNG photos in sh4_linux_photos. The same panel, controls and font as SH3's. Opens in the apartment and outside during free play
* Stopping time skips the main loop's call to the game update while the scene is still drawn; the view goes to the renderer through the game's ApplyCamera. [Photo] StopTime = 0 opens it with time running instead
* While photo mode is open the game gets no keys, buttons, sticks or mouse (its DirectInput devices are watched, as in SH3). A single stick click reaches the game 0.15 s late so L3 + R3 never also evades or opens the map
* SH4 save backups: each time the game writes save/sh4.sav, a copy goes to save/sh4_linux_backup; the newest 10 stay ([Saves] Backups)
* sh4_linux.sh -s lists those backups and puts one back, keeping the file it replaces
* New in sh4_linux.ini: Keys.PhotoMode, [Photo] and [Saves]. An existing ini keeps working with the defaults; sh4_update.sh leaves the full example as sh4_linux.ini.new
* SH4 PLAN.md: widescreen, rumble, first person pitch and the update script marked confirmed in game

Why: Requested, to finish SH4's planned features. Photo mode and the backups are SH3's, reached through SH4's own code (RE_NOTES.md has the main loop, the save path and the renderer's angle). Neither is tested in game yet; PLAN.md lists what to check.

## 2026.12.03 - README overhaul

* New banners for the repo (art/banner.png) and Silent Hill 4 (Silent_Hill_4/art/banner.png), drawn by art/make_banners.py alongside the SH2 and SH3 ones
* Root README rewritten for players: what each mod gives you, how to get started and update, what you need, and the build and release steps moved under "For contributors"
* SH2, SH3 and SH4 READMEs open with the banner, a short pitch and a four-step install, then the features grouped by what they do for you. Development phases and status notes are gone
* SH4's in-game checklist moved from the README to PLAN.md; the README links to it from "Reporting a bug"
* SH4 README now says it is tested and working through Heroic
* maintenance.md: make_banners.py draws four banners; READMEs stay player-facing

Why: Requested. Players want to know what the mod does and how to install it; the build history and test lists belong in PLAN.md and CHANGELOG.md.

## 2026.12.02 - v1.2.0 - Silent Hill 4 patch, update scripts

* New Silent_Hill_4 folder: sh4_linux, our own patch for the GOG release of Silent Hill 4 (1.0 v7)
* Analog sticks: the PS2 game's analog code is still in the exe and the port fed it on/off values; it now gets the real stick, so Henry walks or runs by how far the stick goes and turning and the camera follow it. The player's own bindings are honoured
* First person looking up and down is linear instead of squared
* GOG's controller wrapper is swapped for Xidi (our Xidi.ini keeps GOG's button numbers), and the game's rumble goes to the pad through Xidi
* Over-the-shoulder camera in the third person sections, the same common camera as SH2 and SH3, with F2 to toggle and F3 to swap shoulders
* The game starts from a copied folder: GOG's install key is answered when missing
* In-game checks for widescreen, picture and sound: the log records the exe, GOG's wrappers and their dxcfg.ini settings, the pad bindings and the display values, and the README lists what to look and listen for
* sh4_linux.sh: Heroic, Steam (Proton) and Bottles; moves GOG's dinput8.dll aside and puts it back with -u
* sh2_update.sh, sh3_update.sh, sh4_update.sh: update the mod in an already set up game folder and nothing else, keeping settings files and placing the newest examples beside them as .new
* SH2 and SH3 setup docs open with where the game files come from
* The setup scripts no longer print bottles-cli's own log lines for each registry write and shortcut; failures still show as warnings
* SH4 log: the Direct3D 9 line now says whether it is WineD3D or DXVK from the DLL itself (wined3d.dll is loaded either way, for GOG's movie player)
* The dinput8 loader moved to common/loader, shared by SH3 and SH4; package.sh builds the SH4 zip and ships the update scripts

Why: Requested. GOG's v5 to v7 fixed hauntings, cutscene rate, widescreen resolutions and movies, but left 8-direction sticks, a whitelist of pads, and no modern camera. Widescreen, picture and sound are checked in game before anything there is changed, since GOG reworked that code. The patterns and hook points come from ThirteenAG's SilentHill4.FusionFix (GPL-3.0), checked against the GOG exe. None of the SH4 patch is tested in game yet.

## 2026.12.02 - SH3 photo mode, SH2 installer, Steam and Proton, save restore

* Silent_Hill_2_EE/sh2_linux.sh: one script that installs the camera along with SH2EE, in a Bottles bottle (created if missing) or, with -p, in a game folder Steam runs through Proton. It runs SH2EE's own setup tool, sets DXVK or WineD3D, writes the overrides, and keeps a manifest so -u removes exactly what it placed
* sh3_linux.sh -p: installs into a game folder Steam runs through Proton and prints the launch options (WINEDLLOVERRIDES) to set
* sh3_linux.sh -s: lists the save backups newest first and puts back the one picked, backing up the save it replaces first
* SH3 photo mode (F4, or L3 + R3): stops time with the game's own debug pause, a free camera with collision on or off, field of view, roll, hide the interface, a thirds grid, and PNG photos in sh3_linux_photos. An on-screen panel works with the mouse, the keyboard or a pad. The game receives no input while it is open. New [Photo] section and Keys.PhotoMode in sh3_linux.ini; an existing ini gets the defaults
* The free camera is common/freecam.cpp with its own Linux test (tests/freecam_test.cpp), run by the check job
* The panel font is DejaVu Sans Mono drawn by Silent_Hill_3/art/make_photo_font.py and built into the plugin. PNGs are written by stb_image_write (public domain), fetched at build, unpinned
* common/pad reads the whole pad for photo mode; the shoulder camera's DirectInput hooks now see every device, not only the mouse
* README, PLAN.md and RE_NOTES.md: photo mode, the camera matrix, the debug pause, and how the game reads input

Why: Requested. SH2 had no installer, Steam users had no path without Bottles, backups had no way back, and a photo mode suits the game. Photo mode is SH3 only for now: SH2's plugin does not hook Direct3D, which the panel and photos need. None of this is tested in game yet.

## 2026.12.02 - v1.1.0 - SH3: wake-up fix removed

* AudioWakeFix is gone. It replaced the game's PulseEvent so the sound worker could never miss a wake-up, but in game under Wine it made startup and loading slower and in-engine cutscenes freeze and then resume. With it off, all three were right again. An AudioWakeFix line left in an existing sh3_linux.ini is ignored

Why: In-game test. The fix solved a problem the game does not have under Wine and caused one it did not have before.

## 2026.12.02 - Logs survive a restart

* Both mods keep the previous run's log as <name>.previous.log, so starting the game again after a crash no longer wipes the log of the crash
* SH3 crash dumps carry the date and time in their name, one file per crash

Why: A startup crash left a dump but its log was overwritten by the next start.

## 2026.12.02 - SH3: First Aid Kit label and apartment sign text

* The First Aid Kit box texture's "Fitst Aid Kit" now reads First Aid Kit, and "Emergency bandge" reads Emergency bandage. Fixed at load time from the texture's own texels plus our own drawn r, so no game art is shipped. Part of TextFixes
* The city text's "Daisy Villa Apartment" now reads Daisy Villa Apartments, as the building's sign does; the same fix Steam006's ApartmentsSignTypo makes
* RE_NOTES.md: the item texture page and the label's place on it

Why: The texture typos found while looking for the apartment sign. The missing space in the sign's own "DaisyVilla" is left: its texture is not in any of the archives checked (am, cc, cu, bu, tg).

## 2026.12.02 - SH3 phase 4: cheats, restored audio, saves, rumble, button icons; README banners

* Infinite (off): items and ammo are never used up. AnyCostumePassword (off): any password on the Extra Costume screen gives the next costume
* RestoredDialogue (on): Lisa.mp3 and TV.mp3 from sh3_linux_sounds play in their scenes while only the game's own sound buffers are muted. EndingBetaSound (off): SH3_20016.mp3 95 seconds into the ending. Decoded with minimp3 (CC0, fetched at build, unpinned). The mp3 files are never shipped
* sh3_linux.sh copies those mp3 files from Steam006's SH3FixData/Sounds, in the game folder or a backup, into sh3_linux_sounds
* UnmuteAtStart (on): puts the game's volume back if a crash during Steam006's muted scenes left it at 0
* SaveBackups (10): every save the game writes is copied to sh3_linux_backup in the save folder, newest 10 of each kept. Save format unchanged
* CrashDump (on): sh3_linux_crash.dmp when the game crashes
* MenuPhoto (off): the Harry and Heather photo as the main menu background
* SmallMotor (0.45): the rumble's small motor at a strength you can feel, through the Xidi fork, ported from FusionFix
* ButtonIcons (1): where the text says L1 or R1, shoulder icons after pad input, Page Up/Page Down after keyboard input. Ported from FusionFix with our own icon art (Silent_Hill_3/art/make_button_icons.py), built into the plugin
* README banners for both mods, our own art (art/make_banners.py); SH3 README sections on cheats, costumes, restored audio and saves
* PLAN.md and RE_NOTES.md: every Steam006 feature marked done, covered or left out with the reason; where each extra acts in sh3.exe

Why: The rest of phase 4. Unencrypted saves, the extra options unlock, the inventory resolution, audio sync and the Hilltop and result beta sounds stay out: the first two would replace the save format, the third could not be done safely without testing, and the last are off by default in Steam006 and unneeded so far.

## 2026.12.02 - SH3 phase 4: English text fixes

* New setting TextFixes (on): typo fixes in the English text, from our own read of all 46 English message files: subway station: "to the other side of the turnstile", "stepladders and wheelbarrows"; apartment: "whose stuff", "None of it can really help me out", "makes my head hurt" (at the mark by the save point); hospital, 2F: "a man's corpse laid out"; item text: Seal of Metatron; every area file: the double space in "You  cannot load"
* The sewer line the English release left out: one message repeated the crushed-body line where the Japanese has Heather passing on the full wine bottles; our translation goes in its place
* Wish House now goes through the same rewrite. Each message file is recognised by its size and hash, so only the original English files are ever changed, and the file is rebuilt with its offset table redone, which lets a fix change a line's length
* New test, text_test, runs in CI on a made-up message file (no game data)
* RE_NOTES.md: data/arc.arc, the message page format, which file holds what

Why: Phase 4 of the plan. arc.arc names the message files, so the text fixes could be placed; the rewrite works by hash rather than by scanning, so other languages and other patches' text are never touched.

## 2026.12.02 - SH3 phase 4 begins: audio wake-ups, god mode, difficulty; Menus option

* AudioWakeFix (on): the game's sound worker sleeps on a manual-reset event the game wakes with PulseEvent, which loses wake-ups that come while the worker is busy. A pulse now sets the event and the worker's wait clears it
* GodMode: Heather's health never goes down
* ActionLevel and RiddleLevel set the levels of a loaded game; later saves keep them. The log names the game's levels whenever they change
* Display: Menus = Normal or Fill (crops the main menu, pause, inventory and save/load to fill the screen); FullscreenImages now also takes Normal or Fill. Both stay Normal by default
* WishHouse (on): the English text's "Hope House" becomes Wish House, rewritten in the game's two message buffers after each file loads
* The camera logs only its first hand-off instead of every door and cutscene
* RE_NOTES.md: the sound worker's event, the difficulty bytes, health, the message archive and text encoding

Why: Phase 4 of the plan, from our own reverse engineering of sh3.exe; the menu bars stay by choice after the in-game test, with the fill option there for anyone who wants it.

## 2026.12.02 - SH3 phase 3: quality and sticks

* New Quality settings: shadow, blur and pause screen resolution, fog detail, anisotropic filtering, ported from SilentHill3.FusionFix's Quality module (GPL-3.0)
* The texture flaw on Father Vincent's glasses is painted over when the game loads it
* Sticks: the game's two square dead zones go; one round dead zone with smooth response (StickDeadzone, now for both sticks) replaces them
* The button configuration screen names pad buttons and stick axes instead of btn02 and the like
* The stick hook lives in one place now, shared by the dead zone and the camera

Why: Phase 3 of the plan. The in-game test confirmed sharper shadows and textures, the fog, the sticks, and the camera pulling in against a fence.

## 2026.12.02 - SH2 2D controls by default

* New setting Force2DControls, on by default: while the OTS camera runs, SH2's controls are 2D (camera-relative). Standing still the camera orbits James, walking he goes where it faces. The player's own option comes back whenever the game's camera takes over (cutscenes, menus, F2, unloading), so the options screen and saves keep it
* With Force2DControls on and no target locked, James turns to the camera's direction while aiming
* README and sh2_ots.ini explain it; GlueToCamera and TurnWithCamera now apply only with Force2DControls = 0 and 3D controls

Why: In-game test. 2D controls with this camera play better than the glued 3D setup, and they should not need a trip to the options screen.

## 2026.12.02 - SH3 vsync, glue off by default

* New Display setting VSync (off by default): the copy-with-vsync swap effect in a window or borderless, presentation interval one in full screen
* GlueToCamera now defaults to 0 in SH3: standing still the camera orbits Heather, moving she goes where it faces. 1 also turns her while standing
* PLAN.md and the README record the camera, movies and borderless cutscenes as confirmed in game

Why: In-game test of the camera. The free orbit while standing, with camera-relative movement, is the feel that was wanted; vsync was asked for.

## 2026.12.02 - SH3 phase 2: over-the-shoulder camera

* sh2_ots's camera now drives SH3, with the same settings: distance, height, shoulder, aim framing, FOV, smoothing, collision, glue, mouse and stick sensitivity, invert, dead zone, F2 toggle and F3 shoulder swap
* Hooks at the places SilentHill3.FusionFix's modern camera found: the end of the game's camera update, camera-relative controls and heading, auto-aim nearest the screen's centre, facing while aiming with no target, the game's segment query for collision
* The mouse comes from the game's own DirectInput mouse, whose movement the game stops seeing while the camera runs; the right stick from XInput, centred for the game's search view; the search view button is the camera's recentre
* Glue: standing still, Heather turns to face where the camera looks, backing off whenever she moves, the stick is pushed or the game turns her itself; the log notes it if the game keeps undoing it
* The cutscene, scripted, item, death and menu cameras stay the game's own

Why: Phase 2 of the plan, the same camera style as the SH2 mod.

## 2026.12.02 - SH3 display test results

* The Display log line no longer reports "PARTLY SET" for MoveWindow, which sh3.exe never imports
* README: Alt+Enter at the desktop's size only blinks the screen (borderless and full screen look the same there); menus stay 4:3 on purpose
* PLAN.md marks what the 1b test confirmed: widescreen at 1920x1200, 4:3 menus, cursor, cutscene borders, gamma, Alt+Enter

Why: First in-game test of phase 1b.

## 2026.12.02 - SH3 phase 1b: display and widescreen

* Any resolution with Hor+ widescreen, an optional gameplay FOV multiplier, and a separate 3D render size
* Borderless (default), window or full screen, with Alt+Enter through the game's own reset; the game's own window moves and display mode changes are kept from fighting it
* Menus, text and the HUD in a centred 4:3 area, with the side HUD at the screen edge or a chosen ratio; fades, particles, blood, lens flares, light haze and fog across the whole screen
* Movies in their intended shape, in the 4:3 area or fitted to the screen; cutscene borders off, letterbox, pillarbox or both; full-screen notes and pictures as released or cropped to fill
* The mouse cursor mapped to the 4:3 area, the low-health cross in its corner, logos and credits in 4:3, a wide inventory backdrop, half-pixel alignment of the final picture
* Every frame limit: 60 and 30 keep the native pacing, any other number, unlimited and the monitor's rate run on real time with a Present limiter; cutscenes keep native pacing; the mirror room still holds 30
* Gamma in a window, anisotropic filtering plumbing for phase 3, pause in the background, cursor kept in the window
* The options screen lists every mode the monitor offers
* hook: a stub builder for patches in the middle of game code, with register access
* CI keeps each run's zips and sh3_linux.sh as a downloadable artifact for 30 days

Why: Phase 1b of the plan, ported from SilentHill3.FusionFix's widescreen and shared display code (GPL-3.0). Builds from GitHub Actions on every push, so test builds no longer have to come from a chat.

## 2026.12.02 - SH3 pad crash fix

* sh3_linux.sh now installs Xidi from ThirteenAG's fork (releases/download/latest/Xidi.zip on github.com/ThirteenAG/Xidi) instead of upstream Xidi. No GitHub API call is needed any more
* Docs, PLAN.md and maintenance.md say why, and when to switch back to upstream
* PLAN.md marks what the phase 1 test confirmed: loader, install paths, saving and loading, sound, steady 60 FPS, pad and keyboard, installer

Why: In-game test. With upstream Xidi any pad input closed the game, with nothing logged; the keyboard was fine. The fork's build (byte for byte the one FusionFix ships) worked. The fork adds force-feedback condition effects and action mapping; the missing effects are the likely cause.

## 2026.12.02 - SH3 crash log

* sh3_linux.log now records any crash: the exception, the DLL and offset it happened in, the registers, and the return addresses on the stack with their DLLs. Off with the log ([Log] Enabled = 0)

Why: The first in-game test crashed on any pad button press with nothing in the logs. This names the DLL that crashed without a debugger or a terminal.

## 2026.12.02 - SH3 phase 1: our own patch

* New sh3_linux.asi for Silent Hill 3, replacing Steam006's PC Fix and SilentHill3.FusionFix with one patch of our own. Phase 1: install paths without the registry, no safe mode reset, no white window edge, steady 60 FPS, a 30 FPS option, 30 FPS in the mirror room (room 0xCD, found from the game's own mirror check), intro skip, SH2 references, sounds without reverb when Wine has no DirectSound effects, startup sound waits, audio thread affinity
* New dinput8.dll: our own loader. It loads scripts\*.asi at the game's entry point and hands DirectInput to Xidi
* New sh3_linux.sh: finds or creates the bottle, finds or copies the game, checks sh3.exe's SHA-256, moves other patches' files into a dated backup, installs the patch and the newest Xidi, sets the dinput8 override and the install paths, adds shortcuts, writes a manifest, and undoes all of it with -u
* sh3_linux.log records Wine, the Direct3D 8 path, the loader, Xidi and the sh3.exe hash; a conflict check logs other patches' files and shows one message box
* Shared code: the OTS camera, key names and a SHA-256 moved into common/, with an absolute-orbit mode for the SH3 camera and new tests in the check job
* Silent_Hill_3/PLAN.md lists every feature of both old patches with its phase

Why: The SH3 patch is now ours instead of a setup around other patches. FusionFix's code is GPL-3.0 like this repo, so its fixes are ported with credit; Steam006's is closed, so its features come from our own reverse engineering in later phases.

## 2026.12.02 - v1.0.0 - Docs and log

* The re-orbit log line says "behind James" in glued mode instead of claiming it starts from the game camera's view
* README status and Tested on now reflect the v1.0 play-testing on Kubuntu with GE-Proton11-1
* RE_NOTES marks the hooks confirmed in game

Why: Everything was confirmed working in game; the docs and one log line still described earlier states.

## 2026.12.02 - Glue James to the camera

* New setting GlueToCamera, on by default: with 3D controls James always faces where the camera looks, standing or walking, with a quick smooth turn. Walking from against a wall or object now goes where the camera looks
* With GlueToCamera on, the camera starts behind James when entering a room, so he does not spin to face the game camera's angle
* A locked auto-aim target still turns him to the target. GlueToCamera = 0 brings back the free orbit with TurnWithCamera

Why: In-game test. In free orbit, turning the camera and walking from against an object kept James walking into it, because a blocked James never registers as moving.

## 2026.12.02 - Wall collision

* Camera collision now also uses the game's full line query (0x526A90 on v1.0), the one enemies use for line of sight, so building and room walls stop the camera. The floor query stays for floors; the nearer hit wins
* Recorded the in-game confirmations: aim state 0x1A is weapon raised, health at actor + 0x13C read 200 of 200 and 100 of 100

Why: In-game test of the collision build. Floors stopped the camera but walls did not, because the first query only tests floor faces.

## 2026.12.02 - Collision, aiming, auto-aim and health

* Camera collision through the game's own line query (0x526910 on v1.0): the camera pulls in front of walls instead of passing into the void. Collision = 0 still turns it off
* Aim framing: James's action state (0x1A to 0x1C) counts as weapon raised; the camera eases to AimDistance and AimShoulder, and with no target locked James turns to the camera's direction. Aim on and off are logged with the state value
* Auto-aim: the first pick prefers the enemy nearest the camera's centre, by reordering the game's candidate list for that one call
* Health (actor + 0x13C) hands back to the game camera at death; health and maximum are logged once for checking
* Removed ControlTypeRead and MovementHeading from the address table: the camera getters replaced both

Why: The remaining items after the first full play session on v1.0.

## 2026.12.02 - Forward is where the camera faces

* 3D controls: when James starts walking forward, he turns quickly to the camera's direction, then turning the camera steers him. Backing up and turning in place are unchanged
* 2D controls now move relative to this camera instead of the fixed camera, by redirecting the two camera getters 2D movement uses
* The log names the control type and what it means for movement

Why: Fourth in-game test. Pushing forward walked James his own way, not where the camera looked.

## 2026.12.02 - Turn with camera: latch and narrower cone

* Steering now latches: it starts when James starts walking with the camera behind him, or after a recentre while he walks, and lets go when he stops, aims, or turns out of the cone on his own
* Swinging the camera behind James mid-walk no longer grabs him, so looking around while walking works
* Cone narrowed from 60 to 30 degrees and made a setting, TurnWithCameraAngle (5 to 90)

Why: Third in-game test. The cone was too wide, and sweeping the camera into it mid-walk started turning James.

## 2026.12.02 - Turn with camera

* New setting TurnWithCamera, on by default: while James walks or runs with the camera within 60 degrees of his back, turning the camera turns him by the same amount
* Standing still, aiming, or with the camera at his side or in front, the camera still orbits freely

Why: Second in-game test. Turning while walking meant turning both sticks at once.

## 2026.12.02 - Camera fixes from the first in-game test

* World scale corrected to 500 units per metre. The camera sat at twice the intended height and looked over James's head
* Distance default is now 3.2 m, the framing that looked right in the first test, now in real metres
* The FOV is held steady while the OTS camera is on. The game zooms per camera angle, which made the view zoom whenever the fixed camera would have cut
* The camera keeps its angle through menus, prompts and alt-tab, and only starts again from the game camera's view after a room change, cutscene, scripted camera move, load or toggle
* Removed the frame-hitch reset, which could swing the view on a stutter

Why: First in-game test on v1.0 under GE-Proton11-1. The hooks worked; the framing and zoom did not.

## 2026.12.02 - Backend overhaul

* Found the camera pipeline in sh2pc.exe v1.0 by static analysis: the view build (FrameHook), the camera world matrix (ViewMatrix), the game camera's look-at point (CameraTarget), the camera mode switch (CameraMode) and James's heading (JamesYaw)
* The frame hook is now an inline hook at the start of the view build that writes our matrix first, instead of a call-site patch after it
* The camera hands back to the game for scripted camera modes, and restarts from where the game camera was looking after menus and loads
* World axes confirmed from code; world scale set to 1000 units per metre, provisional
* RE_NOTES.md: the v1.0 camera pipeline, how each entry was found, and the checks for the first test

Why: The camera could not turn on without these addresses. With them it runs on v1.0, so the next step is testing in game.

## 2026.12.01 - Initial build

* SH2EE OTS Camera: sh2_ots.asi, loaded by SH2EE's own plugin loader, with version detection, SH2EE's address patterns, the camera itself, Raw Input mouse, right stick, hotkeys, room exclusion list and a log beside sh2pc.exe
* The camera stays off until the remaining sh2pc.exe addresses are found; RE_NOTES.md lists them
* Shared plugin code in common/: pattern scanner, MinHook wrapper, INI reader, log, Raw Input mouse, XInput, Wine detection
* Repo skeleton: README, LICENSE (GPL-3.0), maintenance.md, build workflow, export and import checks, packaging, camera math test

Why: Sh2cammod is closed source and fails under Wine. This replaces it with code we can maintain, and lays down the build, docs and release flow both mods share.
