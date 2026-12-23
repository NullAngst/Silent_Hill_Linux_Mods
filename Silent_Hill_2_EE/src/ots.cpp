#include "ots.hpp"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "addresses.hpp"
#include "camera.hpp"
#include "hook.hpp"
#include "input.hpp"
#include "log.hpp"
#include "pattern.hpp"
#include "rawmouse.hpp"
#include "rooms.hpp"

namespace ots
{
    namespace
    {
        using sh2::Id;

        constexpr uint32_t RoomTownLake = 0x0E;   // R_TOWN_LAKE, the boat stage
        // Metres from James's origin (his feet) to his shoulders. The game's
        // own chase camera aims at 937.5 and 812.5 units above the same
        // origin, 1.9 m and 1.6 m at 500 units per metre.
        constexpr float ShoulderHeightMetres = 1.45f;
        // Fallback for the screen half height in projection units, used only
        // if the value after the FOV looks wrong.
        constexpr float ProjectionHalfHeight = 224.0f;

        Settings settings;
        RoomList excluded;
        OtsCamera camera;

        bool modEnabled = true;
        void (*photoView)() = nullptr;          // photo mode owns the view while set
        std::vector<void (*)()> frameCallbacks;
        bool shoulderSwapped = false;
        bool active = false;
        bool fovHeld = false;
        uint32_t lastActiveRoom = 0xFFFFFFFF;
        bool reorbitPending = true;

        // For TurnWithCamera: where James was last frame, to tell if he moves
        Vec3 lastJamesPos;
        bool haveLastJamesPos = false;
        constexpr float MovingMetresPerSecond = 0.3f;    // slower than this counts as standing
        bool steering = false;        // latched: camera turns are steering James
        bool wasMoving = false;
        bool steerArmed = false;      // recentre pressed while walking: latch once behind him
        bool turningToCamera = false; // started walking forward: turning him to face the camera's way
        constexpr float TurnToCameraRate = 15.0f;         // per second, exponential
        constexpr float GlueRate = 12.0f;                 // per second, exponential
        constexpr float HalfPi = 1.5708f;

        // Last view we drove, handed to the game's camera getters so 2D
        // movement and camera-relative effects use our camera too.
        bool overrideView = false;
        Vec3 lastEye, lastTarget;
        using GetterFn = float*(__cdecl*)(float*);
        GetterFn originalEyeGetter = nullptr;
        GetterFn originalPointGetter = nullptr;
        std::string lastReason;
        rawmouse::Mode lastMouseMode = rawmouse::Mode::Off;
        LARGE_INTEGER frequency{}, lastTick{};

        // The hooked function takes no arguments; its return value is passed
        // through untouched because the camera function tail-jumps into it.
        using FrameFn = uint32_t(__cdecl*)();
        FrameFn originalFrame = nullptr;


        template<class T>
        T read(Id id, T fallback = T())
        {
            auto p = sh2::ptr<T>(id);
            return p ? *p : fallback;
        }

        Vec3 read_vec3(Id id, int offsetBytes)
        {
            auto base = reinterpret_cast<const uint8_t*>(sh2::get(id));
            Vec3 v;
            if (!base)
                return v;
            std::memcpy(&v.x, base + offsetBytes, sizeof(float));
            std::memcpy(&v.y, base + offsetBytes + 4, sizeof(float));
            std::memcpy(&v.z, base + offsetBytes + 8, sizeof(float));
            return v;
        }

        float seconds_since_last_tick()
        {
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            if (!lastTick.QuadPart || !frequency.QuadPart)
            {
                lastTick = now;
                return 0.0f;
            }
            const double dt = double(now.QuadPart - lastTick.QuadPart) / double(frequency.QuadPart);
            lastTick = now;
            return static_cast<float>(dt);
        }

        // Empty text: the OTS camera may drive the view this frame. Anything
        // else names why the game's own camera keeps it. reorbit = when the
        // OTS camera comes back, start from where the game camera looks
        // rather than where we left off (the scene changed under us).
        struct Reason
        {
            std::string text;
            bool reorbit = false;
            bool empty() const { return text.empty(); }
        };

