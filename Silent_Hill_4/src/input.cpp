#include "input.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "hook.hpp"
#include "log.hpp"
#include "pad.hpp"

namespace sh4::input
{
    namespace
    {
        Settings settings;
        Game game;
        Pad current;
        pad::Gamepad raw, rawBefore;
        bool owns = false;
        int lookX = 0, lookY = 0;
        bool keyWasDown = false;
        void (*frameCallback)() = nullptr;

        // Pad element codes the game uses: (DIJOYSTATE2 offset << 8) | kind,
        // kind 1 = axis negative, 3 = axis positive, 0x80 = button, 0x20xx = d-pad.
        // GOG's exe feeds offset 0x08 from the right stick's Y (lRy) and 0x14
        // from its X (lRx); our Xidi.ini puts the right stick there.
        constexpr int RearCameraAction = 13;    // in the game's own action order

        // How far the pad pushes a bound analog element, 0..1; -1 for a button or the d-pad
        float element_value(const pad::Gamepad& p, uint32_t code)
        {
            float axis = 0.0f;
            switch (code >> 8)
            {
                case 0x00: axis = p.lx; break;
                case 0x04: axis = -p.ly; break;     // DirectInput Y grows downwards
                case 0x08: axis = -p.ry; break;
                case 0x14: axis = p.rx; break;
                default: return -1.0f;
            }
            switch (code & 0xFF)
            {
                case 1: return std::max(0.0f, -axis);
                case 3: return std::max(0.0f, axis);
                default: return -1.0f;
            }
        }

        bool element_held(const pad::Gamepad& p, uint32_t code)
        {
            const uint32_t kind = code & 0xFF, offset = code >> 8;
            if (kind == 0x80 && offset >= 0x30 && offset < 0x3C)
            {
                // Xidi's standard layout: A B X Y LB RB LT RT Back Start LS RS
                constexpr WORD bits[] = { pad::button::A, pad::button::B, pad::button::X, pad::button::Y,
                    pad::button::LeftShoulder, pad::button::RightShoulder, 0, 0, pad::button::Back, pad::button::Start,
                    pad::button::LeftThumb, pad::button::RightThumb };
                const uint32_t b = offset - 0x30;
                if (b == 6)
                    return p.lt > 0.12f;
                if (b == 7)
                    return p.rt > 0.12f;
                return (p.buttons & bits[b]) != 0;
            }
            if (offset == 0x20 && kind >= 1 && kind <= 4)
            {
                constexpr WORD hats[] = { pad::button::Up, pad::button::Right, pad::button::Down, pad::button::Left };
                return (p.buttons & hats[kind - 1]) != 0;
            }
            return element_value(p, code) > 0.5f;
        }

        // The keyboard key bound to an action, as a virtual key
        int bound_key(int action)
        {
            if (!game.keyBindings)
                return 0;
            const UINT scan = game.keyBindings[action];
            if (!scan)
                return 0;
            UINT vk = MapVirtualKeyW(scan & 0x7F, MAPVK_VSC_TO_VK_EX);
            if (scan & 0x80)    // extended keys: DirectInput sets the top bit
            {
                switch (scan & 0x7F)
                {
                    case 0x48: vk = VK_UP; break;
                    case 0x50: vk = VK_DOWN; break;
                    case 0x4B: vk = VK_LEFT; break;
                    case 0x4D: vk = VK_RIGHT; break;
                    case 0x1D: vk = VK_RCONTROL; break;
                    case 0x38: vk = VK_RMENU; break;
                    default: break;
                }
            }
            return static_cast<int>(vk);
        }

        bool in_front()
        {
            HWND front = GetForegroundWindow();
            DWORD pid = 0;
            if (front)
                GetWindowThreadProcessId(front, &pid);
            return pid == GetCurrentProcessId();
        }

        // ---- The game's input frame ----

        int(__cdecl* realInputFrame)() = nullptr;

        int __cdecl input_frame()
        {
            const int result = realInputFrame();
            rawBefore = raw;
            raw = pad::read(settings.stickDeadzone);
            current.connected = raw.connected;
            current.lx = raw.lx;
            current.ly = raw.ly;
            current.rx = raw.rx;
            current.ry = raw.ry;

            bool recentre = false;
            if (raw.connected && rawBefore.connected)
            {
                const uint32_t code = game.padBindings ? game.padBindings[RearCameraAction] : 0;
                if (code && element_held(raw, code) && !element_held(rawBefore, code))
                    recentre = true;
                if ((raw.buttons & pad::button::RightThumb) && !(rawBefore.buttons & pad::button::RightThumb))
                    recentre = true;
            }
            const int key = bound_key(RearCameraAction);
            const bool keyDown = in_front() && ((key && (GetAsyncKeyState(key) & 0x8000)) || (GetAsyncKeyState(VK_MBUTTON) & 0x8000));
            if (keyDown && !keyWasDown)
                recentre = true;
            keyWasDown = keyDown;
            current.recentre = recentre;

            if (owns && game.mouseX && game.mouseY)
            {
                lookX += *game.mouseX;
                lookY += *game.mouseY;
                *game.mouseX = *game.mouseY = 0;
            }
            if (frameCallback)
                frameCallback();
            return result;
        }

        // ---- The four stick words ----

        void(__cdecl* realAnalogWords)(int16_t*, int16_t*, int16_t*, int16_t*) = nullptr;

