#include "input.hpp"

#include <windows.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <vector>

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

        // ---- The game's DirectInput devices (photo mode) ----
        //
        // The same approach as sh3_linux's ots.cpp: the device vtables'
        // GetDeviceState and GetDeviceData are taken when the game makes its
        // devices.

        using CreateDeviceFn = HRESULT(STDMETHODCALLTYPE*)(IDirectInput8A*, REFGUID, LPDIRECTINPUTDEVICE8A*, LPUNKNOWN);
        using GetStateFn = HRESULT(STDMETHODCALLTYPE*)(IDirectInputDevice8A*, DWORD, LPVOID);
        using GetDataFn = HRESULT(STDMETHODCALLTYPE*)(IDirectInputDevice8A*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);
        using Create8Fn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);

        Create8Fn realDirectInput8Create = nullptr;
        CreateDeviceFn realCreateDevice = nullptr;
        struct DeviceTable
        {
            void** vtable;
            GetStateFn getState;
            GetDataFn getData;
        };
        std::vector<DeviceTable> tables;
        struct Device
        {
            IDirectInputDevice8A* device;
            BYTE type;      // DI8DEVTYPE_*
        };
        std::vector<Device> devices;
        long mouseX = 0, mouseY = 0, mouseWheel = 0;
        bool blockInput = false;
        bool holdClicks = false;
        double clickSince = 0.0;    // when a stick click went down with the other up; 0 = none down
        bool chordSeen = false;

        // {BF798030-483A-4DA2-AA99-5D64ED369700}
        constexpr GUID IIDDirectInput8A = { 0xBF798030, 0x483A, 0x4DA2, { 0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00 } };
        constexpr int LeftClickButton = 10, RightClickButton = 11;     // Xidi's layout: A B X Y LB RB LT RT Back Start LS RS

        double seconds_now()
        {
            static LARGE_INTEGER frequency{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            return double(t.QuadPart) / double(frequency.QuadPart);
        }

        const DeviceTable* table_of(IDirectInputDevice8A* device)
        {
            void** vtable = *reinterpret_cast<void***>(device);
            for (const auto& t : tables)
            {
                if (t.vtable == vtable)
                    return &t;
            }
            return nullptr;
        }

        BYTE type_of(IDirectInputDevice8A* device)
        {
            for (const auto& d : devices)
            {
                if (d.device == device)
                    return d.type;
            }
            return 0;
        }

        // A stick at rest: every axis in the middle of the range the game set, no buttons, no hat
        void neutral_joystick(IDirectInputDevice8A* device, DWORD size, void* data)
        {
            if (size < sizeof(DIJOYSTATE))
                return;
            auto& joy = *static_cast<DIJOYSTATE*>(data);
            LONG* axes[] = { &joy.lX, &joy.lY, &joy.lZ, &joy.lRx, &joy.lRy, &joy.lRz, &joy.rglSlider[0], &joy.rglSlider[1] };
            const DWORD offsets[] = { DIJOFS_X, DIJOFS_Y, DIJOFS_Z, DIJOFS_RX, DIJOFS_RY, DIJOFS_RZ, DIJOFS_SLIDER(0), DIJOFS_SLIDER(1) };
            for (size_t i = 0; i < std::size(axes); ++i)
            {
                DIPROPRANGE range{};
                range.diph.dwSize = sizeof(range);
                range.diph.dwHeaderSize = sizeof(range.diph);
                range.diph.dwObj = offsets[i];
                range.diph.dwHow = DIPH_BYOFFSET;
                if (SUCCEEDED(device->GetProperty(DIPROP_RANGE, &range.diph)))
                    *axes[i] = range.lMin + (range.lMax - range.lMin) / 2;
            }
            for (auto& pov : joy.rgdwPOV)
                pov = 0xFFFFFFFF;
            const size_t buttons = size == sizeof(DIJOYSTATE2) ? sizeof(DIJOYSTATE2::rgbButtons) : sizeof(joy.rgbButtons);
            std::memset(reinterpret_cast<uint8_t*>(&joy) + offsetof(DIJOYSTATE, rgbButtons), 0, buttons);
        }

        // L3 or R3 alone waits a moment; with the other it is photo mode's and never reaches the game
        void hold_clicks(DIJOYSTATE& joy)
        {
            const bool left = (joy.rgbButtons[LeftClickButton] & 0x80) != 0;
            const bool right = (joy.rgbButtons[RightClickButton] & 0x80) != 0;
            if (!left && !right)
            {
                clickSince = 0.0;
                chordSeen = false;
                return;
            }
            const double t = seconds_now();
            if (clickSince == 0.0)
                clickSince = t;
            if (left && right)
                chordSeen = true;
            if (chordSeen || t - clickSince < 0.15)
                joy.rgbButtons[LeftClickButton] = joy.rgbButtons[RightClickButton] = 0;
        }

        HRESULT STDMETHODCALLTYPE get_device_state(IDirectInputDevice8A* device, DWORD size, LPVOID data)
        {
            const DeviceTable* t = table_of(device);
            const HRESULT result = t ? t->getState(device, size, data) : DIERR_GENERIC;
            if (FAILED(result) || !data)
                return result;
            const BYTE type = type_of(device);
            if (type == DI8DEVTYPE_MOUSE && (size == sizeof(DIMOUSESTATE) || size == sizeof(DIMOUSESTATE2)))
            {
                auto& mouse = *static_cast<DIMOUSESTATE*>(data);
                mouseX += mouse.lX;
                mouseY += mouse.lY;
                mouseWheel += mouse.lZ;
                if (blockInput)
                    std::memset(data, 0, size);
            }
            else if (type == DI8DEVTYPE_KEYBOARD)
            {
                if (blockInput)
                    std::memset(data, 0, size);
            }
            else if (type != 0 && size >= sizeof(DIJOYSTATE))
            {
                if (blockInput)
                    neutral_joystick(device, size, data);
                else if (holdClicks)
                    hold_clicks(*static_cast<DIJOYSTATE*>(data));
            }
            return result;
        }

        HRESULT STDMETHODCALLTYPE get_device_data(IDirectInputDevice8A* device, DWORD size, LPDIDEVICEOBJECTDATA data, LPDWORD count, DWORD flags)
        {
            const DeviceTable* t = table_of(device);
            const HRESULT result = t ? t->getData(device, size, data, count, flags) : DIERR_GENERIC;
            if (FAILED(result) || !data || !count || (flags & DIGDD_PEEK))
                return result;
            const BYTE type = type_of(device);
            if (type == 0)
                return result;
            auto item = [&](DWORD i) -> DIDEVICEOBJECTDATA&
            {
                return *reinterpret_cast<DIDEVICEOBJECTDATA*>(reinterpret_cast<uint8_t*>(data) + i * size);
            };
            DWORD kept = 0;
            for (DWORD i = 0; i < *count; ++i)
            {
                DIDEVICEOBJECTDATA& in = item(i);
                bool keep = true;
                if (type == DI8DEVTYPE_MOUSE && (in.dwOfs == DIMOFS_X || in.dwOfs == DIMOFS_Y || in.dwOfs == DIMOFS_Z))
                {
                    (in.dwOfs == DIMOFS_X ? mouseX : in.dwOfs == DIMOFS_Y ? mouseY : mouseWheel) += LONG(in.dwData);
                    if (blockInput)
                        keep = false;
                }
                else if (blockInput)
                {
                    // Releases still reach the game, so nothing is left held down after photo mode; presses do not
                    const bool press = type != DI8DEVTYPE_MOUSE && type != DI8DEVTYPE_KEYBOARD ? true : (in.dwData & 0x80) != 0;
                    keep = !press;
                }
                if (keep)
                {
                    if (kept != i)
                        std::memcpy(&item(kept), &in, size);
                    ++kept;
                }
            }
            *count = kept;
            return result;
        }

        HRESULT STDMETHODCALLTYPE create_device(IDirectInput8A* input, REFGUID guid, LPDIRECTINPUTDEVICE8A* out, LPUNKNOWN outer)
        {
            const HRESULT result = realCreateDevice(input, guid, out, outer);
            if (FAILED(result) || !out || !*out)
                return result;
            IDirectInputDevice8A* device = *out;
            // A new device can get a released one's address; forget what was there
            std::erase_if(devices, [device](const Device& d) { return d.device == device; });
            DIDEVICEINSTANCEA info{};
            info.dwSize = sizeof(info);
            if (FAILED(device->GetDeviceInfo(&info)))
                return result;
            devices.push_back({ device, BYTE(GET_DIDEVICE_TYPE(info.dwDevType)) });
            void** vtable = *reinterpret_cast<void***>(device);
            if (!table_of(device))
            {
                tables.push_back({ vtable, reinterpret_cast<GetStateFn>(vtable[9]), reinterpret_cast<GetDataFn>(vtable[10]) });
                void* state = reinterpret_cast<void*>(&get_device_state);
                void* stateData = reinterpret_cast<void*>(&get_device_data);
                hook::write(&vtable[9], &state, sizeof(state));
                hook::write(&vtable[10], &stateData, sizeof(stateData));
            }
            return result;
        }

        HRESULT WINAPI direct_input8_create(HINSTANCE instance, DWORD version, REFIID iid, LPVOID* out, LPUNKNOWN outer)
        {
            const HRESULT result = realDirectInput8Create(instance, version, iid, out, outer);
            if (SUCCEEDED(result) && out && *out && IsEqualGUID(iid, IIDDirectInput8A) && !realCreateDevice)
            {
                void** vtable = *reinterpret_cast<void***>(*out);
                realCreateDevice = reinterpret_cast<CreateDeviceFn>(vtable[3]);
                void* mine = reinterpret_cast<void*>(&create_device);
                hook::write(&vtable[3], &mine, sizeof(mine));
            }
            return result;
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
            // Photo mode keeps input from the game, and stops it before it can end an effect: quiet until then
            if (slot >= 0)
                set_rumble(slot, motor[2] && !blockInput ? 65535 : 0, motor[1] && !blockInput ? 39321 : 0);     // large motor, small motor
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

    void block_game(bool block)
    {
        if (block == blockInput)
            return;
        blockInput = block;
        if (settings.rumble && (motor[1] || motor[2]))
            send_rumble();
    }

    std::pair<long, long> take_mouse()
    {
        std::pair<long, long> out{ mouseX, mouseY };
        mouseX = mouseY = 0;
        return out;
    }

    long take_wheel()
    {
        const long out = mouseWheel;
        mouseWheel = 0;
        return out;
    }

    void hold_stick_clicks(bool hold) { holdClicks = hold; }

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

        void* old = nullptr;
        if (hook::patch_slot(hook::iat_slot(nullptr, "dinput8.dll", "DirectInput8Create"), reinterpret_cast<void*>(&direct_input8_create), &old))
            realDirectInput8Create = reinterpret_cast<Create8Fn>(old);
        else
            logfile::line("Input: DirectInput8Create NOT HOOKED; photo mode cannot keep input from the game");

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
