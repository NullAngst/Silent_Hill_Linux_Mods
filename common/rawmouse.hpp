// Relative mouse movement through Raw Input, without breaking the game's own
// DirectInput mouse.
//
// Windows allows one Raw Input target window per device type per process.
// DirectInput's mouse device registers its own hidden window for that slot
// when the game acquires the mouse (Wine's dinput does it in
// dlls/dinput/dinput_main.c; Windows' dinput8 works the same way inside).
// Registering a second window would silently take the mouse away from the
// game, so this module never replaces someone else's registration:
//
//   1. Nobody holds the mouse: register our own message-only window.
//   2. Another window in this process holds it: subclass that window and read
//      WM_INPUT as it passes, then hand the message on untouched.
//   3. Anything else: report no movement.
//
// The registration is re-checked every 250 ms from update(), since the game
// acquires and releases the mouse as focus changes. Same approach as
// ThirteenAG's NFSBufferedRawMouse in WidescreenFixesPack, plus mode 2.
#pragma once

#include <windows.h>

namespace rawmouse
{
    enum class Mode { Off, Own, Observe, Unavailable };

    // Call once per game frame from the game thread. game is the window that
    // must be in the foreground for movement to count. enabled = false stops
    // collecting and drops what was gathered.
    void update(HWND game, bool enabled);

    // Movement since the last call, in mouse counts. Zero when off.
    void take(int& x, int& y);

    Mode mode();
    const char* mode_name(Mode m);
}
