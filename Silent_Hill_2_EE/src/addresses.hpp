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
        FrameHook,              // E8 call site in the main loop after the camera update, before drawing
        CameraTarget,           // float[3], game camera look-at point (strategy A)
        ViewMatrix,             // float[16], final view matrix the renderer uses (strategy B)
        CullView,               // float[16], the camera the visibility test uses (strategy B)
        JamesYaw,               // float, James heading
        JamesHealth,            // float, <= 0 when dead
        CameraMode,             // int32, the game camera's mode
        AimState,               // BYTE, nonzero while a weapon is readied
        SegmentQuery,           // function, ray against level collision
        ControlTypeRead,        // code, where movement reads the control type
        MovementHeading,        // code, stick vector rotated into a world direction
        TargetSelect,           // function, auto-aim target pick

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

    // World scale and axes. Not addresses, but the same kind of unknown:
    // 0 means not measured yet and the camera stays off. See RE_NOTES.md.
    constexpr float UnitsPerMetre = 0.0f;

    // Values the game uses, from SH2EE's Patches.h
    constexpr uint8_t EventInGame = 4;
    constexpr uint8_t MenuInGame = 13;
    constexpr uint8_t ControlRotational = 0;
    constexpr uint8_t ControlDirectional = 1;
    constexpr uint8_t SearchViewActive = 6;
    constexpr int32_t InputEnabled = -1;
    constexpr uint32_t FadeNone = 0;
    constexpr uint32_t FadeFromBlack = 3;
}
