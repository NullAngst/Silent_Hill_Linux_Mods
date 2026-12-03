# sh4_linux: Silent Hill 4 on Linux

A patch for the GOG release of Silent Hill 4: The Room (1.0 v7), built to run on Linux through Heroic, Bottles or Steam's Proton, and still fine on Windows. It brings back the analog sticks the PS2 game had, adds an over-the-shoulder camera outside the apartment, and logs what the in-game checks for widescreen, picture and sound need.

Status: built, not yet tested in game. Everything below says what it should do; the [in-game checks](#in-game-checks) are how we find out.

Setup is in [SETUP_GAME.md](SETUP_GAME.md).

## What it does

- **Analog sticks.** The PC port turns each stick into on/off presses, so Henry either stands or runs and the camera jumps. The PS2 game's analog code is still in the exe; the patch feeds it the real stick, so walking speed and turning follow how far you push. Whatever you bound in `SH4Config.exe` stays bound.
- **First person looking.** Looking up and down responds the same way as turning (the port squared it, so small moves did almost nothing).
- **Xidi instead of GOG's controller wrapper.** GOG's wrapper only knows the pads on its list; Xidi takes anything XInput. Rumble goes to the pad through Xidi.
- **Over-the-shoulder camera** in the third person sections, turned with the right stick or the mouse, the same camera as our SH2 and SH3 mods. Henry walks where the camera faces. Readying a weapon pulls it in; with no enemy locked on, Henry turns to where the camera looks. The apartment's first person views, cutscenes, scripted cameras, menus, the item ring and the map stay the game's own. F2 turns it off and on, F3 swaps shoulders, LT or a right stick click puts it behind Henry.
- **Runs from a copied folder.** The game refuses to start without GOG's registry entries; when they are missing, the patch answers for them.
- **Logs** in `sh4_linux.log` beside the game, and a crash dump if it crashes.

GOG's own `d3d8.dll` (graphics, widescreen, settings in `dxcfg.ini`) and `dshow.dll` (the movie player) stay and do their jobs.

## In-game checks

GOG's release already does widescreen, its own picture settings and new movie playback, and changed the sound in v5. Whether anything there still needs fixing has to be seen and heard. Play a little in each place below and tell me what you find, with `sh4_linux.log` attached.

**Widescreen** (16:9 or wider):

1. The apartment, first person: are the room's sides cut off or stretched compared with 4:3? Circles (the hole in the wall, the peephole) should be round.
2. Outside, third person: is the view wider than 4:3 (more on the sides), or the same picture cropped top and bottom?
3. A cutscene: black bars at top and bottom? Anything stretched?
4. The map and the item ring: stretched sideways?
5. The pause menu, the scrapbook, a document: stretched, or centred at 4:3?
6. A movie (the opening): its own shape, or stretched?

The log's `Check:` line gives the game's display size, the 3D camera's aspect constant and angle; set `CheckSeconds = 10` under `[Log]` for a line every 10 seconds while you look.

**Picture:**

1. Film grain: visible in the apartment and outside? (Reported missing at high resolutions.)
2. Blur in the apartment's hauntings and the depth-of-field in first person: present?
3. Shadows: Henry's shadow soft or hard-edged?
4. Brightness: does the default look right, or crushed?

**Sound:**

1. A cutscene: does its sound fade out at the end, or cut off?
2. The title and pause menus: is there an ambient background sound?
3. Dialogue: loud enough against the music and effects?
4. Hauntings: do the sounds play (the radio, the crying, the knocking)?
5. Panning: does a sound to the left come from the left?

The log names the DirectSound, Direct3D and movie DLLs in use, so a difference between Proton, Heroic's Wine and Bottles shows up.

**Controls**, while you are there: Henry should walk slowly with a light push and run with a full one; turning should follow the stick; the shoulder camera should turn smoothly and stop at walls; rumble should come through.

## Settings

`scripts/sh4_linux.ini` in the game folder. A missing key uses the default.

| Section | Key | Default | What it does |
|---|---|---|---|
| Input | AnalogSticks | 1 | The sticks move Henry and the camera by how far they are pushed. 0 = the port's on/off sticks |
| Input | StickDeadzone | 0.2 | Dead zone of both sticks, 0 to 0.9 |
| Input | LinearLookPitch | 1 | First person: looking up and down responds like turning |
| Input | Rumble | 1 | The game's rumble, through Xidi |
| Input | MouseSensitivity, StickSensitivity | 1.0 | Shoulder camera, 0.05 to 10 |
| Input | InvertX, InvertY | 0 | Shoulder camera |
| Camera | Enabled | 1 | The shoulder camera on at start (F2 flips it) |
| Camera | Distance | 2.0 | Metres behind Henry |
| Camera | Height | 0.0 | Metres above shoulder height |
| Camera | Shoulder | 0.45 | Metres to the side; negative = left |
| Camera | AimDistance, AimShoulder | 1.3, 0.55 | While a weapon is readied |
| Camera | FieldOfView | 0 | Vertical degrees, 30 to 110; 0 = the game's own. Untested with GOG's widescreen, so leave it at 0 until the checks are done |
| Camera | Smoothing, SmoothingSpeed | 1, 8 | Ease distance and side changes |
| Camera | Collision | 1 | Pull the camera in front of walls |
| Camera | AimWhereLooking | 1 | Readying a weapon with no target turns Henry to the camera's view |
| Keys | Toggle, SwapShoulder | F2, F3 | F1-F24, A-Z, 0-9 and the other names SH3's README lists |
| Log | Enabled, CrashDump | 1, 1 | `sh4_linux.log`, and a dump if it crashes |
| Log | CheckSeconds | 0 | The display check line every N seconds while playing; 0 = only when the size changes |

`Xidi.ini` in the game folder sets the pad layout; it matches GOG's, so the game's own control settings need no changes:

| Pad | Does | Pad | Does |
|---|---|---|---|
| A | Action, confirm | B | Run, cancel |
| X | Items | Y | Scrapbook |
| LB / RB | Step left / right | LT | Camera behind Henry |
| RT | Ready weapon | Back | Item info |
| Start | Pause, skip | LS click | Evade |
| RS click | Map | Sticks | Move and turn / camera |

## Troubleshooting

- **No `sh4_linux.log` beside the game:** the patch did not load. The `WINEDLLOVERRIDES` setting from the setup is missing (Heroic, Steam), or `dinput8` is not native, builtin (Bottles). `sh4_loader.log` shows whether the loader ran.
- **"The game is not properly installed":** the patch did not load (same fix), since it answers that check when it runs.
- **Pad does nothing:** the log's `Xidi:` line should say present. Steam Input users: let Steam present the pad as an Xbox pad.
- **A NOT FOUND line:** the exe is not GOG v7, or GOG changed it. The features that need that lookup stay off; report it with the log.
- **Undo everything:** `./sh4_linux.sh -u` with the same `-p -g` or `-b` as before. GOG's `dinput8.dll` comes back.

## Credits

- ThirteenAG and the WidescreenFixesPack contributors: SilentHill4.FusionFix (GPL-3.0) mapped the input, camera and registry code this patch changes. The patterns, the camera hook point and the analog stick approach are ported from it, with credit in each source file.
- Samuel Grossman's Xidi (BSD 3-Clause), in ThirteenAG's fork, for the pad.
- MinHook (BSD 2-Clause) for the hooks.
- GOG, whose v5 to v7 updates fixed much of the port already.
