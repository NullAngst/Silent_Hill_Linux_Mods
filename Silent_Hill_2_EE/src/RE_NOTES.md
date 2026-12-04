# RE notes for sh2_ots

What the OTS camera needs from `sh2pc.exe`, what is already known, and how to find the rest. Every address the plugin uses lives in `addresses.cpp`. This file is the record of how each one was found, so the next person can find it again after a game or SH2EE update.

## Status

| Entry | What | Source | v1.0 | v1.1 | DC |
|---|---|---|---|---|---|
| RoomId, CutsceneId, EventIndex, MenuEvent, FullscreenImageEvent, LoadingScreen, TransitionState, JamesPosX, CameraPosY, CameraFov, ControlType, SearchViewFlag, EnableInput, BoatFlag | Game state and positions | SH2EE patterns | resolved in game, GE-Proton11-1 | SH2EE | SH2EE |
| FrameHook | Start of the view build, 0x51FE50 | static RE | in game, 2026.12.02 | search | search |
| ViewMatrix | Camera world matrix, 01F8102C | static RE | in game, 2026.12.02 | search | search |
| CameraTarget | Game camera look-at, 01F81278 | static RE | in game, 2026.12.02 | search | search |
| CameraMode | Camera mode switch, 01F8DB60 | static RE | in game, 2026.12.02 | search | search |
| JamesYaw | James actor + 0x30, 01FB1030 | static RE | in game, 2026.12.02 | same struct | same struct |
| UnitsPerMetre | 500 | static evidence + first test | first test | | |
| ProjectionUpdate | Rebuilds projection after an FOV change, 0x5202B0 | static RE | static | search | search |
| FovTarget | Per-zone FOV target, 01F8DAB0 | static RE | static | search | search |
| CameraEyeGetter, CameraPointGetter | Camera getters 2D movement uses, 0x519B60 and 0x519AA0 | static RE | static | search | search |
| CullView | Only if culling ignores ViewMatrix | new RE | | | |
| JamesHealth | James actor + 0x13C, 01FB113C | static RE | 200 of 200 and 100 of 100 logged, 2026.12.02 | same struct | same struct |
| AimState | James action state 01FB7CE4, 0x1A = weapon raised | static RE | 0x1A confirmed, 2026.12.02 | search | search |
| SegmentQuery | Line query against floors, 0x526910 | static RE | floors stop the camera, 2026.12.02 | search | search |
| LineQuery | Full line query (walls), 0x526A90 | static RE | in game, 2026.12.02 | search | search |
| TargetSelect, AimTarget | First auto-aim pick 0x542910, locked target 01FB80C4 | static RE | static | search | search |
| Device | The game's Direct3D 8 device pointer, 00A32894 | static RE | static | search | search |
| MapSlots, MapLoaded | Map piece slots 00AC6E3C, collision loaded flag 01F96120 | static RE | static | search (first copy) | search (first copy) |
| ScriptedLists, ScriptedSelector | Collision lists room code adds, 01F95A80 and 01F95B88 | static RE | static | search (first copy) | search (first copy) |
| FrameTimeSet | Sets the frame's time step, 0x4477C0 | static RE | static | search | search |

"static" means found and pattern-checked (exactly one match) in sh2pc.exe v1.0, sha256 `f31a221779fadca4dae8fe758546ecde8b88a88fa6e80fad7dee115d2ef620e8`, but not yet confirmed in game. "search" means there is no known address for that build, so the resolver looks for a unique match in the whole `.text`. Put your name or handle and the date in a cell when you confirm an entry in game.

## What the plugin does now

Every required entry resolves on v1.0, so the camera runs. Required: every SH2EE entry except BoatFlag, plus FrameHook, JamesYaw, ViewMatrix and a nonzero `UnitsPerMetre`. The rest degrade gracefully and the log says how: no collision, no aim framing, the game's own auto-aim pick.

## The v1.0 camera pipeline

Traced statically on v1.0. Function addresses are v1.0; data addresses are the same at runtime since the exe has no relocations.

