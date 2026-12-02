// Checks sh3_linux's glue and frame pacing decisions, no game needed.
// Build and run from the repo root:
// g++ -std=c++20 -O2 -I common -I Silent_Hill_3/src Silent_Hill_3/tests/logic_test.cpp Silent_Hill_3/src/logic.cpp common/camera.cpp -o sh3_logic_test && ./sh3_logic_test

#include <cmath>
#include <cstdio>

#include "logic.hpp"

using namespace sh3;

namespace
{
    int failures = 0;

    void check(bool ok, const char* what)
    {
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok)
            ++failures;
    }

    constexpr float Dt = 1.0f / 60.0f;

    // Runs n frames; the camera turns by cameraStep per frame. The game keeps
    // whatever heading glue writes unless gameHeading says otherwise.
    struct Sim
    {
        Glue glue;
        GlueInput in;
        int writes = 0;

        void frames(int n, float cameraStep = 0.0f)
        {
            for (int i = 0; i < n; ++i)
            {
                in.cameraYaw = ots::wrap_angle(in.cameraYaw + cameraStep);
                in.dt = Dt;
                float h = in.heading;
                if (glue.update(in, h))
                {
                    in.heading = h;
                    ++writes;
                }
            }
        }
    };
}

int main()
{
    // Standing still, the camera swings round: she follows and ends facing it
    {
        Sim s;
        s.frames(30);
        check(s.writes == 0, "no turn while nothing changes");
        s.frames(30, 0.05f);    // 1.5 rad over half a second
        s.frames(60);
        check(std::fabs(ots::wrap_angle(s.in.cameraYaw - s.in.heading)) < 0.011f, "standing: she ends facing the camera");
        const int done = s.writes;
        s.frames(60);
        check(s.writes == done, "once aligned, glue stops writing");
    }

    // Walking: never touches the heading
    {
        Sim s;
        s.frames(20);
        int before = s.writes;
        for (int i = 0; i < 60; ++i)
        {
            s.in.position.z += 2.0f * 500.0f * Dt;   // 2 m/s
            s.frames(1, 0.03f);
        }
        check(s.writes == before, "moving: glue leaves her heading to the game");
    }

    // Left stick pushed while standing (walking into a wall): hands off
    {
        Sim s;
        s.frames(20);
        s.in.stick = 0.8f;
        int before = s.writes;
        s.frames(60, 0.03f);
        check(s.writes == before, "stick held: glue stays off even against a wall");
    }

    // Aiming: FusionFix and the game own facing
    {
        Sim s;
        s.frames(20);
        s.in.aiming = true;
        int before = s.writes;
        s.frames(60, 0.03f);
        check(s.writes == before, "aiming: no glue");
    }

    // The game turns her itself (keyboard steering): glue backs off
    {
        Sim s;
        s.frames(20);
        int before = s.writes;
        for (int i = 0; i < 10; ++i)
        {
            s.in.heading = ots::wrap_angle(s.in.heading + 0.05f);   // the game's turn
            s.frames(1);
        }
        check(s.writes == before, "game turning her: glue holds off");
    }

    // The game undoing every glue step while she stands still counts as a
    // fight, and glue then waits longer instead of twitching
    {
        Sim s;
        s.frames(20);
        const float fixed = s.in.heading;
        int writes = 0;
        for (int i = 0; i < 600; ++i)
        {
            s.in.cameraYaw = ots::wrap_angle(s.in.cameraYaw + 0.01f);
            s.in.dt = Dt;
            float h = s.in.heading;
            if (s.glue.update(s.in, h))
                ++writes;
            s.in.heading = fixed;     // the game puts it back every frame
        }
        check(s.glue.fights() >= 4, "a game that undoes glue is counted");
        check(writes < 120, "and glue backs off instead of writing every frame");
    }

    // Frame pacing and the mirror room
    check(effective_limit(60, true, false) == 60, "60 FPS outside the mirror room stays 60");
    check(effective_limit(60, true, true) == 30, "the mirror room holds 30");
    check(effective_limit(144, true, true) == 30 && effective_limit(0, true, true) == 30 && effective_limit(-1, true, true) == 30,
        "and holds 30 from any faster limit");
    check(effective_limit(60, false, true) == 60, "unless MirrorRoomCap is off");
    check(native_pacing(60, false) && native_pacing(30, false) && !native_pacing(144, false), "60 and 30 pace natively, 144 does not");
    check(native_pacing(144, true), "cutscenes always pace natively");
    check(frame_ticks(1, 60, true) == 1, "60 waits one tick");
    check(frame_ticks(1, 30, true) == 2, "30 waits two ticks");
    check(frame_ticks(3, 30, true) == 3, "a longer wait the game asked for is kept");
    check(frame_ticks(1, 144, false) == 0, "other limits skip the native wait");
    check(present_limit(60, true) == 0.0, "60: no Present limiter");
    check(present_limit(30, true) == 30.0, "30: the Present limiter backs up the native wait");
    check(present_limit(144, false) == 144.0 && present_limit(-1, false) == -1.0 && present_limit(0, false) == 0.0,
        "other limits pace at Present");
    check(present_limit(144, true) == 0.0, "but not during a cutscene");

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
