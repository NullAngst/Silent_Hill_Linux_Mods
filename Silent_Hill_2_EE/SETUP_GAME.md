# Setting up Silent Hill 2 Enhanced Edition on Linux

This gets Silent Hill 2 with the Enhanced Edition project (SH2EE) and our over-the-shoulder camera running on Linux, in a Bottles bottle or through Steam and Proton. It links everything you need except the game itself.

## Where the game files come from

Nothing here ships or downloads the game. `sh2_linux.sh` gets your own copy in one of three ways:

- **Copied into a bottle:** `-g` points at the folder holding your `sh2pc.exe`. The script makes the bottle if it does not exist and copies that folder into it. It copies once: run it again and it uses the copy in the bottle, so the saves you made since stay.
- **Already in a bottle:** you installed the game into a bottle yourself. Leave out `-g` and name the bottle with `-b` (or point `-c` at its `drive_c`); the script finds `sh2pc.exe` inside it. With no game in the bottle and no `-g`, it asks for the folder and copies it in.
- **In place, for Steam and Proton:** `-p -g` uses the folder where it is and copies nothing.

## The quick way: sh2_linux.sh

`sh2_linux.sh` does every step below for you. It downloads SH2EE's own setup tool and runs it inside the bottle (or through Proton), where you pick the SH2EE parts in its window as usual. Then it turns on SH2EE's plugin loading, sets the DLL overrides SH2EE needs, installs the camera, and adds the shortcuts.

1. Download `sh2_linux.sh` from this repo's releases: [github.com/NullAngst/Silent_Hill_Linux_Mods/releases](https://github.com/NullAngst/Silent_Hill_Linux_Mods/releases).
2. Make it runnable: `chmod +x sh2_linux.sh`
3. For Bottles, point `-g` at your game files, since that copies them into a new bottle: `./sh2_linux.sh -g ~/Games/Silent\ Hill\ 2`. I keep mine in `~/Games`, so in my case that is the path. Use whichever folder yours are in.
3.5. For Steam and Proton, add `-p`. The game stays where it is, and the script prints the Steam launch options to paste: `./sh2_linux.sh -p -g ~/Games/Silent\ Hill\ 2`
4. When the SH2EE setup tool opens, install what it offers and close it. The script carries on from there.

Options: `-b` names an existing bottle, `-c` points at a bottle's `drive_c`, `-r dxvk` makes a new bottle use DXVK instead of WineD3D, `-e` runs a local `SH2EEsetup.exe` (also the way to update SH2EE later), `-z` installs the camera from a local zip, `-u` removes the camera, `-y` takes the defaults. `./sh2_linux.sh -h` lists them all.

Now Silent Hill 2 runs with SH2EE and the camera. Open "SH2EE Config" once to set your resolution, then play.

To update the camera later, `sh2_update.sh` (in the releases) takes the game folder and touches nothing else: `./sh2_update.sh "/path/to/the/game folder"`. It keeps your `sh2_ots.ini` and puts the newest example beside it as `sh2_ots.ini.new`. SH2EE itself updates through its own setup tool (`-e`).

## By hand, in Bottles

These are the same steps the script takes, if you would rather see each one.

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

Now Silent Hill 2 runs in its own bottle with SH2EE, and SH2EE will load any `.asi` file you put beside `sh2pc.exe`. Head to [README.md](README.md) to put in the camera by hand.

## Notes

- Bottles names the folder after the bottle with spaces swapped for hyphens, so this bottle lives in `~/.var/app/com.usebottles.bottles/data/bottles/bottles/Silent-Hill-2-Enhanced-Edition/` with Flatpak Bottles. The native package uses `~/.local/share/bottles/bottles/` instead.
- If the game will not start after step 6, check the overrides again: each of the five has to say native first.