        Reason inactive_reason(bool focused)
        {
            char text[96];
            if (photoView)
                return { "photo mode", true };
            if (!modEnabled)
                return { "turned off with the toggle key", true };
            if (!focused)
                return { "game window not in front" };
            if (read<uint8_t>(Id::EventIndex, 0xFF) != sh2::EventInGame)
            {
                const unsigned event = read<uint8_t>(Id::EventIndex, 0xFF);
                std::snprintf(text, sizeof(text), "event %u (menu, map, inventory, memo, save, FMV or game over)", event);
                return { text, event == 15 };   // 15 = FMV
            }
            if (read<uint8_t>(Id::MenuEvent, 0xFF) != sh2::MenuInGame)
                return { "menu" };
            if (read<uint8_t>(Id::FullscreenImageEvent) == 2)
                return { "fullscreen image or prompt" };
            if (const uint32_t cs = read<uint32_t>(Id::CutsceneId); cs != 0)
            {
                std::snprintf(text, sizeof(text), "cutscene 0x%02X", cs);
                return { text, true };
            }
            if (read<uint32_t>(Id::LoadingScreen) != 0)
                return { "loading", true };
            if (const int32_t mode = read<int32_t>(Id::CameraMode, sh2::CameraModeFollow);
                mode != sh2::CameraModeFollow)
            {
                std::snprintf(text, sizeof(text), "scripted camera (mode %d)", mode);
                return { text, true };
            }
            if (const uint32_t fade = read<uint32_t>(Id::TransitionState);
                fade != sh2::FadeNone && fade != sh2::FadeFromBlack)
                return { "fading out", true };
            if (read<int32_t>(Id::EnableInput) != sh2::InputEnabled)
                return { "player has no control (pickup, scripted move or event)" };
            if (read<uint8_t>(Id::SearchViewFlag) == sh2::SearchViewActive)
                return { "game's search view" };
            if (const uint32_t room = read<uint32_t>(Id::RoomId);
                sh2::has(Id::BoatFlag) && read<uint8_t>(Id::BoatFlag) == 1 && room == RoomTownLake)
                return { "boat", true };
            if (const uint32_t room = read<uint32_t>(Id::RoomId); excluded.contains(room))
            {
                std::snprintf(text, sizeof(text), "room 0x%02X %s is on the exclusion list", room, room_name(room));
                return { text, true };
            }
            if (sh2::has(Id::JamesHealth) && read<float>(Id::JamesHealth, 1.0f) <= 0.0f)
                return { "James is dead", true };
            return {};
        }

        // The FOV value is a projection distance. The screen's half width and
        // half height sit right after it (0x51D3A1 on v1.0 turns them into
        // angles), so vertical FOV = 2 atan(halfHeight / value).
        float fov_value(float degrees)
        {
            constexpr float Pi = 3.14159265f;
            float halfHeight = sh2::ptr<float>(Id::CameraFov)[2];
            if (!(halfHeight > 1.0f && halfHeight < 100000.0f))
                halfHeight = ProjectionHalfHeight;
            return halfHeight / std::tan(degrees * Pi / 360.0f);
        }

        bool can_hold_fov()
        {
            return sh2::has(Id::CameraFov) && sh2::has(Id::ProjectionUpdate);
        }

        void set_fov(float value)
        {
            auto fov = sh2::ptr<float>(Id::CameraFov);
            if (*fov == value)
                return;
            *fov = value;
            reinterpret_cast<void(__cdecl*)()>(sh2::get(Id::ProjectionUpdate))();
        }

        // Hand the zoom back to the game: the value it was easing towards.
        // 2D (camera-relative) controls while the camera runs: standing
        // still the camera orbits James, walking he goes where it faces. The
        // player's own option comes back whenever the game camera takes over,
        // so the options screen and saves keep it.
        bool controlsForced = false;
        uint8_t savedControls = sh2::ControlRotational;

        void force_2d_controls(bool on)
        {
            if (!settings.force2D || !sh2::has(Id::ControlType))
                return;
            uint8_t* controls = sh2::ptr<uint8_t>(Id::ControlType);
            if (on)
            {
                if (*controls != sh2::ControlDirectional)
                {
                    if (!controlsForced)
                        savedControls = *controls;
                    controlsForced = true;
                    *controls = sh2::ControlDirectional;
                }
            }
            else if (controlsForced)
            {
                *controls = savedControls;
                controlsForced = false;
            }
        }

