// Read-only XInput polling: the right stick and its click, and whether a pad
// is in use at all.
//
// Uses xinput1_3.dll, the one SH2EE already overrides, so no new DLL comes
// into play. The left stick and buttons are never touched: they stay with the
// game.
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
}