        void __cdecl analog_words(int16_t* turn, int16_t* move, int16_t* cameraX, int16_t* cameraY)
        {
            realAnalogWords(turn, move, cameraX, cameraY);
            if (settings.analogSticks && raw.connected && game.padBindings)
            {
                // The analog actions in pairs, positive then negative: turn right/left,
                // forward/back, camera right/left, camera up/down
                const uint32_t* analog = game.padBindings + 21;
                int16_t* words[4] = { turn, move, cameraX, cameraY };
                for (int i = 0; i < 4; ++i)
                {
                    const float positive = element_value(raw, analog[i * 2]);
                    const float negative = element_value(raw, analog[i * 2 + 1]);
                    if (positive < 0.0f || negative < 0.0f || (positive == 0.0f && negative == 0.0f))
                        continue;   // a button, or the stick at rest: the keyboard and the game's own value stay
                    *words[i] = static_cast<int16_t>(std::clamp(positive - negative, -1.0f, 1.0f) * 32767.0f);
                }
            }
            if (owns)
                *cameraX = *cameraY = 0;
        }

        // ---- Rumble ----

        bool motor[3] = {};
        int rumbleSlot = -1;

        void set_rumble(int slot, WORD low, WORD high)
        {
            using XidiVibration = bool(__cdecl*)(short, WORD, WORD);
            static const HMODULE xidi = GetModuleHandleW(L"Xidi.32.dll");
            static const auto send = xidi ? reinterpret_cast<XidiVibration>(GetProcAddress(xidi, "XidiSendVibration")) : nullptr;
            if (send)
            {
                send(static_cast<short>(slot), low, high);
                return;
            }
            struct Vibration
            {
                WORD left, right;
            };
            using SetState = DWORD(WINAPI*)(DWORD, Vibration*);
            static HMODULE xinput = LoadLibraryW(L"xinput1_3.dll");
            static const auto set = xinput ? reinterpret_cast<SetState>(GetProcAddress(xinput, "XInputSetState")) : nullptr;
            if (set)
            {
                Vibration v{ low, high };
                set(static_cast<DWORD>(slot), &v);
            }
        }

        void send_rumble()
        {
            const int slot = raw.connected ? raw.slot : -1;
            if (rumbleSlot >= 0 && rumbleSlot != slot)
                set_rumble(rumbleSlot, 0, 0);
            rumbleSlot = slot;
            if (slot >= 0)
                set_rumble(slot, motor[2] ? 65535 : 0, motor[1] ? 39321 : 0);   // large motor, small motor
        }

        int __cdecl vibration_on(int, int which)
        {
            if (which == 1 || which == 2)
            {
                motor[which] = true;
                send_rumble();
            }
            return 0;
        }

        int __cdecl vibration_off(int, int which)
        {
            if (which == 1 || which == 2)
            {
                motor[which] = false;
                send_rumble();
            }
            return 0;
        }

        // The game's "stop every effect" ends with a call (after a loop that jumps
        // back into its first instructions, so its start cannot be hooked): that
        // call is pointed here
        int(__cdecl* realStopCall)(int) = nullptr;
        int __cdecl stop_all(int which)
        {
            const int result = realStopCall(which);
            motor[1] = motor[2] = false;
            send_rumble();
            return result;
        }
    }

    const Pad& pad() { return current; }

    void on_frame(void (*callback)()) { frameCallback = callback; }

    void camera_owns_look(bool own)
    {
        if (!own)
            lookX = lookY = 0;
        owns = own;
    }

    std::pair<int, int> take_look_mouse()
    {
        std::pair<int, int> out{ lookX, lookY };
        lookX = lookY = 0;
        return out;
    }

    void install(const Settings& s, const Game& g)
    {
        settings = s;
        game = g;

        if (g.inputFrame && hook::create(g.inputFrame, &input_frame, &realInputFrame))
            logfile::line("Input: pad read each frame through XInput (dead zone %.2f)", s.stickDeadzone);
        else
            logfile::line("Input: NOT HOOKED, the input frame was not found; no analog sticks or shoulder camera look");

        if (g.analogWords && g.padBindings && hook::create(g.analogWords, &analog_words, &realAnalogWords))
            logfile::line("Input: analog sticks %s", s.analogSticks ? "on" : "off (AnalogSticks = 0)");
        else
            logfile::line("Input: analog sticks NOT AVAILABLE, the stick words or the bindings were not found");

        if (s.linearLookPitch && g.lookPitchSquare)
        {
            const uint8_t fabs[2] = { 0xD9, 0xE1 };     // fmul st, st(1) -> fabs: |pitch| instead of pitch squared
            logfile::line(hook::write(g.lookPitchSquare + 2, fabs, sizeof(fabs)) ?
                "Input: first person looks up and down linearly" : "Input: FAILED to patch the first person pitch");
        }

        if (s.rumble)
        {
            const bool on = g.vibrationOn && hook::create(g.vibrationOn, &vibration_on, static_cast<decltype(&vibration_on)*>(nullptr));
            const bool off = g.vibrationOff && hook::create(g.vibrationOff, &vibration_off, static_cast<decltype(&vibration_off)*>(nullptr));
            bool stop = false;
            if (g.vibrationStopAll && g.vibrationStopAll[0x1A] == 0xE8)
            {
                realStopCall = reinterpret_cast<decltype(realStopCall)>(hook::branch_target(g.vibrationStopAll + 0x1A));
                stop = realStopCall && hook::write_call(g.vibrationStopAll + 0x1A, reinterpret_cast<const void*>(&stop_all));
            }
            logfile::line(on && off && stop ? "Input: rumble goes to the pad (Xidi, or XInput without it)" : "Input: rumble NOT HOOKED");
        }
        else
            logfile::line("Input: rumble off (Rumble = 0)");
    }
}