        // 3D (tank) controls while the camera runs. With Force2DControls the
        // game's own setting is only replaced at the end of a frame, so on the
        // first one it still says 3D
        bool tank_controls()
        {
            if (settings.force2D && sh2::has(Id::ControlType))
                return false;
            return read<uint8_t>(Id::ControlType) == sh2::ControlRotational;
        }

        void restore_game_camera()
        {
            if (fovHeld && can_hold_fov())
                set_fov(sh2::has(Id::FovTarget) ? *sh2::ptr<float>(Id::FovTarget) : sh2::DefaultFov);
            fovHeld = false;
        }

        // Writes the camera into the game: our camera-to-world matrix goes
        // where the game's own camera setter (0x51FEA0 on v1.0) puts its
        // matrix. FrameHook runs this just before the game builds the drawn
        // view from it, and that view build also refreshes the camera position
        // and angles other systems read (0x51FD00, 0x51FD30 on v1.0). The
        // game camera's own eye, target and angles are left alone, so it keeps
        // tracking James underneath and hands back without a jump.
        void apply(const View& v)
        {
            auto matrix = sh2::ptr<float>(Id::ViewMatrix);
            std::memcpy(matrix, v.world, sizeof(v.world));
            *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(matrix) - 4) = 0;   // the setter clears this too
            if (sh2::has(Id::CullView))
                std::memcpy(sh2::ptr<float>(Id::CullView), v.view, sizeof(v.view));

            // Hold the zoom steady. The game eases its FOV per camera angle,
            // which made our view zoom in and out whenever the fixed camera
            // would have cut.
            if (can_hold_fov())
            {
                set_fov(settings.fieldOfView > 0.0f ? fov_value(settings.fieldOfView) : sh2::DefaultFov);
                fovHeld = true;
            }
        }

        // While aiming with nothing locked, turn James to where the camera looks
        void face_camera(const View& v, float dt)
        {
            if (!sh2::has(Id::JamesYaw))
                return;
            auto yaw = sh2::ptr<float>(Id::JamesYaw);
            const float delta = wrap_angle(v.yaw - *yaw);
            const float step = delta * std::fmin(1.0f, 15.0f * dt);
            *yaw = wrap_angle(std::fabs(delta) < 0.01f ? v.yaw : *yaw + step);
        }

        bool target_locked();   // defined with the aim helpers below

