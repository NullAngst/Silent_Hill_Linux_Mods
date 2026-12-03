# sh4_linux plan

The GOG release (1.0 v7) is the target. GOG fixed a lot already (hauntings, 30 FPS cutscenes, widescreen resolutions, movie playback, controller list), so this patch covers what it did not, and is checked in game before going further.

| Feature | Status |
|---|---|
| Loader (`dinput8.dll`, shared with SH3), log, crash dumps, exe check | built |
| Setup script: Heroic, Steam (Proton), Bottles; GOG's controller wrapper swapped for Xidi | built, tested on a fake game folder |
| Update script (`sh4_update.sh`) | built, tested on a fake game folder |
| Runs from a copied folder (GOG's registry key answered when missing) | built |
| Analog sticks (the PS2 analog code fed the real stick) | built |
| First person pitch linear | built |
| Rumble through Xidi | built |
| Over-the-shoulder camera outside the apartment | built |
| Widescreen, picture and sound | in-game checks first (README), fixes after |
| Save backups and restore, as in SH3 | next, once the game runs |
| Photo mode, as in SH3 | later |

## Not planned

- 60 FPS: the game's logic runs per frame, and the one attempt (Nemesis's wrapper) breaks combat and the final boss.
- Replacing GOG's graphics or movie wrappers.

## In-game checks

GOG's release already does widescreen, its own picture settings and new movie playback, and changed the sound in v5. Whether anything there still needs fixing has to be seen and heard. Play a little in each place below and report what you find, with `sh4_linux.log` attached.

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
