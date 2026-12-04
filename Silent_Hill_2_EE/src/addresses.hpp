// Every address the OTS camera reads or patches. The patterns themselves live
// in addresses.cpp, one entry per item, with what it finds and which game
// versions were verified.
#pragma once

#include <cstdint>

namespace sh2
{
    // Executable versions SH2EE supports. Same detection as SH2EE's
    // GetGameVersion() in dllmain.cpp.
    enum class Version { Unknown, V10, V11, DC };
    Version detect_version();
    const char* version_name(Version v);

    enum class Id
    {
        // Found with SH2EE's patterns (zlib, credited in addresses.cpp)
        RoomId,                 // DWORD, current room
        CutsceneId,             // DWORD, 0 when no cutscene
        EventIndex,             // BYTE, EVENT_* below
        MenuEvent,              // BYTE, MENU_* below
        FullscreenImageEvent,   // BYTE, 2 while a fullscreen image or prompt shows
        LoadingScreen,          // DWORD, nonzero while loading
        TransitionState,        // DWORD, FADE_* below
        JamesPosX,              // float[3], James position X, Y, Z
        CameraPosY,             // float, game camera eye Y; X at -4, Z at +4
        CameraFov,              // float, game camera FOV
        ControlType,            // BYTE, 0 = 3D (rotational), 1 = 2D (directional)
        SearchViewFlag,         // BYTE, 6 while in search view (right stick look)
        EnableInput,            // int32, -1 when the player has control
        BoatFlag,               // BYTE, 1 while on the boat

        // New reverse engineering. Empty until found; see src/RE_NOTES.md.
        FrameHook,              // function start: builds the drawn view from the camera matrix; we run first
        CameraTarget,           // float[3], game camera look-at point
        ViewMatrix,             // float[16], camera world matrix (rows right, down, forward, eye)
        CullView,               // float[16], only if culling turns out not to follow ViewMatrix
        JamesYaw,               // float, James heading
        JamesHealth,            // float, James actor + 0x13C; <= 0 when dead (max health at + 0x140)
        CameraMode,             // int32, 0 = normal follow, 1 to 3 = scripted paths
        AimState,               // int32, James's action state; 0x1A to 0x1C = weapon raised
        SegmentQuery,           // function(result*, scratch, from*, to*): line against floors only
        LineQuery,              // function(result*, from*, to*): line against walls and other level collision
        TargetSelect,           // function(player*) -> actor*: first auto-aim target pick
        AimTarget,              // actor*, James's locked auto-aim target, null when none
        ProjectionUpdate,       // function, rebuilds the projection after the FOV value changes
        FovTarget,              // float, the FOV value the game camera is easing towards
        CameraEyeGetter,        // function(out vec4): the game camera's eye, used by 2D movement and effects
        CameraPointGetter,      // function(out vec3): a point along the game camera's view, used by 2D movement

        // For the minimap, photo mode and the overlay
        Device,                 // IDirect3DDevice8*, the game's device (SH2EE's d3d8to9 wrapper)
        MapSlots,               // 8 slots of 0x1C bytes: 4 map piece pointers, then a byte of "loaded" bits at + 0x10
        MapLoaded,              // DWORD, nonzero once a map's collision is in place
        ScriptedLists,          // two sets of 0x84 bytes: count, then 32 lists of collision pieces room code adds
        ScriptedSelector,       // DWORD, which set the queries read: (value == 0) ? 1 : 0
        FrameTimeSet,           // function(float seconds): sets this frame's time step, start of 0x4477C0 on v1.0

        Count
    };

    struct Resolved
    {
        uintptr_t value = 0;     // the address, 0 when not found
        bool pending = false;    // true for entries with no pattern yet
    };

    // Resolves every entry for the running executable and logs each result.
    void resolve_all(Version v);

    uintptr_t get(Id id);
    bool has(Id id);
    bool pending(Id id);
    const char* name(Id id);

    template<class T>
    T* ptr(Id id)
    {
        return reinterpret_cast<T*>(get(id));
    }

    // World scale: 500 units per metre, the same as SH3. The game's own chase
    // camera aims 937.5 and 812.5 units above James's feet, which is head
    // height at this scale, and the first in-game test with 1000 put the
    // camera at twice the intended height. Axes are confirmed from code: Y
    // down, yaw 0 along +Z growing towards +X, pitch positive looking up.
    constexpr float UnitsPerMetre = 500.0f;
    // The game's default FOV value (a projection distance), from 0x51D2C1.
    constexpr float DefaultFov = 448.0f;
    constexpr int32_t CameraModeFollow = 0;

    // Values the game uses, from SH2EE's Patches.h
    constexpr uint8_t EventInGame = 4;
    constexpr uint8_t MenuInGame = 13;
    constexpr uint8_t ControlRotational = 0;
    constexpr uint8_t ControlDirectional = 1;
    constexpr uint8_t SearchViewActive = 6;
    constexpr int32_t InputEnabled = -1;
    constexpr uint32_t FadeNone = 0;
    constexpr uint32_t FadeFromBlack = 3;
    // 0x1A is weapon raised, confirmed in game. 0x1B and 0x1C belong to the
    // same combat block in the code but were not seen in the first test.
    constexpr int32_t AimStateFirst = 0x1A;
    constexpr int32_t AimStateLast = 0x1C;
}
