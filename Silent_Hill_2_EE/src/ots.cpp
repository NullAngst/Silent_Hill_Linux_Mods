#include "ots.hpp"

#include <cmath>
#include <cstring>
#include <string>

#include "addresses.hpp"
#include "camera.hpp"
#include "hook.hpp"
#include "input.hpp"
#include "log.hpp"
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
            const bool tankControls = read<uint8_t>(Id::ControlType) == sh2::ControlRotational;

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
            if (reorbitPending || room != lastActiveRoom)
            {
                camera.reset();
                logfile::line("Camera starts from the game camera's view%s", room != lastActiveRoom ? " (new room)" : "");
            }
            reorbitPending = false;
            lastActiveRoom = room;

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
            s.aiming = read<uint8_t>(Id::AimState) != 0;
            s.gameEye = read_vec3(Id::CameraPosY, -4);
            s.haveGameEye = sh2::has(Id::CameraPosY);
            s.gameTarget = read_vec3(Id::CameraTarget, 0);
            s.haveGameTarget = sh2::has(Id::CameraTarget);

            // No collision query found yet: the camera keeps its distance and
            // can clip into walls. Collision = 0 behaves the same.
            SegmentFree freeFraction;

            const View v = camera.update(f, s, in.look, dt, !shoulderSwapped, freeFraction);
            apply(v);
            lastEye = v.eye;
            lastTarget = v.target;
            overrideView = true;
            steer_with_camera(s, in.look, v, dt);   // lets go of steering while aiming
            if (s.aiming)
                face_camera(v, dt);
            active = true;
        }

        uint32_t __cdecl frame_detour()
        {
            tick();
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
            if (!sh2::has(Id::SegmentQuery))
                logfile::line("Note: no collision query yet, so the camera can pass through walls");
            if (!sh2::has(Id::AimState))
                logfile::line("Note: aim state not found yet, so no aim framing and James does not turn to the camera");
            if (!sh2::has(Id::TargetSelect))
                logfile::line("Note: auto-aim keeps the game's nearest-enemy pick");
            if (!sh2::has(Id::CameraMode))
                logfile::line("Note: camera mode not found, so scripted camera moves are not detected");
            logfile::line("Controls: %s", read<uint8_t>(Id::ControlType) == sh2::ControlRotational
                ? "3D. Forward walks where the camera faces when TurnWithCamera = 1"
                : "2D. Movement is relative to this camera; the game holds that direction while you keep walking");
            logfile::line("World scale: %.0f units per metre", sh2::UnitsPerMetre);
            if (!can_hold_fov())
                logfile::line("Note: the FOV cannot be held, so the view zooms when the game camera would change angle");
            if (!sh2::has(Id::BoatFlag))
                logfile::line("Note: boat flag not found, so add 0x0E (the lake) to Exclude to keep the boat on the game camera");
            if (!sh2::has(Id::JamesHealth))
                logfile::line("Note: no health value yet; death is caught by the input lock and game over event only");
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
    }
}
