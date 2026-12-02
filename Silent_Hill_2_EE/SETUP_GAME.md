# Setting up Silent Hill 2 Enhanced Edition in Bottles

This gets Silent Hill 2 with the Enhanced Edition project running in a Bottles bottle on Linux, up to the point where it is ready for mods. It links everything you need except the game itself.

When you are done here, go to [README.md](README.md) to install the OTS camera.

## Prerequisites

- Flatpak: [flathub.org/en/setup](https://flathub.org/en/setup)
- Bottles: [com.usebottles.bottles on Flathub](https://flathub.org/apps/com.usebottles.bottles)
- Flatseal: [com.github.tchx84.Flatseal on Flathub](https://flathub.org/apps/com.github.tchx84.Flatseal)
- Your Silent Hill 2 PC files, from your own disc install or a pre-installed copy. The folder holds `sh2pc.exe` and a `data` folder.
- `SH2EEsetup.exe` from the Enhanced Edition site: [enhanced.townofsilenthill.com/SH2](https://enhanced.townofsilenthill.com/SH2)

The Silent Hill on Linux guide covers where to get the PC files and more background: [borked.it/docs/linux/silent-hill.md](https://borked.it/docs/linux/silent-hill.md)

## Steps

1. Install Flatpak, then Bottles and Flatseal from the links above.
2. Open Bottles, click the + button and create a bottle named `Silent Hill 2 Enhanced Edition` with the Gaming environment.
3. Open Flatseal, pick Bottles on the left, and under Filesystem add the folder holding your game files and `SH2EEsetup.exe`, since the Bottles sandbox cannot see your files otherwise. I keep mine in `~/Games`, so in my case that is `~/Games`. Use whichever folder yours are in.
4. Back in Bottles, open the bottle and click Browse Files. Copy the game folder into `drive_c/Program Files/`, then put `SH2EEsetup.exe` beside `sh2pc.exe`.
5. In the bottle, click Run Executable and pick `SH2EEsetup.exe`. Install the modules it offers. It writes `d3d8.dll`, `d3d8.ini` and the rest beside `sh2pc.exe`.
6. Open the bottle's Settings, then Dependencies and Overrides (DLL overrides), and add each of these as "Native, then Builtin": `d3d8`, `dinput`, `dinput8`, `dsound`, `xinput1_3`. WITHOUT THE d3d8 OVERRIDE NOTHING FROM SH2EE LOADS.
7. In the bottle's Settings, turn DXVK off so the game uses WineD3D, which is what the Linux guide uses.
7.5. DXVK can work too. If fades or the pause screen look wrong with it, open `SH2EEconfig.exe` (next step) and set "Front buffer data capture method" to "Use DirectX". SH2EE's own note on that setting says DirectX is the only method that works on Linux.
8. Click Add Shortcut and pick `SH2EEconfig.exe` in the game folder. Run it, set your resolution and options, and click Save & Launch once to confirm the base game runs.
9. Turn on plugin loading. In `SH2EEconfig.exe`, go to the Plugins section, tick "Enable loading ASI plugins" and leave "Only load ASI plugins from the plugin folders" unticked. Or open `d3d8.ini` in a text editor and set `LoadPlugins = 1` under `[Plugins]`.

Now Silent Hill 2 runs in its own bottle with SH2EE, and SH2EE will load any `.asi` file you put beside `sh2pc.exe`. Head to [README.md](README.md) for the camera.

## Notes

- Bottles names the folder after the bottle with spaces swapped for hyphens, so this bottle lives in `~/.var/app/com.usebottles.bottles/data/bottles/bottles/Silent-Hill-2-Enhanced-Edition/` with Flatpak Bottles. The native package uses `~/.local/share/bottles/bottles/` instead.
- If the game will not start after step 6, check the overrides again: each of the five has to say native first.
