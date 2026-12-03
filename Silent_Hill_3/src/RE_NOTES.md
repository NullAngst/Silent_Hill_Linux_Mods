# SH3 reverse engineering notes

Static work on the PC `sh3.exe` with SHA-256 `a51f956bd5be21fd704c4d19cf0674a175d002081da43b1d377be83226c36e5e` (image base 0x400000, no relocations, unpacked). Addresses below are for that build; the plugin finds everything by pattern.

## Conventions

The same as SH2: 500 units = 1 m, Y points down, yaw 0 looks along +Z, radians, row-major matrices with rows right, down, forward and eye.

## Rooms

- `0x464A20(room)`: the game's "does this room have a mirror" check. With room 0 it reads the current room from `0x00897E48`. It returns 1 for room 3 (the Central Square Shopping Center washroom where the game starts) and for room `0xCD`. The plugin's MirrorCheck pattern reads both the room variable (+9) and `0xCD` (+0x13) from this function.
- `0x0712C26C`: the room number in the save block. Polymega's SilentHillDatabase lists both it and `0x0072D2C0` as "current room index".
- `0x464900(room)`: room number to stage. Stage `s` covers rooms `[table[s], table[s+1])` with `table` at `0x006B7080` (signed 16-bit).
- `0x6B7100`: stage to area-name index, and `0x6B7128`: area-name strings (`mr`, `mu`, `tr`, `us`, `bc`, `br`, `bu`, `tg`, `am`, `cm`, `ot`, `cc`, `th`, `hp`, `hc`, `hu`, `tp`, `cr`, `cu`, `cz`). These are the `data/bg/` folder prefixes.
- Room `0xCD` is in stage 32, area `hu`, the Nightmare Hospital, which is where the storeroom with the mirror is. That is the room Steam006's `LimitFPSInStoreroom` caps.

## Collision

What the game's wall query (`0x4B1A10`, the shoulder camera's SegmentQuery) walks. The minimap reads the same.

- **Polygon records**, 0x50 bytes: byte 0 non-zero (in the scripted lists, 0 ends a list), byte 1 = 0 triangle or 1 quad, `+8` a surface type the query's mask tests (`0x200` and `0x800` get special treatment), corners as x, y, z, w at `+0x10`, `+0x20`, `+0x30` and (quads) `+0x40`. World coordinates, y down, 500 units to a metre.
- **Map blocks:** `0x7128040` non-zero while loaded; 16 slots at `0x7122440` (to `0x7122480`); a block with `+0x1C` = 0 is enabled. `0x4AD390` lists the enabled ones with cell 0 (one area, stage 12, picks cells by position instead, `0x4B1190`). A block has four polygon groups: the array at block + `[block+0x160]`, `+0x164`, `+0x168`, `+0x16C`, and 16 cells of index lists for each at block + `[block+0x20+4*cell]`, `+0x60`, `+0xA0`, `+0xE0`; -1 ends a list. `0x4AECB0` walks one list.
- **Scripted lists:** two sets of 0x84 bytes at `0x71279A0` (a count, then up to 32 list pointers), flipped each frame by `0x4ACA80` through the selector `0x7127AA8`; room code adds lists with `0x4ACC00` while the frame runs (static tables in the exe, picked by event flags), and the query reads the set the selector does not point at, `0x4AEE10`. A second pair at `0x71206C0` (0x44 bytes, selector `0x7126780`) is walked by `0x4AEFC0`; the minimap does not read it yet.
- `0x464900(room)` gives the room's stage from the table at `0x6B7080`; the minimap keeps one remembered map per stage.

## Player

