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
- PulseEvent only releases threads waiting at that moment, so a pulse while the worker is busy is lost. The fix turns the pulse into `SetEvent` and clears the event after the worker's wait returns.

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