- `0x5193A0` is the per-frame camera entry, called from every stage's update (23 call sites). It switches on the mode at `01F8DB60`: 0 runs the gameplay solver, 1 to 3 build a scripted camera from angles with `0x51FD60`. Values above 3 reset to 0. Every path ends with a tail jump to `0x51FE50`.
- `0x51FA10` is the gameplay solver. It works on the struct at `01F811E0`: flags at +0x08 (`01F811E8`), eye at +0x5C (`01F8123C`), look-at target at +0x98 (`01F81278`), pitch and yaw at +0xB0 and +0xB4 (`01F81290`, `01F81294`), and its own camera matrix at +0xC0 (`01F812A0`).
- `0x51EA30` commits the solver's matrix with `0x51FEA0(0, &matrix)`, which copies 16 floats to `01F8102C` and clears the flag at `01F81028`. Mode 3 is a handheld variant that adds noise first.
- `0x51FE50` builds the drawn view: `0x5205F0` on the camera rig at `01F81000` (whose +0x24 points at `01F81028`), then copies the derived eye to `01F81150` and calls `0x5213F0` to pull pitch, yaw and roll back out into `01F81160`. Getters `0x51FD00` and `0x51FD30` hand those to the rest of the game (sound, effects and more; 37 and 4 call sites).
- `0x51FFD0(target, eye)` is the game's own look-at builder, unused on this path, and the clearest statement of the convention: yaw = `atan2(dx, dz)`, pitch = `atan2(-dy, sqrt(dx*dx + dz*dz))`, rotation = `0x521320`, which is D3DX-style Rx(pitch) × Ry(yaw) with row vectors. Its rows are right, down, forward, and the eye is the translation row. That is exactly `View::world` in `camera.cpp`.
- Helpers: `0x4482E0` sin, `0x4482F0` cos, `0x4482C0` atan2 of a vector's x and z, `0x4482D0` atan2, `0x448280` wraps an angle to -pi..pi, `0x447830` returns the frame time from `00932D48`.

So the plugin hooks the start of `0x51FE50` and writes its matrix to `01F8102C` right before the view is built. The solver keeps running underneath and keeps its own state, which is why handing back to the game camera does not jump.

## Live checks for the first test

1. The camera turns on in normal gameplay and the log says "OTS camera on".
2. Framing scale: the camera should sit just above James's shoulder at rest. First test with 1000 units per metre: twice too high. Now 500.
3. Mouse and right stick turn the camera; middle mouse and right-stick click swing it behind James.
4. James's heading: recentre should land behind his back, not beside him. If it lands 90 or 180 degrees off, JamesYaw's convention is wrong.
5. Culling: walk with the camera looking somewhere the fixed camera never looked. Missing walls, floors or enemies mean the visibility test does not follow the matrix; then CullView is needed.
6. 2D movement: with 2D controls, push up. If James walks away from the camera, 2D movement already follows the matrix and ControlTypeRead is not needed. If he walks relative to where the fixed camera was, it is.
7. Cutscenes, menus, doors and the boat hand back to the game camera and come back without a jump.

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

Done on v1.0: axes, scale, JamesYaw, CameraTarget, ViewMatrix, FrameHook, CameraMode, FOV, the camera getters, SegmentQuery, AimState, JamesHealth, TargetSelect. Next:

1. Confirm in game: collision near walls and in tight rooms, the aim state values, the health log line, and the auto-aim pick with two enemies on screen.
2. CullView only if walls, floors or enemies go missing with the camera somewhere the fixed camera never looked. Nothing missing so far.
3. Addresses for v1.1 and the Director's Cut, if someone with those builds tests and the whole-.text search fails. Without those executables there is nothing to check the patterns against.

## Entries

### UnitsPerMetre and axes

Constant in `addresses.hpp`, not an address. 0 keeps the camera off.

Axes are confirmed from code on v1.0 (see the pipeline section): Y points down, yaw 0 looks along +Z, yaw grows towards +X, angles in radians, pitch positive looking up.

Scale is 500 units per metre, the same as SH3. The first build guessed 1000 from the camera's round constants. In game that put the pivot at about twice the intended height, so the camera looked over James's head. The deciding evidence: the game's default chase camera (`0x519517` onward) aims 937.5 and 812.5 units above James's position (constants at `006C7898` and `006C7894`). That is 1.9 m and 1.6 m at 500 units per metre, head height, but waist height at 1000. James's origin is at his feet.

How: in the PH2 map editor, measure a standard door frame or a stair step in game units and compare with real sizes (a door is about 2.0 m, a step about 0.18 m). Cross-check in game: James's Y from `JamesPosX + 4` changes by about one step height per stair. Walk forward in a straight corridor and see which of X and Z changes. Jump down a level and confirm Y grows going down.

