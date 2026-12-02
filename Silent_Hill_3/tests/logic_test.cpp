// Checks sh3_linux's glue and mirror room decisions, no game needed.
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

    // Mirror room
    {
        MirrorCap m;
        check(m.update(false, 60) == MirrorCap::Action::None, "outside the room nothing happens");
        check(m.update(true, 60) == MirrorCap::Action::Cap && m.saved() == 60, "entering at 60 caps and saves 60");
        check(m.update(true, 30) == MirrorCap::Action::None, "staying in the room keeps the cap");
        check(m.update(false, 30) == MirrorCap::Action::Restore && m.saved() == 60, "leaving restores 60");
        check(m.update(false, 60) == MirrorCap::Action::None, "and then stays quiet");

        check(m.update(true, 0) == MirrorCap::Action::Cap && m.saved() == 0, "unlimited (0) is capped too");
        m.update(false, 30);
        check(m.update(true, -1) == MirrorCap::Action::Cap, "monitor rate (-1) is capped too");
        m.update(false, 30);
        check(m.update(true, 30) == MirrorCap::Action::None, "already 30: nothing to do");
        m.update(false, 30);
        check(m.update(true, 24) == MirrorCap::Action::None, "below 30: left alone");
        m.update(false, 24);

        MirrorCap u;
        u.update(true, 120);
        check(u.update(true, 45) == MirrorCap::Action::None, "changed by hand in the room: accepted");
        check(u.update(true, 45) == MirrorCap::Action::None, "and not capped again while still inside");
        check(u.update(false, 45) == MirrorCap::Action::None, "and not 'restored' on leaving");

        check(MirrorCap::recover(true, 60, 30), "crash in the room: 30 goes back to 60 at the next start");
        check(!MirrorCap::recover(true, 60, 45), "unless the player changed it since");
        check(!MirrorCap::recover(false, 60, 30), "no state, no change");
    }

    int v = 0;
    check(parse_int(" 60", v) && v == 60, "parse_int reads a number");
    check(parse_int("-1", v) && v == -1, "parse_int reads -1");
    check(!parse_int("on", v), "parse_int refuses text");

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