        // 3D controls only; 2D controls get our camera through the getters.
        //
        // Forward is where the camera faces: when James starts walking forward,
        // he turns quickly to the camera's direction, then steering latches.
        // While latched, each frame's camera turn is added to his heading.
        // Steering also latches if he starts walking (forward or back) with
        // the camera already behind him, or once the camera is behind him
        // after a recentre while he walks. It lets go when he stops, aims, or
        // turns out of the cone on his own. Sweeping the camera behind him
        // mid-walk does not latch, so the camera can look around freely.
        // Heading is actor + 0x30, wrapped to -pi..pi like the game's own turns.
        void steer_with_camera(const Subject& s, const Look& look, const View& v, float dt)
        {
            float dx = 0.0f, dz = 0.0f;
            bool moving = false;
            if (haveLastJamesPos && dt > 0.0f)
            {
                dx = s.position.x - lastJamesPos.x;
                dz = s.position.z - lastJamesPos.z;
                moving = std::sqrt(dx * dx + dz * dz) / dt > MovingMetresPerSecond * sh2::UnitsPerMetre;
            }
            lastJamesPos = s.position;
            haveLastJamesPos = true;

            constexpr float Pi = 3.14159265f;
            const float cone = settings.turnWithCameraAngle * Pi / 180.0f;
            const float before = v.yaw - look.yaw;   // where the camera was before this frame's turn
            const bool behind = std::fabs(wrap_angle(before - s.yaw)) <= cone;
            const bool tankControls = tank_controls();

            // Glued: James faces the camera's direction whenever the player has
            // control, standing or moving, so walking from against a wall or
            // object still goes where the camera looks. A locked target keeps
            // the game's own turn-to-target.
            if (settings.glueToCamera && tankControls && sh2::has(Id::JamesYaw) && !target_locked())
            {
                auto yaw = sh2::ptr<float>(Id::JamesYaw);
                const float delta = wrap_angle(v.yaw - *yaw);
                *yaw = std::fabs(delta) < 0.01f ? wrap_angle(v.yaw)
                                                : wrap_angle(*yaw + delta * std::fmin(1.0f, GlueRate * dt));
                steering = false;
                steerArmed = false;
                turningToCamera = false;
                wasMoving = moving;
                return;
            }

            if (!settings.turnWithCamera || !tankControls || !moving || s.aiming || !sh2::has(Id::JamesYaw))
            {
                steering = false;
                steerArmed = false;
                turningToCamera = false;
                wasMoving = moving;
                return;
            }

            if (!wasMoving)
            {
                // Just started moving. Forward means his motion is within 90
                // degrees of where he faces; backing up keeps his facing.
                const float motionYaw = std::atan2(dx, dz);
                const bool forward = std::fabs(wrap_angle(motionYaw - s.yaw)) < HalfPi;
                if (forward && !behind)
                    turningToCamera = true;
                else if (behind)
                    steering = true;
            }
            wasMoving = true;

            auto yaw = sh2::ptr<float>(Id::JamesYaw);
            if (turningToCamera)
            {
                const float delta = wrap_angle(v.yaw - *yaw);
                if (std::fabs(delta) < 0.02f)
                {
                    *yaw = wrap_angle(v.yaw);
                    turningToCamera = false;
                    steering = true;
                }
                else
                    *yaw = wrap_angle(*yaw + delta * std::fmin(1.0f, TurnToCameraRate * dt));
                return;
            }

            if (look.recentre)
                steerArmed = true;
            if (!steering && behind && steerArmed)
            {
                steering = true;
                steerArmed = false;
            }
            else if (steering && !behind)
                steering = false;

            if (steering && look.yaw != 0.0f)
                *yaw = wrap_angle(s.yaw + look.yaw);
        }

        float* __cdecl eye_getter_detour(float* out)
        {
            if (!overrideView)
                return originalEyeGetter(out);
            out[0] = lastEye.x;
            out[1] = lastEye.y;
            out[2] = lastEye.z;
            out[3] = 1.0f;
            return out;
        }

        float* __cdecl point_getter_detour(float* out)
        {
            if (!overrideView)
                return originalPointGetter(out);
            out[0] = lastTarget.x;
            out[1] = lastTarget.y;
            out[2] = lastTarget.z;
            return out;
        }

        // ---- Aim, collision and auto-aim ------------------------------------

        float lastYaw = 0.0f;
        bool lastAiming = false;
        bool healthLogged = false;

        bool is_aiming()
        {
            if (!sh2::has(Id::AimState))
                return false;
            const int32_t state = read<int32_t>(Id::AimState);
            return state >= sh2::AimStateFirst && state <= sh2::AimStateLast;
        }

        bool target_locked()
        {
            return sh2::has(Id::AimTarget) && read<uint32_t>(Id::AimTarget) != 0;
        }

        // Logged so the first test can confirm which states mean "weapon raised"
        void log_aim_change(bool aiming)
        {
            if (aiming == lastAiming)
                return;
            lastAiming = aiming;
            logfile::line("Aim %s (James state 0x%02X)", aiming ? "on" : "off", static_cast<unsigned>(read<int32_t>(Id::AimState)));
        }

        // The game's line query (cl_main.c). Result layout from 0x523860 on
        // v1.0: + 0 hit flag, + 4 hit point, + 0x14 surface plane, + 0x24
        // face. The second argument is scratch the query overwrites. The
        // buffer is oversized in case a build writes more.
        struct SegmentResult
        {
            int32_t hit;
            float point[4];
            float plane[4];
            void* face;
            uint8_t spare[0xD8];
        };
        using FloorQueryFn = void(__cdecl*)(SegmentResult*, float, const float*, const float*);
        using LineQueryFn = void(__cdecl*)(SegmentResult*, const float*, const float*);

