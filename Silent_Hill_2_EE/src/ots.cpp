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
        // Metres from James's origin to his shoulders. Assumes the origin is at
        // his feet; confirm with the world-units measurement in RE_NOTES.md.
        constexpr float ShoulderHeightMetres = 1.45f;
        // Half the screen height in the game's projection units. SH3 uses 224
        // (a 448 projection distance is 53.13 degrees high) and SH2EE writes
        // 448 to SH2's FOV value, so SH2 is assumed to match. Only used when
        // FieldOfView is not 0.
        constexpr float ProjectionHalfHeight = 224.0f;

        Settings settings;
        RoomList excluded;
        OtsCamera camera;

        bool modEnabled = true;
        bool shoulderSwapped = false;
        bool active = false;
        bool fovWritten = false;
        float gameFov = 0.0f;
        std::string lastReason;
        rawmouse::Mode lastMouseMode = rawmouse::Mode::Off;
        LARGE_INTEGER frequency{}, lastTick{};

        // The hooked function takes no arguments; its return value is passed
        // through untouched because the camera function tail-jumps into it.
        using FrameFn = uint32_t(__cdecl*)();
        FrameFn originalFrame = nullptr;
        constexpr float ResetAfterSeconds = 0.25f;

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

        // Empty string: the OTS camera may drive the view this frame.
        // Anything else names why the game's own camera keeps it.
        std::string inactive_reason(bool focused)
        {
            char text[96];
            if (!modEnabled)
                return "turned off with the toggle key";
            if (!focused)
                return "game window not in front";
            if (read<uint8_t>(Id::EventIndex, 0xFF) != sh2::EventInGame)
            {
                std::snprintf(text, sizeof(text), "event %u (menu, map, inventory, memo, save, FMV or game over)",
                    static_cast<unsigned>(read<uint8_t>(Id::EventIndex, 0xFF)));
                return text;
            }
            if (read<uint8_t>(Id::MenuEvent, 0xFF) != sh2::MenuInGame)
                return "menu";
            if (read<uint8_t>(Id::FullscreenImageEvent) == 2)
                return "fullscreen image or prompt";
            if (const uint32_t cs = read<uint32_t>(Id::CutsceneId); cs != 0)
            {
                std::snprintf(text, sizeof(text), "cutscene 0x%02X", cs);
                return text;
            }
            if (read<uint32_t>(Id::LoadingScreen) != 0)
                return "loading";
            if (const int32_t mode = read<int32_t>(Id::CameraMode, sh2::CameraModeFollow);
                mode != sh2::CameraModeFollow)
            {
                std::snprintf(text, sizeof(text), "scripted camera (mode %d)", mode);
                return text;
            }
            if (const uint32_t fade = read<uint32_t>(Id::TransitionState);
                fade != sh2::FadeNone && fade != sh2::FadeFromBlack)
                return "fading out";
            if (read<int32_t>(Id::EnableInput) != sh2::InputEnabled)
                return "player has no control (pickup, scripted move or event)";
            if (read<uint8_t>(Id::SearchViewFlag) == sh2::SearchViewActive)
                return "game's search view";
            if (const uint32_t room = read<uint32_t>(Id::RoomId);
                sh2::has(Id::BoatFlag) && read<uint8_t>(Id::BoatFlag) == 1 && room == RoomTownLake)
                return "boat";
            if (const uint32_t room = read<uint32_t>(Id::RoomId); excluded.contains(room))
            {
                std::snprintf(text, sizeof(text), "room 0x%02X %s is on the exclusion list", room, room_name(room));
                return text;
            }
            if (sh2::has(Id::JamesHealth) && read<float>(Id::JamesHealth, 1.0f) <= 0.0f)
                return "James is dead";
            return {};
        }

        float fov_value(float degrees)
        {
            constexpr float Pi = 3.14159265f;
            return ProjectionHalfHeight / std::tan(degrees * Pi / 360.0f);
        }

        void restore_game_camera()
        {
            if (fovWritten && sh2::has(Id::CameraFov))
                *sh2::ptr<float>(Id::CameraFov) = gameFov;
            fovWritten = false;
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

            if (settings.fieldOfView > 0.0f && sh2::has(Id::CameraFov))
            {
                auto fov = sh2::ptr<float>(Id::CameraFov);
                if (!fovWritten)
                    gameFov = *fov;
                *fov = fov_value(settings.fieldOfView);
                fovWritten = true;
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

        void tick()
        {
            const float dt = seconds_since_last_tick();
            if (dt > ResetAfterSeconds)
                camera.reset();   // frames were skipped: menu, loading or a pause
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

            const std::string reason = inactive_reason(in.focused);
            if (reason != lastReason)
            {
                if (reason.empty())
                {
                    const uint32_t room = read<uint32_t>(Id::RoomId);
                    logfile::line("OTS camera on (room 0x%02X %s)", room, room_name(room));
                }
                else
                    logfile::line("OTS camera off: %s", reason.c_str());
                lastReason = reason;
            }

            if (!reason.empty())
            {
                if (active)
                    restore_game_camera();
                active = false;
                camera.idle();
                return;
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
            if (read<uint8_t>(Id::ControlType) != sh2::ControlRotational)
                logfile::line("Note: 2D controls are on. Whether 2D movement follows this camera is not confirmed yet. "
                              "If pushing up does not move James away from the camera, pick 3D controls");
            logfile::line("World scale: %.0f units per metre (provisional, see RE_NOTES.md)", sh2::UnitsPerMetre);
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
