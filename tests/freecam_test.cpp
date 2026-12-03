// Checks the photo mode's free camera on Linux, no game needed.
// g++ -std=c++20 -O2 -I common tests/freecam_test.cpp common/freecam.cpp common/camera.cpp -o freecam_test && ./freecam_test

#include <cmath>
#include <cstdio>

#include "freecam.hpp"

using namespace ots;

namespace
{
    int failures = 0;
    void check(bool ok, const char* what)
    {
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok)
            ++failures;
    }
    bool near(float a, float b, float eps = 0.01f) { return std::fabs(a - b) < eps; }
}

int main()
{
    const Vec3 anchor{ 0, 0, 0 };
    FreeLimits limits;
    limits.speed = 2.0f;
    limits.unitsPerMetre = 500.0f;
    limits.leash = 0.0f;
    limits.collision = false;

    {
        FreeCam cam;
        cam.start({ 0, -500, 0 }, 0.0f, 0.0f);
        FreeInput in;
        in.forward = 1.0f;
        cam.update(in, limits, 1.0f, anchor, nullptr);
        check(near(cam.eye().z, 1000.0f) && near(cam.eye().x, 0.0f), "forward at yaw 0 moves along +Z, 2 m in 1 s");
        const float* w = cam.world();
        check(near(w[8], 0.0f) && near(w[10], 1.0f) && near(w[14], 1000.0f), "world matrix: forward row and eye row");
        check(near(w[4], 0.0f) && near(w[5], 1.0f), "down row points +Y (down)");
    }
    {
        FreeCam cam;
        cam.start({ 0, 0, 0 }, 0.0f, 0.0f);
        FreeInput in;
        in.up = 1.0f;
        cam.update(in, limits, 0.5f, anchor, nullptr);
        check(near(cam.eye().y, -500.0f), "up moves along -Y");
    }
    {
        FreeCam cam;
        cam.start({ 0, 0, 0 }, 0.0f, 0.0f);
        FreeInput in;
        in.pitch = 10.0f;
        cam.update(in, limits, 0.016f, anchor, nullptr);
        check(cam.pitch() < 1.54f, "pitch stops short of straight up");
        in.pitch = 0.0f;
        in.roll = 5.0f;
        cam.update(in, limits, 0.016f, anchor, nullptr);
        check(cam.roll() < 0.8f, "roll stops at 45 degrees");
    }
    {
        FreeCam cam;
        cam.start({ 0, 0, 0 }, 0.0f, 0.0f);
        FreeLimits leashed = limits;
        leashed.leash = 1.0f;
        FreeInput in;
        in.forward = 1.0f;
        cam.update(in, leashed, 5.0f, anchor, nullptr);
        check(near(cam.eye().z, 500.0f), "the leash holds the camera 1 m from the anchor");
    }
    {
        FreeCam cam;
        cam.start({ 0, 0, 0 }, 0.0f, 0.0f);
        FreeLimits walls = limits;
        walls.collision = true;
        FreeInput in;
        in.forward = 1.0f;
        auto wall = [](const Vec3&, const Vec3&) { return 0.5f; };
        cam.update(in, walls, 1.0f, anchor, wall);
        check(near(cam.eye().z, 400.0f), "a wall halfway stops the camera a little short of it");
        walls.collision = false;
        cam.update(in, walls, 1.0f, anchor, wall);
        check(near(cam.eye().z, 1400.0f), "with collision off it flies through");
    }
    {
        FreeCam cam;
        cam.start({ 0, 0, 0 }, 0.0f, 0.0f);
        cam.set_roll(0.5f);
        const float* w = cam.world();
        const float rightLen = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        const float dotRightDown = w[0] * w[4] + w[1] * w[5] + w[2] * w[6];
        check(near(rightLen, 1.0f) && near(dotRightDown, 0.0f), "roll keeps the basis unit length and square");
    }

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