`ShoulderHeightMetres` in `ots.cpp` (1.45) assumes James's origin is at his feet. Check that while you are here.

### FrameHook

Found on v1.0: `0x51FE50`, the start of the view build. Shape: `__cdecl`, no arguments, reached by tail jumps from `0x5193A0`, so its EAX becomes `0x5193A0`'s return value. The plugin hooks it inline with MinHook, runs the camera, then calls the original and passes its return value through.

How it was found, to redo it on another build: follow the writes to the camera eye (CameraPosY - 4) to the solver, find the function that copies a matrix into the camera rig (`rep movsd` of 0x10 dwords after `mov edi, <matrix>`), then find what runs after the solver in the per-frame camera function.

How: in x32dbg, hardware write breakpoint on the camera eye (CameraPosY - 4; the address is in the log). The function that writes it is the camera update. Walk up the call stack to the per-frame loop and look at the calls that follow the camera update. Pick one that fits the shape and runs every gameplay frame. Test: break there and change the eye in memory; the next drawn frame must show the change.

### CameraTarget

Found on v1.0: `01F81278`. The plugin only reads it, to start the orbit where the game camera was looking. Writing eye and target was the original plan ("strategy A"), but the solver recomputes both from its own state every frame, so the matrix write is the cleaner hook.

Shape: three floats, the game camera's look-at point, world units.

How it was found: `0x519AA0` rebuilds a point from the eye, the pitch and yaw at `01F81290` and the distance from the eye to `01F81278`, and the solver's tail passes the eye and `01F81278` together to `0x51AE60`.

### ViewMatrix and CullView

Found on v1.0: `01F8102C`, the camera world matrix (camera to world, rows right, down, forward, eye). `ots.cpp` writes `View::world` there and clears the flag dword before it, as the game's own setter does. CullView stays empty unless the live check shows culling does not follow.

If culling does not follow: the original game skips geometry the fixed camera never sees. Look for the function that tests room or object bounds against a frustum and see which camera it reads. Start from `0x5205F0`, which builds the view from the camera rig, and from the callers of `0x51FD00` and `0x51FD30`.

Risk from the spec stands: this is the riskiest part. Fallback order: feed the visibility test our camera, then widen the culling volume, then the room exclusion list.

### JamesYaw

Found on v1.0: actor + 0x30. James's actor is at `01FB1000` (SH2EE's James position is actor + 0x1C), so the heading is `01FB1030`. The player pointer at `01FB7C80` (1417 code references) points at the actor. Evidence: +0x30 is the field most often fed to sin and cos and stored after the angle wrap, 14 times each; and at `0x535334` James moves by x += sin(+0x30) * v, z += cos(+0x30) * v. Same convention as the camera. The entry reuses SH2EE's James pattern with +0x30, so it works on any build where SH2EE finds James.

Shape: one float, James's heading in the same convention as the camera yaw.

How: SH2EE's James position is at actor base + 0x1C. The heading is very likely in the same actor struct. Cheat Engine: unknown initial value, turn James, changed value, repeat, restrict the scan to the struct. Check the unit (radians vs a 0..4096 or 0..65536 integer angle). If it is not radians, convert in `ots.cpp` (`s.yaw` read and `face_camera` write).

### JamesHealth

Found on v1.0: actor + 0x13C (`01FB113C` for James), maximum at + 0x140. Evidence: `0x589FF5` compares the + 0x13C getter (`0x545310`) against 0.6 times + 0x140 and clamps to it; + 0x13C is also the actor field with the most float adds, subtracts and compares, as damage code would give it. The plugin logs health and maximum the first time the camera turns on; at full health they should match. Death hands back to the game camera when it reaches 0.

### CameraMode

