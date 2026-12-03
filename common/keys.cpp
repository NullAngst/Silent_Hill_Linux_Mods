#include "keys.hpp"

#include <windows.h>

#include <cwctype>

namespace keys
{
    int from_name(const std::wstring& raw)
    {
        std::wstring name;
        for (wchar_t c : raw)
            name += static_cast<wchar_t>(std::towupper(c));
        if (name.empty())
            return 0;

        // F1 .. F24
        if (name[0] == L'F' && name.size() >= 2 && name.size() <= 3)
        {
            const int n = std::wcstol(name.c_str() + 1, nullptr, 10);
            if (n >= 1 && n <= 24)
                return VK_F1 + n - 1;
        }
        // Single letter or digit
        if (name.size() == 1 && ((name[0] >= L'A' && name[0] <= L'Z') || (name[0] >= L'0' && name[0] <= L'9')))
            return name[0];

        struct Named { const wchar_t* name; int vk; };
        static const Named names[] =
        {
            { L"INSERT", VK_INSERT }, { L"DELETE", VK_DELETE }, { L"HOME", VK_HOME }, { L"END", VK_END },
            { L"PAGEUP", VK_PRIOR }, { L"PAGEDOWN", VK_NEXT }, { L"TAB", VK_TAB }, { L"BACKSPACE", VK_BACK },
            { L"CAPSLOCK", VK_CAPITAL }, { L"SCROLLLOCK", VK_SCROLL }, { L"PAUSE", VK_PAUSE },
            { L"NUMPAD0", VK_NUMPAD0 }, { L"NUMPAD1", VK_NUMPAD1 }, { L"NUMPAD2", VK_NUMPAD2 },
            { L"NUMPAD3", VK_NUMPAD3 }, { L"NUMPAD4", VK_NUMPAD4 }, { L"NUMPAD5", VK_NUMPAD5 },
            { L"NUMPAD6", VK_NUMPAD6 }, { L"NUMPAD7", VK_NUMPAD7 }, { L"NUMPAD8", VK_NUMPAD8 },
            { L"NUMPAD9", VK_NUMPAD9 }, { L"MOUSE4", VK_XBUTTON1 }, { L"MOUSE5", VK_XBUTTON2 },
        };
        for (const auto& n : names)
        {
            if (name == n.name)
                return n.vk;
        }
        return 0;
    }
}
