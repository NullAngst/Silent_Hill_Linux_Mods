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