Found on v1.0: `01F8DB60`, 0 = gameplay solver, 1 to 3 = scripted. `inactive_reason()` hands back to the game camera for anything but 0. Scripted moves inside mode 0 (the solver's own camera zones) still get the OTS camera; the exclusion list covers those rooms.

### AimState

Found on v1.0: James's action state at `01FB7CE4` (read from `cmp dword ptr [state], 0x1C` at `0x547070`). It is the most checked state value in the player code (0x1C at 29 sites, 0x1A at 8); `0x535E64` treats 0x1A to 0x1C as one block together with the equipped weapon id at `01FB810C`. The plugin reads 0x1A to 0x1C as "weapon raised" and logs "Aim on/off (James state 0x..)" on every change. First in-game test: raising a weapon is 0x1A every time; lowering goes to 0x00 (idle) or movement states such as 0x06 and 0x0C; 0xFF is the reset during cutscenes and prompts. 0x1B and 0x1C were not seen.

### SegmentQuery

Found on v1.0: `0x526910` in the collision module (`\projects\sh2pc\src\Collision\cl_main.c`, the assert path at `006CC758`; the module spans about `0x523000` to `0x528500`). Shape: `void __cdecl (Result*, float scratch, const vec4* from, const vec4* to)`. It clears `result->hit`, gathers the collision groups along the line (`0x526050` or `0x524370`), and tests faces with `0x523860`, keeping the hit nearest to `from`. The second argument's stack slot is used as the running squared distance, so callers pass anything there (James passes his actor). Result: + 0 hit flag (1), + 4 hit point (vec4), + 0x14 surface plane (from `0x529EC0`), + 0x24 face pointer.

Proof of use: James's floor probe at `0x52EF60` casts from 0.5 m above his feet straight down and copies the hit's Y to his ground height (actor + 0xC8) and the plane to actor + 0xB8.

The function right after it, `0x5269D0`, starts with the same bytes and tests with `0x524B60` instead, so the pattern anchors on the jump that ends the function before `0x526910`.

First in-game test: floors stopped the camera, walls did not. `0x526910` only tests each collision group's face list at + 0x20, which holds floors (James's floor probe is its main user). The full query is `0x526A90(result*, from*, to*)`, three arguments, used by enemies for line of sight (`0x4A74DC`). It tests the lists at + 0x60 (`0x523860`), + 0xA0 (`0x524B60`) and + 0x120 (`0x524C90`) with the same result layout. `segment_free()` in `ots.cpp` runs both and keeps the nearer hit. Collision was sh2cammod's main crash source; `Collision = 0` turns this off completely.

### MovementHeading

Found on v1.0. 2D movement (`0x547FA0`, called from `0x549305`) calls `0x519B60` for the camera eye and `0x519AA0` for a point along the camera's view, then takes `atan2` of the line between them as its forward direction. It stores that in `01FB8060` (two slots, index `01FB8068`). The getters read the solver's own state (eye `01F8123C`, pitch and yaw `01F81290`/`01F81294`), not the matrix, so 2D movement followed the fixed camera. The plugin hooks both getters and returns its own eye and look-at point while it drives the view.

SH2 holds that reference while James keeps moving and only refreshes it when the stick direction changes past a threshold (`0x54807A` onward). It also latches the old one across camera cuts (`0x5190D0`). So with 2D controls, turning the camera mid-walk does not steer James. Patching that hold is possible but changes how 2D feels everywhere, so it is left as is.

Other callers of the getters, which also see our camera while it is active: `0x4EE173`, `0x4EE550` and `0x5AAD72` (eye), `0x48974A` (point). They look like effects placed relative to the camera. Watch for anything odd near the camera in the next test.

3D controls do not use a camera at all: movement is along James's heading (actor + 0x30). `TurnWithCamera` writes that heading: James turns to the camera's direction when he starts walking forward, and camera turns steer him while latched.

### TargetSelect and AimTarget

Found on v1.0. When James may target (`01FB8105`) and has no target, `0x534050` calls `0x542910(player)` and stores the result in `01FB80C4` (AimTarget). `0x534080` switches targets left and right with `0x542AF0(player, ±1)`, and `0x556C70` turns James toward the target each frame while `01FB8107` is set.

`0x542910` walks a candidate list at `01F96700`: 12-byte records, actor pointer first, `20 - [01D7F7C0]` of them. It takes the first enemy (type 0x2xx, not flagged 2 at + 0x148) that `0x542410` reports as targetable (state 3); `0x542410` reads the actor from the same record by index. The list comes pre-sorted, so its order is the priority. The plugin hooks `0x542910`, and while it drives the view it reorders the records by angle from the camera's forward for that one call, then puts them back. The game's own checks still decide who can be targeted. Switching targets is unchanged.

## FOV

