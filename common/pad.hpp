// Read-only XInput polling: the right stick and its click, and whether a pad
// is in use at all, and the whole pad for the photo mode.
//
// Uses xinput1_3.dll, the one SH2EE already overrides, so no new DLL comes
// into play. Nothing is ever sent to the pad: the game keeps reading it its
// own way.
#pragma once

#include <windows.h>

namespace pad
{
    struct RightStick
    {
        float x = 0.0f;      // -1 left .. 1 right, dead zone removed and rescaled
        float y = 0.0f;      // -1 down .. 1 up
        bool clickPressed = false;   // RS went down this poll
        bool connected = false;
    };

    // deadzone is a fraction of full deflection, 0 .. 0.9.
    RightStick poll(float deadzone);

    // True when xinput1_3.dll loaded and exports XInputGetState.
    bool available();

    // True when any connected pad has a button down, or a stick or trigger
    // past threshold (a fraction of full travel). Read only, like poll().
    bool activity(float threshold);

    // The whole pad, for the photo mode, which takes the pad over while it
    // runs. Same pad as poll(); no edge tracking, the caller does its own.
    namespace button
    {
        constexpr WORD Up = 0x0001, Down = 0x0002, Left = 0x0004, Right = 0x0008;
        constexpr WORD Start = 0x0010, Back = 0x0020, LeftThumb = 0x0040, RightThumb = 0x0080;
        constexpr WORD LeftShoulder = 0x0100, RightShoulder = 0x0200;
        constexpr WORD A = 0x1000, B = 0x2000, X = 0x4000, Y = 0x8000;
    }
    struct Gamepad
    {
        WORD buttons = 0;
        float lx = 0, ly = 0, rx = 0, ry = 0;   // -1 .. 1, up positive, dead zone removed
        float lt = 0, rt = 0;                   // 0 .. 1
        bool connected = false;
        int slot = -1;                          // XInput user index
    };
    Gamepad read(float deadzone);
}
