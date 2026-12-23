// The over-the-shoulder camera for Silent Hill 3.
//
// The camera itself is sh2_ots's (common/camera.cpp): the same orbit,
// framing, smoothing and collision, with the numbers from sh3_linux.ini.
// Where it hooks into SH3 comes from ThirteenAG's SilentHill3.FusionFix
// modern camera (WidescreenFixesPack, source/SilentHill3.FusionFix/Camera.ixx
// and Input.ixx, GPL-3.0), which found these places in the game and showed
// how to drive them:
//
//   - the end of the game's camera update, where the view is replaced,
//   - the game's segment query, for collision,
//   - the control type (camera-relative "2D" controls while the camera runs),
//   - the heading reference camera-relative movement turns against,
//   - the auto-aim pick (the enemy nearest the screen's centre wins),
//   - facing while aiming with no target (Heather turns to where we look).
//
// The game's own camera keeps running underneath: cutscenes, scripted camera
// moves, item and death cameras, menus and the map use it as before, and only
// the final camera matrix changes during free gameplay. Glue (logic.cpp) is
// ours: standing still, Heather turns to face where the camera looks.

#include "ots.hpp"

#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#include "camera.hpp"
#include "hook.hpp"
#include "log.hpp"
#include "logic.hpp"
#include "pad.hpp"
#include "pattern.hpp"
#include "quality.hpp"

namespace sh3
{
    namespace
    {
        using ots::Framing;
        using ots::Look;
        using ots::OtsCamera;
        using ots::Subject;
        using ots::Vec3;
        using ots::View;

        constexpr float UnitsPerMetre = 500.0f;
        constexpr float ShoulderHeightMetres = 1.3f;    // Heather's shoulders above her origin (her feet)
        constexpr float MouseRadiansPerCount = 0.0024f;
        constexpr float StickRadiansPerSecond = 2.4f;
        constexpr float StickPitchShare = 0.75f;
        constexpr float AimTurnRate = 15.0f;            // per second, facing while aiming with no target

        Settings settings;
        Addresses addr;
        OtsCamera camera;
        Glue glue;

        bool enabled = true;
        bool rightShoulder = true;
        bool active = false;            // our camera drove the view this frame
        bool playerTicked = false;      // the player update ran since the camera's last frame
        LARGE_INTEGER lastPlayerTick{}; // when it last ran
        int inactiveFrames = 1000;
        float yaw = 0.0f;               // the camera's yaw this frame, for movement, aiming and auto-aim
        float forwardX = 0.0f, forwardZ = 1.0f;
        float gameProjection = 0.0f;    // the game's projection distance while we zoom
        int lastFights = 0;

        // ---- Game functions and variables ----

        void(__cdecl* setCameraMatrix)(int parent, const float* matrix) = nullptr;
        const float* gameMatrix = nullptr;     // the camera matrix the frame is drawn with
        void(__cdecl* setProjection)(float distance) = nullptr;
        int*(__cdecl* segmentQuery)(int* result, void* ignore, const float* from, const float* to, int mask) = nullptr;
        float* playerDt = nullptr;
        uint8_t* headingSlot = nullptr;         // [1]: the latch byte
        float* headingReference = nullptr;      // two camera yaws camera-relative movement uses
        int32_t* aimCandidateCount = nullptr;   // 20 - count
        uint8_t* aimCandidates = nullptr;       // 20 entries of 20 bytes: +0 object, +4 kind
        float* stickLX = nullptr;
        float* stickLY = nullptr;
        float* stickRX = nullptr;
        float* stickRY = nullptr;
        uint8_t* playerInput = nullptr;         // this frame's input record

        float* player()
        {
            return addr.player && *addr.player ? reinterpret_cast<float*>(*addr.player) : nullptr;
        }