`01F80FC0` is the FOV value, a projection distance; the floats at +4 and +8 are the screen's half width and half height (`0x51D3A1` turns them into angles), so vertical FOV = 2 atan(halfHeight / value). The game's default is 448 (`0x51D2C1`). Each camera zone sets a target in `01F8DAB0` (`0x51D2B0`), and `0x51D340` eases the value towards it over a few frames, calling `0x5202B0` to rebuild the projection into `01F80E40`. Every FOV writer in the game calls `0x5202B0` right after writing the value.

First in-game test: with the game's FOV left alone, our view zoomed whenever the fixed camera would have changed angle. The plugin now holds the value at 448 (or `FieldOfView`) while active, calls `0x5202B0`, and hands back the zone's target value when it lets go.

## Other assumptions to check in the first test

- Inactive rules in `inactive_reason()`: EventIndex 4 and MenuEvent 13 mean free gameplay; FullscreenImageEvent 2 is a prompt; EnableInput -1 means the player has control; SearchViewFlag 6 is the game's search view; TransitionState 0 or 3 (none, fading in). All from SH2EE's own use of these values.
- Hotkeys use GetAsyncKeyState and only fire while the game window is in front.

## Minimap, photo mode and the overlay

Found on v1.0 for the minimap, photo mode and drawing over the frame. All static; the first in-game test with `Debug = 1` confirms them.

### Device

`00A32894` holds the game's `IDirect3DDevice8*`. Under SH2EE that is d3d8to9's wrapper. The main loop (0x406620, state 4 is gameplay) calls TestCooperativeLevel through it at 0x4067F8, which is where the pattern sits. SH2EE loads the plugin inside its own DllMain, before the game makes the device, so the plugin reads this pointer from the first game frame on and patches Present (vtable index 15) and Reset (14) on the device's vtable then. EndScene is index 35.

### MapSlots and MapLoaded

0x513110 fills a list of map pieces of one kind (the kind is ECX) from 8 slots of 0x1C bytes at `00AC6E3C`: a pointer per kind at + 4 * kind, and a byte of "loaded" bits at + 0x10, bit = kind. 0x513210 asks for kind 3, the collision. The collision walk 0x524370 (and two copies, 0x524320 and 0x524B10) starts with `mov eax, [01F96120]` and skips pieces whose + 0x1C is nonzero.

A collision piece is laid out like SH3's map blocks: 16 cells of index lists per group at + 0x20 + 0x40 * group, -1 ends a list, and an offset per group to its records at + 0x160 + 4 * group. Records are 0x50 bytes: byte 1 = 0 triangle or 1 quad, type at + 8, corners at + 0x10, + 0x20, + 0x30, + 0x40. Group 0 is what the floor query (0x526910) tests; groups 1 and 2 are walls (0x523860 and 0x524B60 from the line query); group 3 is read by 0x525D40; group 4 (+ 0x120, + 0x170) holds 0x30-byte records and is tested by 0x524C90. Every query skips type 0x0C; the wall query also skips 9 and 0x0B in group 2.

### ScriptedLists and ScriptedSelector

0x523A90 (and copies 0x523C00, 0x524D70) walks the lists room code adds: two sets of 0x84 bytes at `01F95A80` (count, then 32 list pointers), the set read being `([01F95B88] == 0) ? 1 : 0`. Records are the same 0x50 bytes; byte 0 = 0 ends a list. The same as SH3.

### FrameTimeSet

0x402D00 is the game frame (input, update and drawing together, so it cannot be skipped to stop time the way SH4's update can). It works out the frame's step and calls 0x4477C0 with it, which writes the step to `00932D44` (seconds), `00932D48` (frames), `00932D54` (whole ticks) and more. 0x447830 reads `00932D48` for the whole game (380 calls). 0x4478A0 is the game's own "no time passes": it zeroes those three, and the game calls it in a few places and puts the step back with 0x447850. Photo mode hooks 0x4477C0 and zeroes the same three after it runs.

### Rooms to areas

SH2 has no table that turns rooms into stages the way SH3 does, so the minimap groups rooms by the start of SH2EE's names for them (`automap.cpp`): all `R_APT_E_` rooms are one area, `R_HSP_` another, `R_HSP_ALT_` another, and the outdoor town (`R_TOWN_`, the observation deck and the forest) is one. If two rooms in one group turn out to share coordinates with different geometry, the map shows both on top of each other; split the group then.

