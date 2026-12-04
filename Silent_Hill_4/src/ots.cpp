#include "ots.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "camera.hpp"
#include "hook.hpp"
#include "input.hpp"
#include "log.hpp"

namespace sh4
{
    namespace
    {
        using ots::Framing;
        using ots::Look;
        using ots::Subject;
        using ots::Vec3;
        using ots::View;

        constexpr float UnitsPerMetre = 200.0f;
        constexpr float ShoulderHeightMetres = 1.55f;   // from Henry's feet to the camera's pivot
        constexpr float StickRadiansPerSecond = 2.35f;
        constexpr float StickPitchShare = 0.75f;
        constexpr float MouseRadiansPerCount = 0.0028f;
        constexpr float Pi = 3.14159265f;

        Settings settings;
        Game game;
        ots::OtsCamera camera;
        bool enabled = true;
        bool suspended = false;
        bool rightShoulder = true;
        bool active = false;
        float yaw = 0.0f;
        float lastEye[4] = {}, lastTarget[4] = {};
        bool toggleWas = false, swapWas = false;
        LARGE_INTEGER previous{};

        template<class T>
        T& at(uint8_t* base, int offset)
        {
            return *reinterpret_cast<T*>(base + offset);
        }

        bool in_front()
        {
            HWND front = GetForegroundWindow();
            DWORD pid = 0;
            if (front)
                GetWindowThreadProcessId(front, &pid);
            return pid == GetCurrentProcessId();
        }

        bool edge(int vk, bool& was)
        {
            const bool down = in_front() && (GetAsyncKeyState(vk) & 0x8000) != 0;
            const bool hit = down && !was;
            was = down;
            return hit;
        }

        int status()
        {
            return at<int32_t>(game.playerStatus, 0xC4);
        }

        bool aiming()
        {
            const int s = status();
            return s == 3 || s == 4 || s == 5 || game.moveIntent[0x50 / 4] != 0.0f;
        }

        // Free play in third person: no event, scripted scene or camera, menu,
        // locked controls, auto walk or game over
        bool can_run()
        {
            if (!enabled || suspended || !*game.thirdPerson || !*game.character)
                return false;
            if (*game.gameMode != 0 || (*game.sceneFlags & 1) || *game.sceneFlag2 || *game.controlLocked ||
                *game.scriptedCamera || *game.autoWalk || *game.cameraOverride || *game.gameOver)
                return false;
            const int s = status();
            return s >= 0 && s < 6;
        }

        // For the debug log: the first thing that keeps the camera off
        const char* why_not()
        {
            if (!enabled) return "turned off with the toggle key";
            if (suspended) return "photo mode";
            if (!*game.thirdPerson) return "first person";
            if (!*game.character) return "no character";
            if (*game.gameMode != 0) return "event or overlay";
            if ((*game.sceneFlags & 1) || *game.sceneFlag2) return "scripted scene";
            if (*game.controlLocked) return "controls locked";
            if (*game.scriptedCamera || *game.cameraOverride) return "scripted camera";
            if (*game.autoWalk) return "auto walk";
            if (*game.gameOver) return "game over";
            return "player status";
        }

