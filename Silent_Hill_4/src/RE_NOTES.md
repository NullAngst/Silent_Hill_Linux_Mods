# SH4 reverse engineering notes

Static work on GOG's `SILENT HILL 4.exe`, 1.0 v7 (December 2025), SHA-256 `1f846769ebc68f953bbe29936f9475b6f9facdef19abdeb404cf71c358f26833`. Image base 0x400000, no relocations, the 2004 build (link date 2004-07-28) patched in place by GOG. Addresses are for that build; the plugin finds everything by pattern.

Most of the patterns and their meaning come from ThirteenAG's SilentHill4.FusionFix (WidescreenFixesPack, `source/SilentHill4.FusionFix`, GPL-3.0). Every one the plugin uses was checked against this exe: all match once, except SegmentHit (two matches, the first is the one).

## GOG's changes around the exe

- `d3d8.dll`: "GOG.com DirectX 8 wrapper" 1.0.0.6361 (2025-01-28), Direct3D 8 to 9, reads `dxcfg.ini` (display, presentation, aspect, scaling, vsync, gamma, anisotropic, antialiasing, fpslimit).
- `dinput8.dll`: "GOG.com Input wrapper" 1.0.0.8538 (2025-11-18), SDL2 inside, pads by GUID in `goginput.ini`; also exports the XInput functions.
- `dshow.dll`: "GOG.com DirectShow wrapper" 1.0.0.2398 (2025-12-06), FFmpeg inside. The exe's COM imports (`CoCreateInstance` and the rest) were renamed to come from it.
- The 3D camera's aspect constant (`C7 46 48 imm` at `0x41D182`) is 1.1667 in GOG's exe; FusionFix's Hor+ code expects the retail 0.78125, and its zoom pattern (`83 C4 14 68 ? ? ? ? E8 ? ? ? ? 68`) has no match here. GOG reworked the widescreen code, so FusionFix's widescreen module does not apply as is. That is what the in-game checks are for.
- Also no match here: FusionFix's cutscene rate, stereo, language and resolution list patterns. GOG fixed the first two itself.

## Input