        // Distance from "from" to the hit, or a negative number for no hit
        float hit_distance(const SegmentResult& r, const Vec3& from)
        {
            if (r.hit != 1)
                return -1.0f;
            const float hx = r.point[0] - from.x, hy = r.point[1] - from.y, hz = r.point[2] - from.z;
            const float d = std::sqrt(hx * hx + hy * hy + hz * hz);
            return std::isfinite(d) ? d : -1.0f;
        }

        // Free fraction of the line from -> to. Walls and other geometry come
        // from the full line query (0x526A90 on v1.0); floors from the floor
        // query (0x526910), which the full one does not cover. Nearest hit wins.
        float segment_free(const Vec3& from, const Vec3& to)
        {
            const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
            const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (!(length > 1.0f))
                return 1.0f;
            const float a[4] = { from.x, from.y, from.z, 1.0f };
            const float b[4] = { to.x, to.y, to.z, 1.0f };
            float nearest = length;
            if (sh2::has(Id::LineQuery))
            {
                SegmentResult r{};
                reinterpret_cast<LineQueryFn>(sh2::get(Id::LineQuery))(&r, a, b);
                const float d = hit_distance(r, from);
                if (d >= 0.0f && d < nearest)
                    nearest = d;
            }
            if (sh2::has(Id::SegmentQuery))
            {
                SegmentResult r{};
                reinterpret_cast<FloorQueryFn>(sh2::get(Id::SegmentQuery))(&r, 0.0f, a, b);
                const float d = hit_distance(r, from);
                if (d >= 0.0f && d < nearest)
                    nearest = d;
            }
            return std::fmin(1.0f, std::fmax(0.0f, nearest / length));
        }

        // Auto-aim. The game's first pick (0x542910 on v1.0) walks a candidate
        // list of 12-byte records (actor pointer first) and takes the first
        // enemy that passes its own checks. While the OTS camera drives the
        // view, the list is put in order of angle from the camera's forward for
        // the call and put back afterwards, so the game's own rules still
        // decide who can be targeted. Same idea as FusionFix's SH3 camera.
        struct TargetRecord
        {
            uint32_t actor;
            uint32_t a;
            uint32_t b;
        };
        constexpr int MaxTargets = 0x14;
        TargetRecord* targetList = nullptr;
        int32_t* targetFree = nullptr;
        using PickFn = uint32_t(__cdecl*)(void*);
        PickFn originalPick = nullptr;

        uint32_t __cdecl pick_detour(void* player)
        {
            if (!overrideView || !targetList || !targetFree)
                return originalPick(player);
            const int count = MaxTargets - *targetFree;
            if (count < 2 || count > MaxTargets)
                return originalPick(player);

            TargetRecord saved[MaxTargets];
            std::memcpy(saved, targetList, sizeof(TargetRecord) * count);

            const Vec3 james = read_vec3(Id::JamesPosX, 0);
            float key[MaxTargets];
            for (int i = 0; i < count; ++i)
            {
                key[i] = 10.0f;   // unreadable entries keep their place at the back
                const auto actor = reinterpret_cast<const uint8_t*>(saved[i].actor);
                if (!actor || !pattern::readable(actor + 0x1C, 12))
                    continue;
                float ex, ez;
                std::memcpy(&ex, actor + 0x1C, sizeof(float));
                std::memcpy(&ez, actor + 0x24, sizeof(float));
                key[i] = std::fabs(wrap_angle(std::atan2(ex - james.x, ez - james.z) - lastYaw));
            }
            // Stable insertion sort of the records by key
            TargetRecord sorted[MaxTargets];
            float sortedKey[MaxTargets];
            for (int i = 0; i < count; ++i)
            {
                int j = i;
                while (j > 0 && sortedKey[j - 1] > key[i])
                {
                    sorted[j] = sorted[j - 1];
                    sortedKey[j] = sortedKey[j - 1];
                    --j;
                }
                sorted[j] = saved[i];
                sortedKey[j] = key[i];
            }
            std::memcpy(targetList, sorted, sizeof(TargetRecord) * count);
            const uint32_t picked = originalPick(player);
            std::memcpy(targetList, saved, sizeof(TargetRecord) * count);
            return picked;
        }