- `0x0712C100`: pointer to Heather's object. Floats: x, y, z at 0, 1, 2; yaw at 5. (FusionFix's pattern.)
- `0x0712C18C`: motion state, the value the movement code's jump table switches on (`0x4D3BD4`). Set by `0x4C8F50(state)`, which keeps the previous one at `0x0712C194`. Values seen in code: 7, 8, 0x25 (weapon code checks it a lot), 0x26, 0x28, 0x2A. Not yet mapped to names; phase 2 logs it while testing glue.
- `0x0712C650`: aiming flag, and `0x0712C5A8`: locked target. (FusionFix's patterns.)

## Frame pacing

- `0x41B2C0`: waits for the frame interval. Takes no arguments; reads the interval in 1/60 s ticks from `0x0072C7E8` right after its prologue, so an inline hook at the start can change it. 2 = 30 FPS.
- `0x41B5D1`: `dec edx` in the pacing that counted a frame late; `inc edx` fixes it. (FusionFix.)

## Imports

`sh3.exe` imports `d3d8.dll` and `DINPUT8.dll` statically, so both load before the entry point. `DSOUND.dll` is imported by ordinal 11 (`DirectSoundCreate8`). The registry functions are the four `ADVAPI32.dll` imports at `0x0068A000`.

## Sound worker wake-ups

- `0x61238D`: `CreateEventA(NULL, TRUE, FALSE, NULL)`, a manual-reset event stored at `0x07175DF8`.
- The sound worker waits on it with `WaitForSingleObject(event, INFINITE)` at `0x612568`, `0x612AE1` and `0x613018`; the game wakes it with `PulseEvent` at `0x6124CC`, `0x612B7F` and `0x612DFE`.
- PulseEvent only releases threads waiting at that moment, so in theory a pulse while the worker is busy is lost. A fix that turned the pulse into `SetEvent` and cleared the event after each wait was tried and removed: under Wine it made startup and loading slower and in-engine cutscenes freeze and resume (confirmed in game by turning it off). The worker is fed by more than these pulses, so leaving the event set made it run when the game did not expect it. Wine's PulseEvent works for this game as it is.

## Difficulty

- `0x60D2A0`: new-game defaults. Riddle level at `0x070E66DF` (written 1, Normal), action level at `0x070E66DE` (written 2, Normal). Getters and setters at `0x60C360` to `0x60C3E5`. The game compares the action level with 2 and 3 (`0x60D3CB`, `0x60D3DF`). The values match Steam006's ActionLevel (1 Easy, 2 Normal, 3 Hard, 4 to 13 Extreme 1 to X) and RiddleLevel (0 to 2) settings; the log prints them to confirm.

## Health

- Heather's health is the float at player + 0x180 (`0x00898660`, SilentHillDatabase), damage taken at + 0x170.

## Message text

- `data/msg.arc`: magic `0x20030507`, file count, then 16-byte entries (offset, name id, size, size again: stored uncompressed).
- `data/arc.arc`: gzip. Inside, records of `u16 type, u16 size, body`: type 2 names an archive (`tex`, `msg`, `pic`, `sdb`, `chr*`, `bg*`) with its file count, type 3 maps a path to `u16 index, u16 archive`. English message files are the even entries 0 to 84 plus 258, 266 and 270; Japanese ones follow each English one.
- A message file: a table of 16-bit offsets in 2-byte units (the first entry is the message count, which is also the table's length), then the messages. A text page is the word `0x8000`, the text and `FF FF`, padded to an even length. After a page, `0x1000` means another page follows, `0x9000` (area text) or `0x8000` (system text) ends the message. Some messages start with one extra word, and some files keep more messages after the last one in the table.
- Japanese text is 16-bit glyph numbers: hiragana from `0x1B0`, digits from `0x172`, kanji higher.
- Encoding: space is 0x00, lowercase letters are ASCII capitals (0x41 to 0x5A), capitals are 0x20 lower (0x21 to 0x3A). `'` 0x07, `,` 0x0C, `-` 0x0D, `.` 0x0E, `?` 0x1F. 0xFF 0xFD is a line break, 0xFF 0xFF ends a string; 0x80 and 0x90 tokens mark message boxes.
- `0x4967D2`: the loader keeps the current files in two buffers of 0xA000 bytes, system text at `0x00B577F0` and area text at `0x00B61800`, and builds the path at `0x00B6B808`.
- English text says "Hope House" 23 times, in two files (`hospital_face_3f` and `memo`).
- `sewer_upper` message 51 repeats message 50 (the crushed body) in English; in Japanese it is Heather declining to take the full wine bottles. `TextFixes` puts our translation in.
- Steam006's DLL names these English files for its text fixes: `hospital_face_3f`, `subway_station`, `sewer_upper`, `apart`, `city`, `hospital_back_1f`. Our fixes come from our own reading of the text, so they need not match its list.

## Where Steam006's extras act

Steam006's PC Fix DLL is closed source. For the extras below we looked at what it changes in `sh3.exe` (its log strings name each patch, and its pattern searches point at the code), then read that code in `sh3.exe` ourselves and wrote our own. None of its code is used.

- **Items:** `0x496A20(item)` consumes one of an item. Items 9 to 21 are counted, as 16-bit counts at `0x0712CA8E + 2 * item` (9 to 13 loaded rounds, 14 to 18 spare ammo, the rest consumables); the possession bits are at `0x0712CA80`. The decrement is the 8 bytes at `+0x0E`; `Infinite` turns them into NOPs, as Steam006 does. `0x497883` reloads: spare ammo moves into the weapon up to the capacity table at `0x6BDD17`.
- **Costume password:** `0x5D7F90()` encodes the typed password (length at `0x00BCBFD9`, text at `0x00BCC00C`) with `0x5D79D0` and compares it with 12 entries of 16 bytes at `0x0071E1E8`. It returns the costume's number or -1. Steam006 replaced it with a counter; ours returns 0 to 11 in turn.
- **Pictures:** `0x4DC560(index, arg)` loads picture `index` from the path table at `0x006D0A48`. `0x6E` is `data/pic/sy/sys_title.tex` (the title screen), `0x6F` its `_tv` twin, `4` is `data/pic/am/am11_phh.tex` (the Harry and Heather photo).
- **Inventory background:** the sprite setup at `0x5DAFE5` draws it 256 units wide (`mov eax, 0x100` / `mov edx, -0x100`). Steam006 raises both. Not ported: the render target it samples was not found.
- **Restored audio:** Steam006 watches the game's debug log for the movie names `huxx.000` (Lisa's scene) and `muxx.000` (the TV scene), mutes the process with `waveOutSetVolume`, and has a 64-bit helper play `Lisa.mp3` or `TV.mp3` with MCI until the log shows `SD:PLAY SEQ(50102)`. For `ed_n.000` (the ending) it waits 95 s, then plays `SH3_20016.mp3` over the movie. The three `.000` files are encrypted movies, not sound files. Ours watches `CreateFileA` and `CreateFileW` for the same names, mutes only the game's DirectSound buffers, and plays the mp3 through a buffer of its own until the movie's file closes.
- **Extra options unlock:** Steam006 sets bytes `0x44` (to `0xFE`), `0x45` (to `0x3F`) and `0x48` (to 1) of `data.sys` when they are 0, but only with its own unencrypted save format. The game's encrypted `data.sys` would need its encryption reimplemented, so this is not ported.
- **Saves:** the game opens `data.sys` and the save files through `CreateFileA` (CRT and game code share the import), so the backups work from the import table without knowing the save code.
- **Rumble and button icons:** from FusionFix (GPL-3.0), ported: the pad array pointer from `0x412C00`, the input poll at `0x412D50`; text drawing at `0x5FE450` (glyphs), `0x5F9DA0` (measure) and `0x5F9CB0` (line).
- **Item texture page:** every area's `data/tmp/xxGB.tex` holds a 512 x 1024 page of item textures in the same layout. The First Aid Kit label sits at 212,544 (93 x 46 texels); its title is 12 texels tall. Bg archives hold 32-bit (BGRA) and 16-bit (1-5-5-5) textures behind a `FF FF FF FF 00 00 00 00` header: width and height at +8, bits per texel at +12, data size at +16, header plus data at +20.

## Photo mode

- **Camera matrix:** `0x4718B0(parent, matrix)` (the SetCameraMatrix pattern) copies the 16 floats to `0x0089E730` with `0x60BF10` (a plain 64-byte copy), the matrix the frame is drawn with. Rows right, down, forward, eye. Photo mode reads it once to start the free camera where the game's camera was, then sets its own each frame at the end of the camera update, as the shoulder camera does.
- **Stopping time:** the tick setter at `0x60DA50` (FusionFix's pattern) has a debug pause behind two pad button tests through `0x5FE970`: paused, it stores 0 ticks, 0.0 tick floats and 0.0 seconds, and the game draws the frame without moving anything. Photo mode writes the same values after the setter runs. The rate at `0x070E67C4` keeps its last value instead of the division by zero the debug pause leaves there.
- **Input:** `sh3.exe` takes keyboard, mouse and pad from DirectInput 8 (the pad through Xidi) and calls `GetKeyState` only for the three mouse buttons (`0x600A67`, keys at `0x721718`: 1, 4, 2) for the menu cursor. Photo mode zeroes keyboard and mouse states, centres every pad axis on the range the game set, drops button presses from buffered data but lets releases through, and answers `GetKeyState` with 0.
- **Interface:** every 4:3 interface element passes through the two 2D conversion functions widescreen.cpp hooks; effects and full-screen fades use their own stretch versions. Photo mode returns a point far off the screen for interface elements only.
- The game's per-pad input structs are 0xAD0 bytes at `0x070CA850`; `0x603A40` tests buttons and `0x603900` reads an analog value. Not used: blocking at DirectInput covers every path.
