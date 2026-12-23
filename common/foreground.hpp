// Is one of this game's windows in front? Keys read with GetAsyncKeyState
// arrive whichever window has the focus, so anything they set off asks here.
#pragma once

#include <windows.h>

inline bool game_in_front()
{
    DWORD pid = 0;
    if (HWND front = GetForegroundWindow())
        GetWindowThreadProcessId(front, &pid);
    return pid == GetCurrentProcessId();
}