        // ---- The mouse, through the game's own DirectInput mouse ----
        //
        // The game reads the mouse with DirectInput. While the camera runs, its
        // movement goes to the camera and the game sees none (buttons and the
        // wheel still reach the game).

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
        bool hideMouse = false;
        bool blockInput = false;    // photo mode: the game sees no keys, buttons or sticks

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
                if (hideMouse || blockInput)
                    mouse.lX = mouse.lY = 0;
                if (blockInput)
                    std::memset(data, 0, size);
            }
            else if (blockInput && type == DI8DEVTYPE_KEYBOARD)
                std::memset(data, 0, size);
            else if (blockInput && type != 0)
                neutral_joystick(device, size, data);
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
                    if (in.dwOfs != DIMOFS_Z && (hideMouse || blockInput))
                        in.dwData = 0;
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
            const BYTE type = BYTE(GET_DIDEVICE_TYPE(info.dwDevType));
            devices.push_back({ device, type });
            void** vtable = *reinterpret_cast<void***>(device);
            if (!table_of(device))
            {
                tables.push_back({ vtable, reinterpret_cast<GetStateFn>(vtable[9]), reinterpret_cast<GetDataFn>(vtable[10]) });
                void* state = reinterpret_cast<void*>(&get_device_state);
                void* data = reinterpret_cast<void*>(&get_device_data);
                hook::write(&vtable[9], &state, sizeof(state));
                hook::write(&vtable[10], &data, sizeof(data));
            }
            if (type == DI8DEVTYPE_MOUSE)
                logfile::line("Camera: the game's mouse is a DirectInput device; its movement drives the camera while it runs");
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

        // The game reads the mouse buttons for its menu cursor with GetKeyState
        using GetKeyStateFn = SHORT(WINAPI*)(int);
        GetKeyStateFn realGetKeyState = nullptr;

        SHORT WINAPI get_key_state(int vk)
        {
            if (blockInput)
                return 0;
            return realGetKeyState ? realGetKeyState(vk) : GetKeyState(vk);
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

        // ---- Keys ----

        bool keyWasDown[256] = {};

        bool game_in_front()
        {
            HWND front = GetForegroundWindow();
            DWORD pid = 0;
            if (front)
                GetWindowThreadProcessId(front, &pid);
            return pid == GetCurrentProcessId();
        }

        bool pressed(int vk)
        {
            if (vk <= 0 || vk > 255)
                return false;
            const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
            const bool edge = down && !keyWasDown[vk];
            keyWasDown[vk] = down;
            return edge;
        }

        // ---- Collision: the fraction of from -> to that is free of walls ----

        float free_fraction(const Vec3& from, const Vec3& to)
        {
            if (!segmentQuery)
                return -1.0f;
            int result[10] = {};
            float a[4] = { from.x, from.y, from.z, 1.0f };
            float b[4] = { to.x, to.y, to.z, 1.0f };
            segmentQuery(result, nullptr, a, b, 0x103E);
            if (result[0] == 0)
                return 1.0f;
            const auto hit = reinterpret_cast<const float*>(&result[1]);
            const float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];
            const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (length < 1.0f)
                return 1.0f;
            const float hx = hit[0] - a[0], hy = hit[1] - a[1], hz = hit[2] - a[2];
            return std::clamp(std::sqrt(hx * hx + hy * hy + hz * hz) / length, 0.0f, 1.0f);
        }

        // ---- When the camera may run ----