        // The pick function reads the free-slot count with mov eax, [count]
        // as its first instruction and the list with mov edi, list at + 0x2B.
        void install_target_pick()
        {
            if (!sh2::has(Id::TargetSelect))
                return;
            const auto fn = reinterpret_cast<const uint8_t*>(sh2::get(Id::TargetSelect));
            if (!pattern::readable(fn, 0x30) || fn[0] != 0xA1 || fn[0x2B] != 0xBF)
            {
                logfile::line("Note: auto-aim pick does not look as expected, so it is left alone");
                return;
            }
            uint32_t freeAddr = 0, listAddr = 0;
            std::memcpy(&freeAddr, fn + 1, sizeof(freeAddr));
            std::memcpy(&listAddr, fn + 0x2C, sizeof(listAddr));
            if (!hook::create(const_cast<uint8_t*>(fn), &pick_detour, &originalPick))
            {
                logfile::line("Note: could not hook the auto-aim pick");
                return;
            }
            targetFree = reinterpret_cast<int32_t*>(freeAddr);
            targetList = reinterpret_cast<TargetRecord*>(listAddr);
            logfile::line("Auto-aim: first pick prefers the enemy nearest the camera's centre (list %08X)", listAddr);
        }

        void tick()
        {
            const float dt = seconds_since_last_tick();
            const InputFrame in = read_input(settings, active, dt);
            if (rawmouse::mode() != lastMouseMode)
            {
                lastMouseMode = rawmouse::mode();
                logfile::line("Raw mouse: %s", rawmouse::mode_name(lastMouseMode));
            }

            if (in.togglePressed)
            {
                modEnabled = !modEnabled;
                logfile::line("Toggle: OTS camera %s", modEnabled ? "on" : "off");
            }
            if (in.swapShoulderPressed)
            {
                shoulderSwapped = !shoulderSwapped;
                logfile::line("Shoulder swapped: %s", shoulderSwapped ? "yes" : "no");
            }

            const Reason reason = inactive_reason(in.focused);
            if (reason.text != lastReason)
            {
                if (reason.empty())
                {
                    const uint32_t room = read<uint32_t>(Id::RoomId);
                    logfile::line("OTS camera on (room 0x%02X %s)", room, room_name(room));
                }
                else
                    logfile::line("OTS camera off: %s", reason.text.c_str());
                lastReason = reason.text;
            }

            if (!reason.empty())
            {
                if (active)
                    restore_game_camera();
                force_2d_controls(false);
                active = false;
                haveLastJamesPos = false;
                steering = false;
                steerArmed = false;
                wasMoving = false;
                turningToCamera = false;
                overrideView = false;
                reorbitPending = reorbitPending || reason.reorbit;
                camera.idle();
                return;
            }

            const uint32_t room = read<uint32_t>(Id::RoomId);
            if (room != lastActiveRoom && logfile::debug())
            {
                const Vec3 p = read_vec3(Id::JamesPosX, 0);
                logfile::debug_line("Room 0x%02X %s, James at %.2f %.2f %.2f m, facing %.0f deg", room, room_name(room),
                    p.x / sh2::UnitsPerMetre, p.y / sh2::UnitsPerMetre, p.z / sh2::UnitsPerMetre,
                    read<float>(Id::JamesYaw) * 57.2958f);
            }
            if (reorbitPending || room != lastActiveRoom)
            {
                camera.reset();
                const bool behind = settings.glueToCamera && tank_controls();
                logfile::line("Camera starts %s%s", behind ? "behind James" : "from the game camera's view",
                    room != lastActiveRoom ? " (new room)" : "");
            }
            reorbitPending = false;
            lastActiveRoom = room;
            if (!healthLogged && sh2::has(Id::JamesHealth))
            {
                healthLogged = true;
                const float* health = sh2::ptr<float>(Id::JamesHealth);
                logfile::line("James health %.1f of %.1f (check: full health should match the second number)", health[0], health[1]);
            }

            Framing f;
            f.distance = settings.distance;
            f.height = settings.height;
            f.shoulder = settings.shoulder;
            f.aimDistance = settings.aimDistance;
            f.aimShoulder = settings.aimShoulder;
            f.smoothing = settings.smoothing;
            f.smoothingSpeed = settings.smoothingSpeed;
            f.collision = settings.collision;
            f.unitsPerMetre = sh2::UnitsPerMetre;
            f.headHeight = ShoulderHeightMetres;

            Subject s;
            s.position = read_vec3(Id::JamesPosX, 0);
            s.yaw = read<float>(Id::JamesYaw);
            s.aiming = is_aiming();
            // Glued, the orbit starts behind James so he does not spin to face
            // the game camera's angle after every door. Otherwise it starts
            // where the game camera was looking, so the hand-off does not jump.
            const bool startBehind = settings.glueToCamera && tank_controls();
            s.gameEye = read_vec3(Id::CameraPosY, -4);
            s.haveGameEye = sh2::has(Id::CameraPosY) && !startBehind;
            s.gameTarget = read_vec3(Id::CameraTarget, 0);
            s.haveGameTarget = sh2::has(Id::CameraTarget) && !startBehind;

            // Collision against level geometry through the game's own line
            // query. Collision = 0 (or no query found) lets the camera pass
            // through walls.
            SegmentFree freeFraction;
            if (settings.collision && (sh2::has(Id::LineQuery) || sh2::has(Id::SegmentQuery)))
                freeFraction = segment_free;

            const View v = camera.update(f, s, in.look, dt, !shoulderSwapped, freeFraction);
            apply(v);
            lastEye = v.eye;
            lastTarget = v.target;
            overrideView = true;
            lastYaw = v.yaw;
            steer_with_camera(s, in.look, v, dt);   // lets go of steering while aiming
            log_aim_change(s.aiming);
            // With a target locked the game turns James to it; leave that alone
            if (s.aiming && !target_locked() && (!settings.glueToCamera || settings.force2D))
                face_camera(v, dt);
            force_2d_controls(true);
            active = true;
        }

