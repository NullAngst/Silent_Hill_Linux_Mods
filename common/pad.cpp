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
        int found = -1;
        // Stay on the pad we used last time while it is connected
        if (lastPad >= 0 && getState(static_cast<DWORD>(lastPad), &state) == ERROR_SUCCESS)
            found = lastPad;
        else
        {
            for (DWORD i = 0; i < 4; ++i)
            {
                if (getState(i, &state) == ERROR_SUCCESS)
                {
                    found = static_cast<int>(i);
                    break;
                }
            }
        }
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

        const float x = state.Gamepad.sThumbRX / 32768.0f;
        const float y = state.Gamepad.sThumbRY / 32768.0f;
        const float magnitude = std::hypot(x, y);
        if (deadzone < 0.0f) deadzone = 0.0f;
        if (deadzone > 0.9f) deadzone = 0.9f;
        if (magnitude <= deadzone)
            return out;
        // Radial dead zone, rescaled so the edge of the dead zone reads as 0
        const float clamped = magnitude > 1.0f ? 1.0f : magnitude;
        const float scale = (clamped - deadzone) / ((1.0f - deadzone) * magnitude);
        out.x = x * scale;
        out.y = y * scale;
        return out;
    }
}
