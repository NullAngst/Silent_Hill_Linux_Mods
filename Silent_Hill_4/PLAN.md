# sh4_linux plan

The GOG release (1.0 v7) is the target. GOG fixed a lot already (hauntings, 30 FPS cutscenes, widescreen resolutions, movie playback, controller list), so this patch covers what it did not, and is checked in game before going further.

Status: **confirmed in game** means played through Heroic on Kubuntu with GOG v7. **Built** means in the zip, not yet checked in game.

| Feature | Status |
|---|---|
| Loader (`dinput8.dll`, shared with SH3), log, crash dumps, exe check | confirmed in game |
| Setup script, Heroic (`-p`) | confirmed in game |
| Setup script, Steam (Proton) and Bottles | built, tested on a fake game folder |
| Update script (`sh4_update.sh`) | confirmed on a real install |
| Runs from a copied folder (GOG's registry key answered when missing) | built |
| Analog sticks (the PS2 analog code fed the real stick) | confirmed in game |
| First person pitch linear | confirmed in game |
| Rumble through Xidi | confirmed in game |
| Over-the-shoulder camera outside the apartment | confirmed in game |
| Widescreen | confirmed in game: GOG's own works, nothing to fix |
| Picture and sound | in-game checks below, fixes after if needed |
| Save backups (`[Saves] Backups`) and restore (`sh4_linux.sh -s`) | built; restore tested on a fake game folder |
| Photo mode: free camera, stopped time, field of view, roll, walls, thirds grid, PNG photos | built |
| Photo mode: hiding the interface | not yet: the game's 2D drawing is not mapped |
| Minimap from the game's collision file (box tree polygons, live polygon lists), remembered between sessions | built, not yet tested in game |
| Debug logging (`[Log] Debug = 1`) | built |

## Not planned

- 60 FPS: the game's logic runs per frame, and the one attempt (Nemesis's wrapper) breaks combat and the final boss.
- Replacing GOG's graphics or movie wrappers.

## In-game checks

GOG's release already does widescreen, its own picture settings and new movie playback, and changed the sound in v5. Whether anything there still needs fixing has to be seen and heard. Play a little in each place below and report what you find, with `sh4_linux.log` attached.

**Widescreen:** confirmed working with GOG's own code; nothing to fix.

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

**Photo mode** (F4, or L3 + R3):

1. Outside, during free play: does it open, does the scene stay drawn with time stopped, and does the camera move and look with the mouse, keys and pad?
2. The same in the apartment, first person.
3. Field of view and roll: does the picture change? Walls: Solid stops the camera, Pass through does not.
4. Time: Running lets enemies move while Henry ignores input; Stopped holds everything.
5. Take a photo: a PNG in `sh4_linux_photos`, without the panel.
6. Leave: the game's camera and field of view come back as they were, and Esc or B does not also open the menu.
7. One stick click alone still evades or opens the map.

**Saves:** save in game, then look for `Saves: backed up sh4.sav` in the log and a copy in `save/sh4_linux_backup`. Close the game and try `sh4_linux.sh -s`.
