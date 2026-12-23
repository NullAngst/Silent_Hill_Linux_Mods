#include "gameinput.hpp"

#include <windows.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <vector>

#include "hook.hpp"
#include "log.hpp"

namespace sh2::gameinput
{
    namespace
    {
        // GetDeviceState and GetDeviceData are taken from each device the
        // game makes. SH2EE may have wrapped DirectInput8Create already; the
        // import is chained either way.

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

        // {BF798030-483A-4DA2-AA99-5D64ED369700}
        constexpr GUID IIDDirectInput8A = { 0xBF798030, 0x483A, 0x4DA2, { 0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00 } };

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
            logfile::debug_line("Input: the game made a DirectInput device, type %u (%s)", unsigned(GET_DIDEVICE_TYPE(info.dwDevType)), info.tszProductName);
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

    }

    void block_game(bool block)
    {
        if (block != blockInput)
            logfile::debug_line("Input: the game's DirectInput %s", block ? "blocked" : "back");
        blockInput = block;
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

    void install()
    {
        void* old = nullptr;
        if (hook::patch_slot(hook::iat_slot(nullptr, "dinput8.dll", "DirectInput8Create"), reinterpret_cast<void*>(&direct_input8_create), &old))
            realDirectInput8Create = reinterpret_cast<Create8Fn>(old);
        else
            logfile::line("Input: DirectInput8Create NOT HOOKED; photo mode cannot keep input from the game");
    }
}
