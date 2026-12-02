#include "config.hpp"

#include "ini.hpp"
#include "keys.hpp"

namespace ots
{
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
        s.force2D = ini.flag(L"Camera", L"Force2DControls", s.force2D);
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
            const int vk = keys::from_name(toggle);
            if (vk)
                s.toggleKey = vk;
            else
                problems.push_back(L"Keys.Toggle (unknown key " + toggle + L")");
        }
        const auto swap = ini.text(L"Keys", L"SwapShoulder");
        if (!swap.empty())
        {
            const int vk = keys::from_name(swap);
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