        // Seconds since the camera last drove the view; gap gets the unclamped time
        float seconds(float& gap)
        {
            static LARGE_INTEGER frequency{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            gap = previous.QuadPart ? float(double(now.QuadPart - previous.QuadPart) / double(frequency.QuadPart)) : 1e9f;
            previous = now;
            return std::clamp(gap, 1.0f / 240.0f, 1.0f / 20.0f);
        }

        void stop()
        {
            if (active)
            {
                // The game's follow camera starts from where ours was
                game.setEye(lastEye, 0);
                game.setTarget(lastTarget, 0);
            }
            active = false;
            input::camera_owns_look(false);
        }

        void update()
        {
            if (edge(settings.toggleKey, toggleWas))
            {
                enabled = !enabled;
                logfile::line("Camera: %s (toggle key)", enabled ? "on" : "off, the game's camera");
            }
            if (edge(settings.swapShoulderKey, swapWas))
                rightShoulder = !rightShoulder;

            if (!can_run())
            {
                if (active)
                    logfile::debug_line("Camera: the game's camera (%s)", why_not());
                stop();
                return;
            }
            float gap = 0.0f;
            const float dt = seconds(gap);
            const float* m = game.cameraMatrix;     // the game's view this frame, before ours replaces it

            Subject s;
            const float* position = reinterpret_cast<const float*>(game.playerStatus);
            s.position = { position[0], position[1], position[2] };
            s.yaw = at<float>(game.playerStatus, 0x84);
            s.aiming = aiming();
            s.gameEye = { m[12], m[13], m[14] };
            s.haveGameEye = true;
            s.gameTarget = { m[12] + m[8] * UnitsPerMetre, m[13] + m[9] * UnitsPerMetre, m[14] + m[10] * UnitsPerMetre };
            s.haveGameTarget = true;

            // After cutscenes, menus, loading or first person: start where the game's camera looked
            if (!active || gap > 0.5f)
                camera.reset();

            input::camera_owns_look(true);
            const auto& pad = input::pad();
            const auto [mx, my] = input::take_look_mouse();
            Look look;
            const float sx = pad.rx * std::fabs(pad.rx), sy = pad.ry * std::fabs(pad.ry);
            const float stick = StickRadiansPerSecond * settings.stickSensitivity * dt;
            const float mouse = MouseRadiansPerCount * settings.mouseSensitivity;
            float turn = sx * stick + float(mx) * mouse;
            float tilt = sy * stick * StickPitchShare - float(my) * mouse;    // pitch is positive looking up
            if (settings.invertX)
                turn = -turn;
            if (settings.invertY)
                tilt = -tilt;
            look.yaw = turn;
            look.pitch = tilt;
            look.recentre = pad.recentre;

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

            const View v = camera.update(f, s, look, dt, rightShoulder, [](const Vec3& a, const Vec3& b)
            {
                const float from[3] = { a.x, a.y, a.z }, to[3] = { b.x, b.y, b.z };
                return free_fraction(game, from, to);
            });
            yaw = v.yaw;
            std::memcpy(game.cameraMatrix, v.world, sizeof(v.world));
            if (settings.fieldOfView > 0.0f)
            {
                // The game keeps the horizontal angle of its 4:3 frame
                const float vertical = settings.fieldOfView * Pi / 180.0f;
                *game.cameraFov = 2.0f * std::atan(std::tan(vertical * 0.5f) / 0.78125f);
            }
            // The renderer took the camera before this task ran: hand it this frame's view now
            game.applyCamera();

            lastEye[0] = v.eye.x, lastEye[1] = v.eye.y, lastEye[2] = v.eye.z, lastEye[3] = 1.0f;
            lastTarget[0] = v.eye.x + v.forward.x * 3.0f * UnitsPerMetre;
            lastTarget[1] = v.eye.y + v.forward.y * 3.0f * UnitsPerMetre;
            lastTarget[2] = v.eye.z + v.forward.z * 3.0f * UnitsPerMetre;
            lastTarget[3] = 1.0f;

            // Henry moves relative to this camera from this frame on
            *game.moveBasisLength = 1.0f;
            *game.moveBasisYaw = v.yaw;

            static bool announced = false;
            if (!announced)
            {
                announced = true;
                logfile::line("Camera: driving the view (%s shoulder).%s", rightShoulder ? "right" : "left",
                    logfile::debug() ? "" : " Further hand-offs are not logged");
            }
            else if (!active)
                logfile::debug_line("Camera: driving the view, Henry at %.2f %.2f %.2f m", s.position.x / UnitsPerMetre,
                    s.position.y / UnitsPerMetre, s.position.z / UnitsPerMetre);
            active = true;
        }

        int(__cdecl* realOutdoorTask)() = nullptr;

        int __cdecl outdoor_task()
        {
            const int result = realOutdoorTask();
            update();
            return result;
        }

        // Readying a weapon with no enemy locked on and the stick at rest: Henry turns to where the camera looks
        float*(__cdecl* realMoveIntent)() = nullptr;

        float* __cdecl move_intent()
        {
            float* result = realMoveIntent();
            if (active && settings.aimWhereLooking && *game.character)
            {
                const bool ready = game.moveIntent[0x50 / 4] != 0.0f;
                const bool target = at<int32_t>(*game.character, 0x23C) != 0;
                const auto& pad = input::pad();
                if (ready && !target && pad.lx == 0.0f && pad.ly == 0.0f)
                    game.moveIntent[0x08 / 4] = yaw;
            }
            return result;
        }
    }

    void suspend_camera(bool suspend)
    {
        if (suspend && active)
        {
            active = false;     // no hand-off: photo mode puts the game's view back itself
            input::camera_owns_look(false);
        }
        suspended = suspend;
    }

    void install_camera(const Settings& s, const Game& g)
    {
        settings = s;
        game = g;
        enabled = s.camera;
        rightShoulder = s.shoulder >= 0.0f;
        settings.shoulder = std::fabs(s.shoulder);
        settings.aimShoulder = std::fabs(s.aimShoulder);

        const bool found = g.playerStatus && g.moveIntent && g.character && g.gameMode && g.sceneFlags && g.sceneFlag2 &&
            g.controlLocked && g.thirdPerson && g.scriptedCamera && g.autoWalk && g.cameraOverride && g.gameOver &&
            g.cameraMatrix && g.cameraFov && g.applyCamera && g.cameraTasks && g.moveBasisLength && g.moveBasisYaw &&
            g.setEye && g.setTarget && g.inputFrame;
        if (!found)
        {
            logfile::line("Camera: NOT AVAILABLE, some of the game's camera code was not found (see the lookups above)");
            return;
        }

        // The outdoor camera task is called through a table: its entry is replaced
        realOutdoorTask = reinterpret_cast<int(__cdecl*)()>(g.cameraTasks[1]);
        void* ours = reinterpret_cast<void*>(&outdoor_task);
        if (!hook::write(&g.cameraTasks[1], &ours, sizeof(ours)))
        {
            logfile::line("Camera: FAILED to take over the outdoor camera task");
            return;
        }
        if (g.moveIntentFunction && !hook::create(g.moveIntentFunction, &move_intent, &realMoveIntent))
            logfile::line("Camera: aiming where the camera looks NOT HOOKED");
        logfile::line("Camera: over the shoulder %s at start, %.1f m behind Henry; F2-style toggle key 0x%X, shoulder swap 0x%X",
            enabled ? "on" : "off", s.distance, s.toggleKey, s.swapShoulderKey);
    }
}
