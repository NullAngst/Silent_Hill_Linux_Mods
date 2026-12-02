// Camera input: Raw Input mouse, the pad's right stick, and the hotkeys.
// Polled once per game frame on the game thread, only while the game window
// is in front.
#pragma once

#include <windows.h>

#include "camera.hpp"
#include "config.hpp"

namespace ots
{
    struct InputFrame
    {
        Look look;
        bool togglePressed = false;
        bool swapShoulderPressed = false;
        bool focused = false;
    };

    // cameraActive = false still reads the hotkeys but no look input, and lets
    // the mouse go back to the game alone.
    InputFrame read_input(const Settings& s, bool cameraActive, float dt);

    // The game's top-level window, once it has been in front at least once.
    HWND game_window();
}