        bool can_run()
        {
            if (!enabled || !playerTicked)
                return false;
            float* p = player();
            if (!p)
                return false;
            if ((addr.cameraMode && *addr.cameraMode != 0) || (addr.cameraFlags && (*addr.cameraFlags & 3)) ||
                (addr.renderMode && *addr.renderMode == 2) || (addr.eventId && *addr.eventId != -1) ||
                (addr.pauseActive && *addr.pauseActive))
                return false;
            if (*reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(p) + 0x180) <= 0.0f)   // health: dead
                return false;
            return true;
        }

        // For the debug log: the first thing that keeps the camera off
        const char* why_not()
        {
            if (!enabled) return "turned off with the toggle key";
            if (!playerTicked) return "the player did not update (menu, loading or photo mode)";
            if (!player()) return "no player";
            if (addr.cameraMode && *addr.cameraMode != 0) return "scripted camera";
            if (addr.cameraFlags && (*addr.cameraFlags & 3)) return "camera flags";
            if (addr.renderMode && *addr.renderMode == 2) return "render mode";
            if (addr.eventId && *addr.eventId != -1) return "event";
            if (addr.pauseActive && *addr.pauseActive) return "pause";
            return "Heather is dead";
        }

        void stop()
        {
            if (active)
                logfile::debug_line("Camera: the game's camera (%s)", why_not());
            if (active && setProjection && gameProjection > 0.0f)
                setProjection(gameProjection);
            active = false;
            hideMouse = false;
            ++inactiveFrames;
            glue.reset();
        }

        // ---- Every frame, at the end of the game's camera update ----

        void update()
        {
            // Hotkeys work whether or not the camera runs
            if (game_in_front())
            {
                if (pressed(settings.toggleKey))
                {
                    enabled = !enabled;
                    logfile::line("Camera: %s (toggle key)", enabled ? "on" : "off, the game's camera");
                }
                if (pressed(settings.swapShoulderKey))
                    rightShoulder = !rightShoulder;
            }
            else
            {
                for (auto& k : keyWasDown)
                    k = false;
            }

            const bool run = can_run();
            playerTicked = false;
            if (!run)
            {
                take_mouse();
                stop();
                return;
            }

            float* p = player();
            const float dt = std::clamp(playerDt ? *playerDt : 1.0f / 60.0f, 0.0f, 0.1f);
            const bool aiming = addr.aiming && *addr.aiming;

            // Back from a cutscene or a long break: start behind Heather
            if (inactiveFrames > 30)
                camera.reset();
            inactiveFrames = 0;

            // Input
            Look look;
            if (game_in_front())
            {
                const auto [mx, my] = take_mouse();
                const auto stick = pad::poll(settings.stickDeadzone);
                const float sx = stick.x * std::fabs(stick.x);
                const float sy = stick.y * std::fabs(stick.y);
                const float stickSpeed = StickRadiansPerSecond * settings.stickSensitivity;
                const float mouseScale = MouseRadiansPerCount * settings.mouseSensitivity;
                float turn = sx * stickSpeed * dt + float(mx) * mouseScale;
                // Mouse down and stick down look down; pitch is positive looking up
                float tilt = sy * stickSpeed * StickPitchShare * dt - float(my) * mouseScale;
                if (settings.invertX)
                    turn = -turn;
                if (settings.invertY)
                    tilt = -tilt;
                look.yaw = turn;
                look.pitch = tilt;
                look.recentre = stick.clickPressed || pressed(VK_MBUTTON);
            }
            else
                take_mouse();

            Framing f{};
            f.distance = settings.distance;
            f.height = settings.height;
            f.shoulder = settings.shoulder;
            f.aimDistance = settings.aimDistance;
            f.aimShoulder = settings.aimShoulder;
            f.smoothing = settings.smoothing;
            f.smoothingSpeed = settings.smoothingSpeed;
            f.collision = settings.collision;
            f.unitsPerMetre = UnitsPerMetre;
            f.headHeight = ShoulderHeightMetres;

            Subject s;
            s.position = { p[0], p[1], p[2] };
            s.yaw = p[5];
            s.aiming = aiming;

            const View v = camera.update(f, s, look, dt, rightShoulder, free_fraction);
            yaw = v.yaw;
            forwardX = std::sin(v.yaw);
            forwardZ = std::cos(v.yaw);
            setCameraMatrix(0, v.world);

            // Field of view: 0 keeps the game's own. The game's view is
            // 2 atan(224 / 448) = 53.13 degrees high.
            if (!active && addr.projectionDistance)
                gameProjection = *addr.projectionDistance;
            if (settings.fieldOfView > 0.0f && setProjection && gameProjection > 0.0f)
            {
                const float vertical = settings.fieldOfView * 3.14159265f / 180.0f;
                const float zoom = 0.5f / std::tan(vertical * 0.5f);
                setProjection(gameProjection * zoom);
            }

            // Glue: standing still, Heather turns to where the camera looks
            if (settings.glueToCamera)
            {
                GlueInput in;
                in.position = s.position;
                in.heading = p[5];
                in.cameraYaw = v.yaw;
                in.dt = dt;
                in.aiming = aiming;
                in.targetLocked = addr.lockedTarget && *addr.lockedTarget != 0;
                in.unitsPerMetre = UnitsPerMetre;
                if (stickLX && stickLY)
                    in.stick = std::min(1.0f, 2.0f * std::hypot(*stickLX - 0.5f, *stickLY - 0.5f));
                float heading = p[5];
                if (glue.update(in, heading))
                    p[5] = heading;
                if (glue.fights() >= lastFights + 4)
                {
                    lastFights = glue.fights();
                    logfile::line("Camera: the game turned Heather back %d times while standing (motion state 0x%X); glue waits longer",
                        lastFights, addr.motionState ? *addr.motionState : -1);
                }
            }

            static bool announced = false;
            if (!active && !announced)
            {
                announced = true;
                logfile::line("Camera: driving the view (%s shoulder).%s", rightShoulder ? "right" : "left",
                    logfile::debug() ? "" : " Further hand-offs are not logged");
            }
            else if (!active)
                logfile::debug_line("Camera: driving the view, Heather at %.2f %.2f %.2f m", p[0] / UnitsPerMetre, p[1] / UnitsPerMetre,
                    p[2] / UnitsPerMetre);
            active = true;
            hideMouse = true;
        }

        bool (*photoFrame)() = nullptr;     // photo mode, when it has the camera
        bool tailRan = false;

        void __cdecl camera_tail(hook::Regs*)
        {
            tailRan = true;
            if (photoFrame && photoFrame())
            {
                for (auto& k : keyWasDown)      // no stale presses when the camera comes back
                    k = false;
                return;
            }
            update();
        }

        // ---- Hooks into the game's own systems ----

        void(__cdecl* realPlayerUpdate)(void*) = nullptr;

        void __cdecl player_update(void* object)
        {
            realPlayerUpdate(object);
            playerTicked = true;
            QueryPerformanceCounter(&lastPlayerTick);
        }

        // Camera-relative ("2D") controls while the camera runs
        uint8_t(__cdecl* realControlType)() = nullptr;

        uint8_t __cdecl control_type()
        {
            if (active)
                return 1;
            return realControlType();
        }

        // Movement turns against our camera's yaw
        void __cdecl heading(hook::Regs*)
        {
            if (!active)
                return;
            headingReference[0] = headingReference[1] = yaw;
            headingSlot[1] = 0;
        }

        // The right stick is the camera's: the game's search view sees it centred
        void sticks()
        {
            if (active && stickRX && stickRY)
                *stickRX = *stickRY = 0.5f;
        }

        // And the search view button does nothing (RS click recentres the camera)
        void __cdecl input_record(hook::Regs*)
        {
            if (active && playerInput)
                playerInput[0x06] = playerInput[0x2E] = 0;
        }

        // Auto-aim: the game takes the first suitable enemy of its candidate
        // list, sorted nearest first. While the camera runs the list is
        // ordered by angle to the camera's view for that pick, so the enemy
        // nearest the screen's centre wins; enemies far off centre keep
        // their distance order.
        int(__cdecl* realSelectTarget)(float*, float*) = nullptr;

        int __cdecl select_target(float* p, float* aimPoint)
        {
            if (!active || !aimCandidateCount || !aimCandidates)
                return realSelectTarget(p, aimPoint);
            constexpr size_t Entry = 20;
            const int count = std::clamp(20 - *aimCandidateCount, 0, 20);
            std::vector<uint8_t> saved(aimCandidates, aimCandidates + count * Entry);
            std::vector<std::pair<float, int>> order;
            for (int i = 0; i < count; ++i)
            {
                float key = 1000.0f + float(i);
                const uint8_t* entry = saved.data() + i * Entry;
                float* object = nullptr;
                int32_t kind = 0;
                std::memcpy(&object, entry, sizeof(object));
                std::memcpy(&kind, entry + 4, sizeof(kind));
                if (object && kind == 1 && pattern::readable(object, 12))
                {
                    const float dx = object[0] - p[0], dz = object[2] - p[2];
                    const float length = std::sqrt(dx * dx + dz * dz);
                    if (length > 1.0f)
                    {
                        const float angle = std::acos(std::clamp((dx * forwardX + dz * forwardZ) / length, -1.0f, 1.0f));
                        if (angle < 0.45f)
                            key = angle;
                    }
                }
                order.emplace_back(key, i);
            }
            std::stable_sort(order.begin(), order.end());
            for (int i = 0; i < count; ++i)
                std::memcpy(aimCandidates + i * Entry, saved.data() + order[i].second * Entry, Entry);
            const int result = realSelectTarget(p, aimPoint);
            std::memcpy(aimCandidates, saved.data(), saved.size());
            return result;
        }

        // Facing while aiming: with no target, Heather turns to where the camera looks
        void(__cdecl* realFace)(int) = nullptr;

        void __cdecl face_target(int useAimPoint)
        {
            float* p = player();
            if (active && p && addr.aiming && *addr.aiming && addr.lockedTarget && *addr.lockedTarget == 0)
            {
                const float target = std::atan2(forwardX, forwardZ);
                const float dt = playerDt ? *playerDt : 1.0f / 60.0f;
                const float delta = ots::wrap_angle(target - p[5]);
                p[5] = std::fabs(delta) < 0.01f ? target : ots::wrap_angle(p[5] + delta * std::min(1.0f, AimTurnRate * dt));
                return;
            }
            realFace(useAimPoint);
        }

        uint8_t* find(const char* name, const char* bytes)
        {
            uint8_t* hit = pattern::find_unique(pattern::section(nullptr, ".text"), pattern::parse(bytes));
            logfile::line(hit ? "  %-15s %p" : "  %-15s NOT FOUND", name, static_cast<void*>(hit));
            return hit;
        }

        template<class T>
        T* pointer_at(const uint8_t* at)
        {
            uint32_t value = 0;
            std::memcpy(&value, at, sizeof(value));
            return reinterpret_cast<T*>(static_cast<uintptr_t>(value));
        }
    }

    void install_camera(const Settings& s, const Addresses& a)
    {
        settings = s;
        addr = a;
        enabled = s.camera;
        rightShoulder = s.shoulder >= 0.0f;
        if (!rightShoulder)
            settings.shoulder = -s.shoulder, settings.aimShoulder = -s.aimShoulder;

        logfile::line("Camera:");
        uint8_t* tail = find("CameraTail", "68 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 8B 0D ? ? ? ? 8B 15 ? ? ? ? A3 ? ? ? ? A1 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? 89 0D ? ? ? ? 89 15");
        uint8_t* matrix = find("SetCameraMatrix", "55 8B EC 8B 4D 0C 8B 45 08 51 68 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00");
        uint8_t* playerUpdate = find("PlayerUpdate", "56 8B 74 24 08 8B 46 7C 83 E8 00 74 6F 48 75 7D E8 ? ? ? ? E8 ? ? ? ? 56 E8 ? ? ? ?");
        uint8_t* controlType = find("ControlType", "FE C8 24 01 A2 ? ? ? ? E8 ? ? ? ? 0F BE 15 ? ? ? ? 0F B6 C8 3B D1 A1 ? ? ? ? 75 07 25 FF FD FF FF");
        uint8_t* headingSite = find("Heading", "0F B6 0D ? ? ? ? 83 C4 08 D9 1C 8D ? ? ? ? 8B 15 ? ? ? ? 8B 0D ? ? ? ? 8D 41 FE 83 F8 2A");
        uint8_t* dt = find("PlayerDt", "56 E8 ? ? ? ? A3 ? ? ? ? E8 ? ? ? ? D9 1D ? ? ? ? 8B 74 24 08 6A 00 56 C7 86 14 01 00 00");
        uint8_t* segment = find("SegmentQuery", "83 EC 14 55 8B 6C 24 24 D9 45 00 57 8B 7C 24 2C D8 27 8B 44 24 20 D9 45 04 6A 00");
        uint8_t* targeting = find("Targeting", "55 8B EC 83 E4 F0 83 EC 74 8B 15 ? ? ? ? 83 FA 14 53 56 57 0F 84 ? ? ? ? B8 14 00 00 00");
        uint8_t* facing = find("Facing", "A1 ? ? ? ? 83 EC 08 85 C0 0F 84 ? ? ? ? 8A 0D ? ? ? ? 84 C9 0F 84 ? ? ? ?");
        uint8_t* stickSite = find("Sticks", "6A 12 6A 00 E8 ? ? ? ? D9 1D ? ? ? ? 6A 13 6A 00 E8 ? ? ? ? D9 1D ? ? ? ? 6A 10 6A 00 E8");
        uint8_t* record = find("InputRecord", "51 56 57 BF ? ? ? ? EB 06 8D 9B 00 00 00 00 8D 47 C0 B9 10 00 00 00 8B F0 F3 A5");
        uint8_t* sampler = find("InputSampler", "E8 ? ? ? ? 8B 15 ? ? ? ? 53 52 57 E8 ? ? ? ? 83 C4 0C 83 F8 FF A3");

        if (!tail || !matrix || !playerUpdate || !controlType || !headingSite || !addr.player)
        {
            logfile::line("Camera: the game's camera code was not all found, so the camera stays off");
            return;
        }

        setCameraMatrix = reinterpret_cast<decltype(setCameraMatrix)>(matrix);
        gameMatrix = pointer_at<float>(matrix + 11);    // where it copies the matrix to
        setProjection = reinterpret_cast<decltype(setProjection)>(addr.setProjection);
        segmentQuery = reinterpret_cast<decltype(segmentQuery)>(segment);
        playerDt = dt ? pointer_at<float>(dt + 18) : nullptr;
        headingSlot = pointer_at<uint8_t>(headingSite + 3);
        headingReference = pointer_at<float>(headingSite + 13);
        if (targeting)
        {
            aimCandidateCount = pointer_at<int32_t>(targeting + 11);
            aimCandidates = pointer_at<uint8_t>(targeting + 0x36);
        }
        if (stickSite)
        {
            stickLX = pointer_at<float>(stickSite + 0x0B);
            stickLY = pointer_at<float>(stickSite + 0x1A);
            stickRX = pointer_at<float>(stickSite + 0x29);
            stickRY = pointer_at<float>(stickSite + 0x38);
        }
        if (record)
            playerInput = pointer_at<uint8_t>(record + 4) - 0x240;

        int problems = 0;
        auto check = [&](bool ok, const char* what)
        {
            if (!ok)
            {
                logfile::line("  %-15s NOT SET", what);
                ++problems;
            }
        };
        check(hook::Stub(tail, 5).call(&camera_tail).original().finish(), "CameraTail");
        check(hook::create(playerUpdate, &player_update, &realPlayerUpdate), "PlayerUpdate");
        check(hook::create(hook::branch_target(controlType + 9), &control_type, &realControlType), "ControlType");
        check(hook::Stub(headingSite + 23, 6).call(&heading).original().finish(), "Heading");
        if (targeting)
            check(hook::create(targeting, &select_target, &realSelectTarget), "Targeting");
        if (facing)
            check(hook::create(facing, &face_target, &realFace), "Facing");
        if (stickSite)
            set_after_sticks(&sticks);     // quality.cpp owns the hook at that place
        if (sampler && playerInput)
            check(hook::Stub(sampler + 5, 6).call(&input_record).original().finish(), "InputRecord");

        void* old = nullptr;
        const bool mouse = hook::patch_slot(hook::iat_slot(nullptr, "dinput8.dll", "DirectInput8Create"),
            reinterpret_cast<void*>(&direct_input8_create), &old);
        realDirectInput8Create = reinterpret_cast<Create8Fn>(old);
        check(mouse, "Mouse");
        old = nullptr;
        if (hook::patch_slot(hook::iat_slot(nullptr, "user32.dll", "GetKeyState"), reinterpret_cast<void*>(&get_key_state), &old))
            realGetKeyState = reinterpret_cast<GetKeyStateFn>(old);

        logfile::line("Camera: %s at start, %.2f m back, %.2f m %s shoulder, aim %.2f m, glue %s, collision %s, pad %s, %d problem(s). "
                      "%s toggles, %s swaps shoulders",
            enabled ? "on" : "off", settings.distance, settings.shoulder, rightShoulder ? "right" : "left", settings.aimDistance,
            settings.glueToCamera ? "on" : "off", settings.collision && segmentQuery ? "on" : "off",
            pad::available() ? "right stick through XInput" : "NOT AVAILABLE (no xinput1_3)", problems,
            settings.toggleKey == 0x71 ? "F2" : "the Toggle key", settings.swapShoulderKey == 0x72 ? "F3" : "the SwapShoulder key");
    }

    namespace camera_link
    {
        bool available() { return setCameraMatrix != nullptr; }
        void set_frame_callback(bool (*frame)()) { photoFrame = frame; }
        bool tail_ran()
        {
            const bool ran = tailRan;
            tailRan = false;
            return ran;
        }
        float* player() { return sh3::player(); }
        const float* game_matrix() { return gameMatrix; }
        void set_matrix(const float* world)
        {
            if (setCameraMatrix)
                setCameraMatrix(0, world);
        }
        float projection() { return addr.projectionDistance ? *addr.projectionDistance : 0.0f; }
        void set_projection(float distance)
        {
            if (setProjection && distance > 0.0f)
                setProjection(distance);
        }
        float free_fraction(const ots::Vec3& from, const ots::Vec3& to) { return sh3::free_fraction(from, to); }
        std::pair<long, long> take_mouse() { return sh3::take_mouse(); }
        long take_wheel() { return sh3::take_wheel(); }
        void block_game_input(bool block)
        {
            blockInput = block;
            if (stickRX && stickRY && block)
                *stickRX = *stickRY = 0.5f;
        }
        void release_camera() { stop(); }
        bool can_open()
        {
            return player() && !(addr.pauseActive && *addr.pauseActive) && !(addr.renderMode && *addr.renderMode == 2) &&
                !(addr.eventId && *addr.eventId != -1);
        }
        bool in_free_play()
        {
            if (!can_open() || !lastPlayerTick.QuadPart)
                return false;
            LARGE_INTEGER now, frequency;
            QueryPerformanceCounter(&now);
            QueryPerformanceFrequency(&frequency);
            return now.QuadPart - lastPlayerTick.QuadPart < frequency.QuadPart / 4;
        }
    }
}
