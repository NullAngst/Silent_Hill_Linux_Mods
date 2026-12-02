# RE notes for sh2_ots

What the OTS camera needs from `sh2pc.exe`, what is already known, and how to find the rest. Every address the plugin uses lives in `addresses.cpp`. This file is the record of how each one was found, so the next person can find it again after a game or SH2EE update.

## Status

| Entry | What | Source | v1.0 | v1.1 | DC |
|---|---|---|---|---|---|
| RoomId, CutsceneId, EventIndex, MenuEvent, FullscreenImageEvent, LoadingScreen, TransitionState, JamesPosX, CameraPosY, CameraFov, ControlType, SearchViewFlag, EnableInput, BoatFlag | Game state and positions | SH2EE patterns | SH2EE | SH2EE | SH2EE |
| FrameHook | Per-frame call to take over | new RE | | | |
| CameraTarget | Game camera look-at point | new RE | | | |
| ViewMatrix, CullView | Finished view matrix and the culling camera | new RE | | | |
| JamesYaw | James heading | new RE | | | |
| JamesHealth | Dead check | new RE | | | |
| CameraMode | Normal follow vs scripted | new RE | | | |
| AimState | Weapon readied | new RE | | | |
| SegmentQuery | Ray against level collision | new RE | | | |
| ControlTypeRead | Where movement reads 2D/3D | new RE | | | |
| MovementHeading | Stick to world direction | new RE | | | |
| TargetSelect | Auto-aim pick | new RE | | | |
| UnitsPerMetre, axes | World scale, which way is up, yaw zero | new RE | | | |

"SH2EE" means SH2EE's own code finds it on that version. Nothing in this plugin has been run in game yet. Put your name or handle and the date in a cell when you confirm an entry in game.

## What the plugin does until then

It loads, logs every address it found or did not find to `sh2_ots.log`, and stays off. The game runs stock. The camera turns on only when every required entry resolves. Required: every SH2EE entry except BoatFlag, FrameHook, JamesYaw, CameraTarget or ViewMatrix, and a nonzero `UnitsPerMetre` in `addresses.hpp`. The rest degrade gracefully and the log says how.

## Rules for filling an entry

1. Find it on one version, confirm the shape described below, and write what you found in the section for that entry here.
2. Make a byte pattern that matches exactly once in `.text`. Wildcard every absolute address and every call/jump offset with `?`. Check it hits once with x32dbg's pattern search or Ghidra's memory search.
3. Find the same code on the other two versions and record each address in `at[]`. If you only have one version, put 0 for the others; the plugin then searches the whole `.text` for a unique hit.
4. Change the `"none"` in the `verified` field to the versions you checked.
5. Run the game, check `sh2_ots.log` shows the entry found at the address you expect.

The code that uses an entry assumes the shape written here. If SH2's real shape differs, change the code in `ots.cpp` in the same commit as the pattern.

## Tools

- Ghidra on `sh2pc.exe` for static work. Load at image base 0x400000; the exe has no relocations.
- x32dbg and Cheat Engine for live work. Both run under Wine in the same bottle as the game; add them with Run Executable.
- SH2EE's source for names: `Patches/Common.cpp` has dozens of found addresses with comments, `Patches/Patches.h` has the room, cutscene and event enums.
- The PH2 map editor (pmttavara/ph2) for level geometry and collision data, and for measuring distances in game units.

Never commit `sh2pc.exe`, a dump of it, or a Cheat Engine table with Konami data.

## Settled questions

**Does SH2EEconfig.exe expose LoadPlugins?** Yes. `Launcher/config.xml` in SH2EE has a Plugins section with "Enable loading ASI plugins" (LoadPlugins), "Only load ASI plugins from the plugin folders" (LoadFromScriptsOnly) and "Load 3rd party d3d8.dll from the plugin folders". The README tells people to tick the first one in the config tool.