        uint32_t __cdecl frame_detour()
        {
            for (auto callback : frameCallbacks)
                callback();
            tick();
            if (photoView)
                photoView();
            return originalFrame();
        }

        // What the camera cannot run without. Logged by name when missing.
        bool ready(std::string& missing)
        {
            const Id required[] =
            {
                Id::RoomId, Id::CutsceneId, Id::EventIndex, Id::MenuEvent, Id::FullscreenImageEvent,
                Id::LoadingScreen, Id::TransitionState, Id::JamesPosX, Id::CameraPosY, Id::EnableInput,
                Id::SearchViewFlag, Id::FrameHook, Id::JamesYaw,
            };
            for (Id id : required)
            {
                if (!sh2::has(id))
                    missing += std::string(missing.empty() ? "" : ", ") + sh2::name(id);
            }
            if (!sh2::has(Id::ViewMatrix))
                missing += std::string(missing.empty() ? "" : ", ") + "ViewMatrix";
            if (!(sh2::UnitsPerMetre > 0.0f))
                missing += std::string(missing.empty() ? "" : ", ") + "UnitsPerMetre";
            return missing.empty();
        }

        void log_degraded()
        {
            if (!sh2::has(Id::LineQuery) && !sh2::has(Id::SegmentQuery))
                logfile::line("Note: no collision query found, so the camera can pass through walls");
            else if (!sh2::has(Id::LineQuery))
                logfile::line("Note: only the floor query was found, so the camera can pass through walls");
            else if (!settings.collision)
                logfile::line("Note: Collision = 0, so the camera can pass through walls");
            if (!sh2::has(Id::AimState))
                logfile::line("Note: aim state not found, so no aim framing and James does not turn to the camera");
            if (!targetList)
                logfile::line("Note: auto-aim keeps the game's nearest-enemy pick");
            if (!sh2::has(Id::CameraMode))
                logfile::line("Note: camera mode not found, so scripted camera moves are not detected");
            if (settings.force2D && sh2::has(Id::ControlType))
                logfile::line("Controls: 2D while the camera runs (Force2DControls = 1): standing still the camera orbits James, "
                              "walking he goes where it faces. The game's own option returns with the game camera");
            else
                logfile::line("Controls: %s", read<uint8_t>(Id::ControlType) == sh2::ControlRotational
                ? (settings.glueToCamera ? "3D, glued: James faces where the camera looks"
                                         : "3D, free orbit. Forward walks where the camera faces when TurnWithCamera = 1")
                : "2D. Movement is relative to this camera; the game holds that direction while you keep walking");
            logfile::line("World scale: %.0f units per metre", sh2::UnitsPerMetre);
            if (!can_hold_fov())
                logfile::line("Note: the FOV cannot be held, so the view zooms when the game camera would change angle");
            if (!sh2::has(Id::BoatFlag))
                logfile::line("Note: boat flag not found, so add 0x0E (the lake) to Exclude to keep the boat on the game camera");
            if (!sh2::has(Id::JamesHealth))
                logfile::line("Note: no health value found; death is caught by the input lock and game over event only");
        }
    }

    bool install(const Settings& s)
    {
        settings = s;
        modEnabled = s.enabled;
        excluded.set(s.excludedRooms);
        QueryPerformanceFrequency(&frequency);

        std::string missing;
        if (!ready(missing))
        {
            logfile::line("OTS camera stays off. Missing: %s", missing.c_str());
            logfile::line("The game runs stock. See Silent_Hill_2_EE/src/RE_NOTES.md for what each entry is.");
            return false;
        }

        // FrameHook is the start of the game's view build. An inline hook
        // runs the camera first, then the original.
        // 2D movement and camera-relative effects ask these getters where the
        // camera is. While the OTS camera drives the view they get ours.
        if (sh2::has(Id::CameraEyeGetter) && sh2::has(Id::CameraPointGetter))
        {
            const bool eyeOk = hook::create(reinterpret_cast<void*>(sh2::get(Id::CameraEyeGetter)), &eye_getter_detour, &originalEyeGetter);
            const bool pointOk = hook::create(reinterpret_cast<void*>(sh2::get(Id::CameraPointGetter)), &point_getter_detour, &originalPointGetter);
            if (!eyeOk || !pointOk)
                logfile::line("Note: could not hook the camera getters, so 2D movement stays relative to the game camera");
        }
        else
            logfile::line("Note: camera getters not found, so 2D movement stays relative to the game camera");

        install_target_pick();

        const auto target = reinterpret_cast<void*>(sh2::get(Id::FrameHook));
        if (!hook::create(target, &frame_detour, &originalFrame) || !hook::apply())
        {
            logfile::line("OTS camera stays off: could not hook FrameHook at %08X", static_cast<unsigned>(sh2::get(Id::FrameHook)));
            return false;
        }

        log_degraded();
        logfile::line("OTS camera installed (%s, %s shoulder)", modEnabled ? "on" : "off at start",
            s.shoulder < 0 ? "left" : "right");
        return true;
    }

    void shutdown()
    {
        restore_game_camera();
        force_2d_controls(false);
    }

    bool in_free_play()
    {
        if (read<uint8_t>(Id::EventIndex, 0xFF) != sh2::EventInGame || read<uint8_t>(Id::MenuEvent, 0xFF) != sh2::MenuInGame)
            return false;
        if (read<uint8_t>(Id::FullscreenImageEvent) == 2 || read<uint32_t>(Id::CutsceneId) != 0 || read<uint32_t>(Id::LoadingScreen) != 0)
            return false;
        const uint32_t fade = read<uint32_t>(Id::TransitionState);
        if (fade != sh2::FadeNone && fade != sh2::FadeFromBlack)
            return false;
        return !(sh2::has(Id::JamesHealth) && read<float>(Id::JamesHealth, 1.0f) <= 0.0f);
    }

    bool player_has_control()
    {
        return in_free_play() && read<int32_t>(Id::EnableInput) == sh2::InputEnabled &&
            read<uint8_t>(Id::SearchViewFlag) != sh2::SearchViewActive;
    }

    float free_fraction(const Vec3& from, const Vec3& to)
    {
        return segment_free(from, to);
    }

    void set_photo_view(void (*view)())
    {
        photoView = view;
    }

    void on_frame(void (*callback)())
    {
        frameCallbacks.push_back(callback);
    }
}
