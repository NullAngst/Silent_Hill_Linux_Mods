// Key names used in the plugins' INI files, turned into virtual-key codes.
#pragma once

#include <string>

namespace keys
{
    // F1-F24, A-Z, 0-9, Insert, Delete, Home, End, PageUp, PageDown, Tab,
    // Backspace, CapsLock, ScrollLock, Pause, Numpad0-9, Mouse4, Mouse5.
    // Case does not matter. 0 for an unknown name.
    int from_name(const std::wstring& name);
}