**Does the scripts folder lookup work?** Not the way its name suggests. `LoadASIPlugins()` in `Common/LoadModules.cpp` does `SetCurrentDirectory(selfPath)` and then `SetCurrentDirectory(L"\\scripts")`. A path starting with a single backslash is relative to the root of the current drive, so this looks in `C:\scripts` and `C:\plugins`, not in `<game>\scripts`. It only matches the game's own scripts folder when the game sits at the root of a drive. Same on Wine, which follows Windows path rules. So: the files go beside `sh2pc.exe`, and `LoadFromScriptsOnly` must stay 0. Untested in game; read from source.

**When does SH2EE load plugins?** Near the end of its startup patching, still inside its `DllMain` (the game's static import of d3d8.dll). So `InitializeASI()` runs under the loader lock, before the game's main loop. That is why the plugin does nothing there except read the INI, scan memory and write patches. Windows, threads and xinput1_3.dll are only touched from the first frame on.

**Raw Input and DirectInput.** The spec said a message-only Raw Input window would not fight SH2EE's DirectInput. That is wrong under Wine and likely on Windows too: only one window per process can receive raw mouse input, and Wine's dinput8 registers its own hidden window (`DIEmWin`, in `dlls/dinput/dinput_main.c`) when the game acquires the mouse. Registering ours would take the mouse away from the game. `common/rawmouse.cpp` never replaces an existing registration: it registers its own window only when nobody holds the mouse, and otherwise subclasses the window that does and reads WM_INPUT as it passes. ThirteenAG's FusionFix does the first half of this for SH3. The log line "Raw mouse:" says which path it took; check it in the first test, and check the game's own mouse still works in menus afterwards.

## Recommended order

1. UnitsPerMetre and axes. Cheap, and every distance depends on it.
2. JamesYaw.
3. CameraTarget, and test strategy A by hand in Cheat Engine. If it works, ViewMatrix, CullView and MovementHeading are not needed.
4. FrameHook. At this point the camera runs.
5. AimState, SegmentQuery, ControlTypeRead, TargetSelect, JamesHealth, CameraMode.

## Entries

### UnitsPerMetre and axes

Constant in `addresses.hpp`, not an address. 0 keeps the camera off.

Assumed, from SH3: Y points down, yaw 0 looks along +Z, yaw grows towards +X, angles in radians. SH3 uses 500 units per metre. SH2 does not have to match.

How: in the PH2 map editor, measure a standard door frame or a stair step in game units and compare with real sizes (a door is about 2.0 m, a step about 0.18 m). Cross-check in game: James's Y from `JamesPosX + 4` changes by about one step height per stair. Walk forward in a straight corridor and see which of X and Z changes. Jump down a level and confirm Y grows going down.

`ShoulderHeightMetres` in `ots.cpp` (1.45) assumes James's origin is at his feet. Check that while you are here.

### FrameHook

Shape: the address of an `E8 rel32` call instruction in the main loop, after the game camera's update for the frame and before anything reads the camera for drawing, culling or movement. The callee is `void __cdecl f(void)`: no pushes right before the call, no `add esp` after it, nothing reads EAX after it.

The plugin replaces that call with its own function, calls the original first, then runs the camera.

How: in x32dbg, hardware write breakpoint on the camera eye (CameraPosY - 4; the address is in the log). The function that writes it is the camera update. Walk up the call stack to the per-frame loop and look at the calls that follow the camera update. Pick one that fits the shape and runs every gameplay frame. Test: break there and change the eye in memory; the next drawn frame must show the change.

### CameraTarget (strategy A)

Shape: three floats, the game camera's look-at point, world units.

Why it matters: if the game builds its view matrix, its culling volume and its 2D movement basis from eye plus target, writing both after the camera update moves all three at once. That removes ViewMatrix, CullView and MovementHeading from the list.

How: look at the floats around the eye (CameraPosY - 4) and in the camera update function for a second vec3 that moves with what the camera looks at. In Cheat Engine, freeze eye and target to values of your choosing: if the view follows and the camera does not fight back within the frame, this is it. Check culling (no missing walls behind James) and 2D movement before calling strategy A done.

### ViewMatrix and CullView (strategy B)

Only needed if strategy A fails.

Shape: 16 floats, row-major D3D view matrix (world to camera, row vectors). `ots.cpp` writes `View::view`. If SH2 stores the camera-to-world matrix instead, write `View::world`. CullView is the matrix or camera the visibility test reads; same layout assumed.

How: break on `IDirect3DDevice8::SetTransform(D3DTS_VIEW)` in SH2EE's wrapper, see where the matrix comes from, and find where the game wrote it. For culling, the original game skips geometry the fixed camera never sees; look for the function that tests room or object bounds against a frustum and see which camera it reads.

Risk from the spec stands: this is the riskiest part. Fallback order: feed the visibility test our camera, then widen the culling volume, then the room exclusion list.

### JamesYaw

Shape: one float, James's heading in the same convention as the camera yaw.

How: SH2EE's James position is at actor base + 0x1C. The heading is very likely in the same actor struct. Cheat Engine: unknown initial value, turn James, changed value, repeat, restrict the scan to the struct. Check the unit (radians vs a 0..4096 or 0..65536 integer angle). If it is not radians, convert in `ots.cpp` (`s.yaw` read and `face_camera` write).

### JamesHealth

Shape: one float, at or below 0 when dead. Optional: without it, the input lock and the game over event catch most of a death.

### CameraMode

Shape: an int32 that holds one value while the game camera follows James freely and other values during scripted camera moves. Optional. When found, add the follow value as a constant next to UnitsPerMetre and check it in `inactive_reason()`.

### AimState

Shape: a byte, nonzero while a weapon is readied. With it, the camera eases to AimDistance and AimShoulder and James turns to face where the camera looks.

How: Cheat Engine changed/unchanged scans while readying and lowering a weapon. SH2EE's `GetWeaponRenderPointer` and `GetWeaponHandGripPointer` in `Patches/Common.cpp` point into the same area of memory.

### SegmentQuery

Shape: a function that tests a segment against level collision and gives the hit point. FusionFix's SH3 version is `int* __cdecl SegmentQuery(int* result, void* ignore, const float* from, const float* to, int mask)`. SH2's will differ; write a small adapter in `ots.cpp` that turns it into `SegmentFree` (fraction of the segment that is free, 0 to 1, or negative when it cannot answer) and set `freeFraction` from it.

Collision was sh2cammod's main crash source. Validate every pointer before calling it, and keep the `Collision = 0` switch working.

How: James's own movement has to stop at walls, so the player update calls it. Follow the code from the position write (JamesPosX) back to where a proposed move gets clipped.

### ControlTypeRead

Shape: the code that reads the control type (ControlType, 0 = 3D, 1 = 2D) for movement. The plan is a hook that reports 2D while the camera is active, without writing the saved option. If SH2 reads the byte directly in several places rather than through one getter, list every site here and patch them all.

Until it exists: 3D (rotational) controls work with the OTS camera as they are, since 3D movement is relative to James. 2D controls stay relative to the game's fixed camera. The plugin logs a note when the option is 2D. Do NOT work around this by writing 2D into ControlType: the game saves that byte with the options, and the spec says the saved option is never rewritten.

### MovementHeading

Only needed for strategy B. The point where 2D movement turns the stick into a world direction using the game camera's yaw. Rotate by our camera yaw instead while active.

### TargetSelect

The auto-aim pick. FusionFix re-orders the game's candidate list by angle from the camera's forward before the game picks, then puts the list back. Same idea here once the SH2 function and its candidate list are known.

## Other assumptions to check in the first test

- FieldOfView conversion in `ots.cpp` assumes SH2's FOV value is a projection distance with a half height of 224 (SH3's convention; SH2EE writes 448 to it in `ChangeClosetSpawn.cpp`). Only used when FieldOfView is not 0.
- Inactive rules in `inactive_reason()`: EventIndex 4 and MenuEvent 13 mean free gameplay; FullscreenImageEvent 2 is a prompt; EnableInput -1 means the player has control; SearchViewFlag 6 is the game's search view; TransitionState 0 or 3 (none, fading in). All from SH2EE's own use of these values.
- Hotkeys use GetAsyncKeyState and only fire while the game window is in front.
