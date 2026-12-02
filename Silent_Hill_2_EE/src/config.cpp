#include "config.hpp"

#include <cwctype>

#include "ini.hpp"

namespace ots
{
    int key_from_name(const std::wstring& raw)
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

    Settings load(const std::wstring& path, std::vector<std::wstring>& problems)
    {
        Settings s;
        Ini ini(path);
        if (!ini.exists())
        {
            problems.push_back(L"sh2_ots.ini not found, using defaults");
            return s;
        }

        s.enabled = ini.flag(L"Camera", L"Enabled", s.enabled);
        s.distance = ini.number(L"Camera", L"Distance", s.distance, 0.3f, 6.0f);
        s.height = ini.number(L"Camera", L"Height", s.height, -1.0f, 1.5f);
        s.shoulder = ini.number(L"Camera", L"Shoulder", s.shoulder, -1.5f, 1.5f);
        s.aimDistance = ini.number(L"Camera", L"AimDistance", s.aimDistance, 0.3f, 6.0f);
        s.aimShoulder = ini.number(L"Camera", L"AimShoulder", s.aimShoulder, -1.5f, 1.5f);
        s.fieldOfView = ini.number(L"Camera", L"FieldOfView", s.fieldOfView, 0.0f, 110.0f);
        if (s.fieldOfView > 0.0f && s.fieldOfView < 30.0f)
        {
            problems.push_back(L"Camera.FieldOfView (below 30, raised to 30)");
            s.fieldOfView = 30.0f;
        }
        s.smoothing = ini.flag(L"Camera", L"Smoothing", s.smoothing);
        s.smoothingSpeed = ini.number(L"Camera", L"SmoothingSpeed", s.smoothingSpeed, 1.0f, 60.0f);
        s.collision = ini.flag(L"Camera", L"Collision", s.collision);
        s.glueToCamera = ini.flag(L"Camera", L"GlueToCamera", s.glueToCamera);
        s.turnWithCamera = ini.flag(L"Camera", L"TurnWithCamera", s.turnWithCamera);
        s.turnWithCameraAngle = ini.number(L"Camera", L"TurnWithCameraAngle", s.turnWithCameraAngle, 5.0f, 90.0f);

        s.mouseSensitivity = ini.number(L"Input", L"MouseSensitivity", s.mouseSensitivity, 0.05f, 10.0f);
        s.stickSensitivity = ini.number(L"Input", L"StickSensitivity", s.stickSensitivity, 0.05f, 10.0f);
        s.invertX = ini.flag(L"Input", L"InvertX", s.invertX);
        s.invertY = ini.flag(L"Input", L"InvertY", s.invertY);
        s.stickDeadzone = ini.number(L"Input", L"StickDeadzone", s.stickDeadzone, 0.0f, 0.9f);

        const auto toggle = ini.text(L"Keys", L"Toggle");
        if (!toggle.empty())
        {
            const int vk = key_from_name(toggle);
            if (vk)
                s.toggleKey = vk;
            else
                problems.push_back(L"Keys.Toggle (unknown key " + toggle + L")");
        }
        const auto swap = ini.text(L"Keys", L"SwapShoulder");
        if (!swap.empty())
        {
            const int vk = key_from_name(swap);
            if (vk)
                s.swapShoulderKey = vk;
            else
                problems.push_back(L"Keys.SwapShoulder (unknown key " + swap + L")");
        }

        s.excludedRooms = ini.integers(L"Rooms", L"Exclude");
        s.log = ini.flag(L"Log", L"Enabled", s.log);

        for (const auto& p : ini.problems())
            problems.push_back(p);
        return s;
    }
}
