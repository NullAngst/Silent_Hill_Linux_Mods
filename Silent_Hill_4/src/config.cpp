#include "config.hpp"

#include "ini.hpp"
#include "keys.hpp"
#include "minimap.hpp"

namespace sh4
{
    Settings load(const std::wstring& path, std::vector<std::wstring>& problems)
    {
        Settings s;
        Ini ini(path);
        if (!ini.exists())
        {
            problems.push_back(L"sh4_linux.ini not found, using defaults");
            return s;
        }

        s.analogSticks = ini.flag(L"Input", L"AnalogSticks", s.analogSticks);
        s.stickDeadzone = ini.number(L"Input", L"StickDeadzone", s.stickDeadzone, 0.0f, 0.9f);
        s.linearLookPitch = ini.flag(L"Input", L"LinearLookPitch", s.linearLookPitch);
        s.rumble = ini.flag(L"Input", L"Rumble", s.rumble);
        s.mouseSensitivity = ini.number(L"Input", L"MouseSensitivity", s.mouseSensitivity, 0.05f, 10.0f);
        s.stickSensitivity = ini.number(L"Input", L"StickSensitivity", s.stickSensitivity, 0.05f, 10.0f);
        s.invertX = ini.flag(L"Input", L"InvertX", s.invertX);
        s.invertY = ini.flag(L"Input", L"InvertY", s.invertY);

        s.camera = ini.flag(L"Camera", L"Enabled", s.camera);
        s.distance = ini.number(L"Camera", L"Distance", s.distance, 0.3f, 6.0f);
        s.height = ini.number(L"Camera", L"Height", s.height, -1.0f, 1.5f);
        s.shoulder = ini.number(L"Camera", L"Shoulder", s.shoulder, -2.0f, 2.0f);
        s.aimDistance = ini.number(L"Camera", L"AimDistance", s.aimDistance, 0.3f, 6.0f);
        s.aimShoulder = ini.number(L"Camera", L"AimShoulder", s.aimShoulder, -2.0f, 2.0f);
        s.fieldOfView = ini.number(L"Camera", L"FieldOfView", s.fieldOfView, 0.0f, 110.0f);
        if (s.fieldOfView > 0.0f && s.fieldOfView < 30.0f)
        {
            problems.push_back(L"Camera.FieldOfView (0, or 30 to 110; using 0)");
            s.fieldOfView = 0.0f;
        }
        s.smoothing = ini.flag(L"Camera", L"Smoothing", s.smoothing);
        s.smoothingSpeed = ini.number(L"Camera", L"SmoothingSpeed", s.smoothingSpeed, 1.0f, 60.0f);
        s.collision = ini.flag(L"Camera", L"Collision", s.collision);
        s.aimWhereLooking = ini.flag(L"Camera", L"AimWhereLooking", s.aimWhereLooking);

        auto key = [&](const wchar_t* name, int& out)
        {
            const std::wstring v = ini.text(L"Keys", name);
            if (v.empty())
                return;
            const int vk = keys::from_name(v);
            if (vk)
                out = vk;
            else
                problems.push_back(std::wstring(L"Keys.") + name + L" (unknown key name; keeping the default)");
        };
        key(L"Toggle", s.toggleKey);
        key(L"SwapShoulder", s.swapShoulderKey);
        key(L"PhotoMode", s.photoKey);
        key(L"Minimap", s.minimapKey);

        s.photoMode = ini.flag(L"Photo", L"Enabled", s.photoMode);
        s.photoSpeed = ini.number(L"Photo", L"Speed", s.photoSpeed, 0.1f, 20.0f);
        s.photoRange = ini.number(L"Photo", L"Range", s.photoRange, 0.0f, 1000.0f);
        s.photoStopTime = ini.flag(L"Photo", L"StopTime", s.photoStopTime);

        s.minimap = ini.flag(L"Minimap", L"Enabled", s.minimap);
        {
            const std::wstring corner = ini.text(L"Minimap", L"Position");
            minimap::Corner c = static_cast<minimap::Corner>(s.minimapCorner);
            if (!corner.empty() && !minimap::corner_from_name(corner, c))
                problems.push_back(L"Minimap.Position (" + corner + L"; TopLeft, TopRight, BottomLeft or BottomRight)");
            s.minimapCorner = static_cast<int>(c);
            const std::wstring size = ini.text(L"Minimap", L"Size");
            if (!size.empty() && !minimap::size_from_name(size, s.minimapSize))
                problems.push_back(L"Minimap.Size (" + size + L"; Small, Medium or Large)");
        }
        s.minimapRange = ini.number(L"Minimap", L"Range", s.minimapRange, 3.0f, 100.0f);
        s.minimapOpacity = ini.number(L"Minimap", L"Opacity", s.minimapOpacity, 0.1f, 1.0f);
        s.minimapRemember = ini.flag(L"Minimap", L"Remember", s.minimapRemember);

        s.saveBackups = ini.integer(L"Saves", L"Backups", s.saveBackups, 0, 1000);

        s.log = ini.flag(L"Log", L"Enabled", s.log);
        s.crashDump = ini.flag(L"Log", L"CrashDump", s.crashDump);
        s.checkSeconds = ini.integer(L"Log", L"CheckSeconds", s.checkSeconds, 0, 3600);
        s.debug = ini.flag(L"Log", L"Debug", s.debug);

        for (const auto& p : ini.problems())
            problems.push_back(p);
        return s;
    }
}
