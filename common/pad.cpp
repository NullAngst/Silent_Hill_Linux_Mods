#include "pad.hpp"

#include <cmath>
#include <cstdlib>
#include <initializer_list>

namespace pad
{
    namespace
    {
        // Our own copy of the parts of xinput.h we use, so the build does not
        // depend on a MinGW xinput header or import library.
        struct XGamepad
        {
            WORD wButtons;
            BYTE bLeftTrigger;
            BYTE bRightTrigger;
            SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY;
        };
        struct XState
        {
            DWORD dwPacketNumber;
            XGamepad Gamepad;
        };
        constexpr WORD RightThumb = 0x0080;
        using GetStateFn = DWORD(WINAPI*)(DWORD, XState*);

        GetStateFn getState = nullptr;
        bool tried = false;
        WORD lastButtons = 0;
        int lastPad = -1;

        bool load()
        {
            if (tried)
                return getState != nullptr;
            tried = true;
            HMODULE module = GetModuleHandleW(L"xinput1_3.dll");
            if (!module)
                module = LoadLibraryW(L"xinput1_3.dll");
            if (module)
                getState = reinterpret_cast<GetStateFn>(GetProcAddress(module, "XInputGetState"));
            return getState != nullptr;
        }

        // Radial dead zone, rescaled so the edge of the dead zone reads as 0
        void dead_zone(SHORT rawX, SHORT rawY, float deadzone, float& outX, float& outY)
        {
            const float x = rawX / 32768.0f;
            const float y = rawY / 32768.0f;
            const float magnitude = std::hypot(x, y);
            if (deadzone < 0.0f) deadzone = 0.0f;
            if (deadzone > 0.9f) deadzone = 0.9f;
            outX = outY = 0.0f;
            if (magnitude <= deadzone)
                return;
            const float clamped = magnitude > 1.0f ? 1.0f : magnitude;
            const float scale = (clamped - deadzone) / ((1.0f - deadzone) * magnitude);
            outX = x * scale;
            outY = y * scale;
        }

        // The pad we used last time while it is connected, else the first one
        int find(XState& state)
        {
            if (lastPad >= 0 && getState(static_cast<DWORD>(lastPad), &state) == ERROR_SUCCESS)
                return lastPad;
            for (DWORD i = 0; i < 4; ++i)
            {
                if (getState(i, &state) == ERROR_SUCCESS)
                    return static_cast<int>(i);
            }
            return -1;
        }
    }

    Gamepad read(float deadzone)
    {
        Gamepad out;
        XState state{};
        const int slot = load() ? find(state) : -1;
        if (slot < 0)
            return out;
        const XGamepad& g = state.Gamepad;
        out.connected = true;
        out.slot = slot;
        out.buttons = g.wButtons;
        dead_zone(g.sThumbLX, g.sThumbLY, deadzone, out.lx, out.ly);
        dead_zone(g.sThumbRX, g.sThumbRY, deadzone, out.rx, out.ry);
        out.lt = g.bLeftTrigger / 255.0f;
        out.rt = g.bRightTrigger / 255.0f;
        return out;
    }

    bool available()
    {
        return load();
    }

    bool activity(float threshold)
    {
        if (!load())
            return false;
        const float limit = threshold * 32767.0f;
        for (DWORD i = 0; i < 4; ++i)
        {
            XState state{};
            if (getState(i, &state) != ERROR_SUCCESS)
                continue;
            const XGamepad& g = state.Gamepad;
            if (g.wButtons || g.bLeftTrigger > threshold * 255 || g.bRightTrigger > threshold * 255)
                return true;
            for (SHORT v : { g.sThumbLX, g.sThumbLY, g.sThumbRX, g.sThumbRY })
                if (std::abs(static_cast<float>(v)) > limit)
                    return true;
        }
        return false;
    }

    RightStick poll(float deadzone)
    {
        RightStick out;
        if (!load())
            return out;

        XState state{};
        const int found = find(state);
        if (found < 0)
        {
            lastPad = -1;
            lastButtons = 0;
            return out;
        }
        if (found != lastPad)
            lastButtons = state.Gamepad.wButtons;   // no phantom click when switching pads
        lastPad = found;
        out.connected = true;

        const WORD buttons = state.Gamepad.wButtons;
        out.clickPressed = (buttons & RightThumb) && !(lastButtons & RightThumb);
        lastButtons = buttons;

        dead_zone(state.Gamepad.sThumbRX, state.Gamepad.sThumbRY, deadzone, out.x, out.y);
        return out;
    }
}