- `0x4074C0` (reached through `0x407C00`, the InputFrame pattern): once a frame, reads the keyboard (DirectInput, 256 bytes), the mouse (`DIMOUSESTATE`, deltas to `0x5FF270`/`0x5FF274`) and the pad (`DIJOYSTATE2`, size 0x110).
- Pad codes: `(DIJOYSTATE2 offset << 8) | kind`; kind 1 axis negative, 3 positive, 0x80 button, `0x20xx` d-pad. GOG's exe feeds code 0x08 from `lRy` and 0x14 from `lRx` (the retail exe used Z and Rz), so GOG's `input.ini` camera bindings `0x1401/0x1403` (right X) and `0x0801/0x0803` (right Y) are right for a pad with the right stick on Rx/Ry. Our `Xidi.ini` puts it there.
- `0x406F50`: an axis becomes on/off codes past ±300 (of the range the game sets).
- Bindings: 29 pairs (keyboard at `0x5FF2E0`, pad at `0x5FF358`), loaded from `input.ini` by `0x406480`; 21 digital actions, then 8 analog ones (turn right/left, forward/back, camera right/left/up/down). Index 13 of the digital ones is "camera behind".
- The analog actions set bits in the input object's `+0x38`; `0x4067C0` turns them into four 16-bit stick words at `+0x3C` (turn, move, camera X, camera Y), each bit a full ±0x7FFF. `0x407480` hands the words out; `0x553D20` (the PS2 analog code) turns them into floats at `0x1236C44` on, with a dead zone of 48/128 and full travel at 127/128 for the magnitude. The player's movement (`0x52EF61` and on: forward from the stick's Y, turn or strafe from its X) and camera read those floats through `0x4F8610`, `0x4F8660`, `0x4F86B0`, `0x4F8700`. The plugin rewrites the words after `0x407480` with the real stick.
- First person pitch: `D9 C0 D8 C9 DE CA` squares the input (`fmul st, st(1)`); `fabs` there makes it linear.
- Rumble: `0x553CB0(pad, motor)` on, `0x553CD0` off, `0x553CF0` stops all (its loop jumps back to `+3`, so its start cannot take a 5-byte hook; the plugin redirects its final call at `+0x1A` instead).

## Camera

- `0x4FF900`: the camera dispatch; `+0x1F` holds the task table `0x63D8C8`; entry 1, `0x5025D0`, is the outdoor (third person) camera.
- `0x4EF7C0` (ApplyCamera): copies the task's matrix `0xFD5B00` to the renderer's and sets its angle from `0xFD5B80` (radians, the horizontal angle of the 4:3 frame).
- Matrix rows right, down, forward, eye; about 200 units per metre; Y down.
- Player summary `0x10A1B70`: position at +0, yaw at +0x84, status at +0xC4 (3 to 5 with a weapon ready). Move intent `0x10A1A00`: +0x08 desired yaw, +0x50 ready weapon held.
- Camera-relative movement basis: `0x10A1910` (length) and `0x10A1918` (yaw).
- Collision: SegmentHit `0x561CD0(segment, plane)` and HitDistance `0x5042D0(t, segment, plane)`.
- State the shoulder camera waits on: game mode `0xFD5C20`, scene flags `0x10775DC` (bit 0) and `0x1077550`, control lock `0x10A1914`, third person `0xFD5BA4`, scripted camera `0x10835D8`, auto walk `0x10A1A80`, camera override `0x1084350`, game over `0xFD5BB0`, current character `0xFD5BA0` (+0x23C locked target).

## Main loop

- `0x414F61` on: the fixed-step main loop (FusionFix's message pump pattern sits in it). Each frame: `BeginScene` (device at `0x6E7D94`, vtable `+0x88`), `0x554390` (reads input through `0x407C00`), then `cmp [0xED576C], 0 / jne / call 0x42D1A0` and `cmp [0xED576C], 0 / jne / call 0x4EFBC0`, then sound streaming (`0x5697C0`, `0x56E950`), the fade, and `0x55ABF0` (end of frame, Present).
- `0x42D1A0`: the game update. Calls the mode function from the table at `0x611964` (mode 6 is in game, which runs `0x4EFB80` and its sub-mode table at `0x62BC64`), then the task list (`0x553850`), which holds the camera dispatch `0x4FF900` among the other tasks.
- `0x4EFBC0`: the scene drawing and what goes with it.
- `0xED576C` is only ever read, never written: a debug pause left in the build, which would skip both calls. Photo mode's stopped time skips only the update call (pattern `39 35 ? ? ? ? 75 05 E8`, the call at `+8`) and hands its own view to the renderer through ApplyCamera before the drawing.
- `0x55BE50` (SetFov, pattern from its start): stores the renderer's angle, clamped to 0.01 to 3.13 radians, at `[0x12E4160] + 0x40`; `0x55BE80` reads it. ApplyCamera passes `0xFD5B80` to it; the first person path (`0x4EF7F0`) only does when its angle is above 0, which is why `0xFD5B80` reads 0 there.

## Saves

- `0x407C10` builds the path: the exe's folder (`GetModuleFileNameA`), then `save\`, then `sh4.sav`, a single file holding every slot. `0x407DF0` opens it with read and write access for loading and saving alike, so the backups only follow files the game actually wrote to (`WriteFile`).

## DirectInput

- The input object (`0x406920` returns it) holds the keyboard at `+4` (256-byte `GetDeviceState`), the mouse at `+8` (`GetDeviceState`, 0x14 bytes, deltas to `0x5FF270`/`0x5FF274`) and the pad (`DIJOYSTATE2`). Photo mode's blocking takes `GetDeviceState` and `GetDeviceData` from the devices' vtables when the game makes them, as in SH3. With our `Xidi.ini`, L3 and R3 are buttons 10 and 11.

## Registry

The exe reads `HKLM\SOFTWARE\Konami\SILENT HILL 4\1.00.000` (`Install Path`, `Movie Install`, `Install Language`) through `RegOpenKeyA`/`RegQueryValueExA`, and stops with "The game is not properly installed." when it is missing. Its own paths are relative (`.\data\`, `.\movie\`, `save\`).
