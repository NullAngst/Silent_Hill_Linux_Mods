#include "input.hpp"

#include "pad.hpp"
#include "rawmouse.hpp"

namespace ots
{
    namespace
    {
        // Mouse: radians per count at sensitivity 1. Stick: radians per
        // second at full deflection. Same feel as FusionFix's SH3 camera at
        // its default speed.
        constexpr float MouseRadiansPerCount = 0.0024f;
        constexpr float StickRadiansPerSecond = 2.4f;
        constexpr float StickPitchShare = 0.75f;

        HWND window = nullptr;
        bool keyWasDown[256] = {};

        bool pressed(int vk)
        {
            if (vk <= 0 || vk > 255)
                return false;
            const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
            const bool edge = down && !keyWasDown[vk];
            keyWasDown[vk] = down;
            return edge;
        }

        // Our process owns the foreground window: that is the game.
        bool game_in_front()
        {
            HWND front = GetForegroundWindow();
            if (!front)
                return false;
            DWORD pid = 0;
            GetWindowThreadProcessId(front, &pid);
            if (pid != GetCurrentProcessId())
                return false;
            window = front;
            return true;
        }
    }

    HWND game_window()
    {
        return window;
    }

    InputFrame read_input(const Settings& s, bool cameraActive, float dt)
    {
        InputFrame in;
        in.focused = game_in_front();
        if (!in.focused)
        {
            // Keys held while alt-tabbing must not fire on return
            for (auto& k : keyWasDown)
                k = false;
            rawmouse::update(nullptr, false);
            return in;
        }

        in.togglePressed = pressed(s.toggleKey);
        in.swapShoulderPressed = pressed(s.swapShoulderKey);
        const bool middle = pressed(VK_MBUTTON);

        rawmouse::update(window, cameraActive);
        if (!cameraActive)
            return in;

        int mx = 0, my = 0;
        rawmouse::take(mx, my);
        const auto stick = pad::poll(s.stickDeadzone);

        // Squared stick response: fine aim near the centre, fast turns at the edge
        const float sx = stick.x * (stick.x < 0 ? -stick.x : stick.x);
        const float sy = stick.y * (stick.y < 0 ? -stick.y : stick.y);
        const float stickSpeed = StickRadiansPerSecond * s.stickSensitivity;
        const float mouseScale = MouseRadiansPerCount * s.mouseSensitivity;

        float yaw = sx * stickSpeed * dt + static_cast<float>(mx) * mouseScale;
        // Mouse down (positive y) and stick down look down; pitch is positive looking up
        float pitch = sy * stickSpeed * StickPitchShare * dt - static_cast<float>(my) * mouseScale;
        if (s.invertX)
            yaw = -yaw;
        if (s.invertY)
            pitch = -pitch;

        in.look.yaw = yaw;
        in.look.pitch = pitch;
        in.look.recentre = stick.clickPressed || middle;
        return in;
    }
}
