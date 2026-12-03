// Checks the camera math on the build machine, no game needed.
// Build and run: g++ -std=c++20 -O2 -I common tests/camera_test.cpp common/camera.cpp -o camera_test && ./camera_test

#include <cmath>
#include <cstdio>

#include "camera.hpp"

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

    bool near(float a, float b, float eps = 1e-3f)
    {
        return std::fabs(a - b) <= eps;
    }

    float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    float length(const Vec3& a) { return std::sqrt(dot(a, a)); }

    Framing framing()
    {
        Framing f{};
        f.distance = 1.6f;
        f.height = 0.25f;
        f.shoulder = 0.45f;
        f.aimDistance = 0.9f;
        f.aimShoulder = 0.55f;
        f.smoothing = true;
        f.smoothingSpeed = 12.0f;
        f.collision = true;
        f.unitsPerMetre = 1000.0f;   // any scale works for these checks
        f.headHeight = 1.45f;
        return f;
    }
}

int main()
{
    const float pi = 3.14159265f;

    check(near(wrap_angle(3.5f * pi), -0.5f * pi), "wrap_angle folds into -pi..pi");
    check(near(wrap_angle(-3.5f * pi), 0.5f * pi), "wrap_angle negative side");
    check(wrap_angle(NAN) == 0.0f, "wrap_angle survives NaN");

    Vec3 r, u, f;
    basis(0.7f, 0.3f, r, u, f);
    check(near(length(r), 1) && near(length(u), 1) && near(length(f), 1), "basis vectors are unit length");
    check(near(dot(r, u), 0) && near(dot(r, f), 0) && near(dot(u, f), 0), "basis vectors are orthogonal");
    basis(0.0f, 0.0f, r, u, f);
    check(near(f.z, 1) && near(u.y, -1) && near(r.x, 1), "yaw 0 looks along +Z, up is -Y");

    // A fresh camera starts looking the way the game camera looked at James
    OtsCamera cam;
    Subject s;
    s.position = { 0, 0, 0 };
    s.yaw = 1.0f;
    s.gameEye = { 0, -1500, -3000 };   // behind James on -Z, looking along +Z
    s.haveGameEye = true;
    Look none;
    View v = cam.update(framing(), s, none, 1.0f / 60, true, nullptr);
    check(near(v.yaw, 0.0f), "first frame takes the game camera's yaw, no snap");
    check(v.eye.z < 0 && v.eye.x > 0, "camera sits behind and to the right");
    check(v.eye.y < 0, "camera sits above James (Y down)");

    // Shoulder swap mirrors the side offset
    OtsCamera left;
    View lv = left.update(framing(), s, none, 1.0f / 60, false, nullptr);
    check(near(lv.eye.x, -v.eye.x, 0.5f), "swapped shoulder mirrors to the left");

    // The view matrix maps the eye to the origin and the target onto +Z
    auto transform = [](const float* m, const Vec3& p) {
        return Vec3{ p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12],
                     p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13],
                     p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14] };
    };
    Vec3 e = transform(v.view, v.eye);
    check(near(e.x, 0, 0.05f) && near(e.y, 0, 0.05f) && near(e.z, 0, 0.05f), "view matrix puts the eye at the origin");
    Vec3 t = transform(v.view, v.target);
    check(t.z > 0 && near(t.x, 0, 0.05f) && near(t.y, 0, 0.05f), "view matrix puts the target straight ahead");

    // Pitch is clamped
    Look up;
    up.pitch = 10.0f;
    View pv = cam.update(framing(), s, up, 1.0f / 60, true, nullptr);
    check(pv.pitch <= 1.0f + 1e-4f, "pitch clamps looking up");

    // Collision pulls the camera in at once, and backs out smoothly
    OtsCamera walled;
    auto wall = [](const Vec3&, const Vec3&) { return 0.25f; };
    View w = walled.update(framing(), s, none, 1.0f / 60, true, wall);
    View open = OtsCamera().update(framing(), s, none, 1.0f / 60, true, nullptr);
    const Vec3 pivotOffset{ w.eye.x - open.eye.x, w.eye.y - open.eye.y, w.eye.z - open.eye.z };
    check(length(pivotOffset) > 100.0f, "a wall pulls the camera in");
    auto clear = [](const Vec3&, const Vec3&) { return 1.0f; };
    View back = walled.update(framing(), s, none, 1.0f / 60, true, clear);
    check(length(Vec3{ back.eye.x - open.eye.x, back.eye.y - open.eye.y, back.eye.z - open.eye.z }) > 10.0f,
        "after the wall it backs out gradually, not in one frame");

    // A query that reports "unavailable" falls back to no collision
    auto gone = [](const Vec3&, const Vec3&) { return -1.0f; };
    View fallback = OtsCamera().update(framing(), s, none, 1.0f / 60, true, gone);
    check(near(fallback.eye.z, open.eye.z, 1.0f), "unavailable query behaves like no collision");

    // Recentre swings back behind James over a quarter second
    OtsCamera rc;
    rc.update(framing(), s, none, 1.0f / 60, true, nullptr);
    Look click;
    click.recentre = true;
    rc.update(framing(), s, click, 1.0f / 60, true, nullptr);
    View last{};
    for (int i = 0; i < 30; ++i)
        last = rc.update(framing(), s, none, 1.0f / 60, true, nullptr);
    check(near(last.yaw, s.yaw, 0.01f), "recentre ends behind James");

    // Aiming eases in to aim distance
    OtsCamera aim;
    Subject sa = s;
    View before = aim.update(framing(), sa, none, 1.0f / 60, true, nullptr);
    sa.aiming = true;
    View during{};
    for (int i = 0; i < 120; ++i)
        during = aim.update(framing(), sa, none, 1.0f / 60, true, nullptr);
    check(length(Vec3{ during.eye.x - before.eye.x, during.eye.y - before.eye.y, during.eye.z - before.eye.z }) > 300.0f,
        "readying a weapon pulls the camera in");

    // Idle keeps the orbit (menus, alt-tab); reset starts from the game camera
    const float before_idle = during.yaw;
    for (int i = 0; i < 400; ++i)
        aim.idle();
    s.gameEye = { -3000, -1500, 0 };   // game camera now looks along +X
    View kept = aim.update(framing(), sa, none, 1.0f / 60, true, nullptr);
    check(near(kept.yaw, before_idle, 0.01f), "a long idle keeps the orbit");
    aim.reset();
    View again = aim.update(framing(), s, none, 1.0f / 60, true, nullptr);
    check(near(again.yaw, pi / 2, 0.01f), "after reset it starts from the game camera again");

    // With the game camera's target known, the start yaw is where it looks,
    // not where James stands
    OtsCamera looking;
    Subject st = s;
    st.gameEye = { 0, -1500, -3000 };
    st.gameTarget = { 3000, -1500, -3000 };   // looking along +X, James off to the side
    st.haveGameTarget = true;
    View lk = looking.update(framing(), st, none, 1.0f / 60, true, nullptr);
    check(near(lk.yaw, pi / 2, 0.01f), "start yaw follows the game camera's target");
    looking.reset();
    st.haveGameTarget = false;
    View rs = looking.update(framing(), st, none, 1.0f / 60, true, nullptr);
    check(near(rs.yaw, 0.0f, 0.01f), "reset re-reads the game camera");

    // dt spikes are clamped
    View spike = OtsCamera().update(framing(), s, none, 5.0f, true, nullptr);
    check(std::isfinite(spike.eye.x) && std::isfinite(spike.view[12]), "huge dt stays finite");

    // Absolute look (sh3_linux): the orbit is whatever the other camera says,
    // every frame, with no snap from the game camera and no recentre
    OtsCamera owned;
    Look given;
    given.absolute = true;
    given.yaw = 1.2f;
    given.pitch = -0.3f;
    given.recentre = true;
    View ab = owned.update(framing(), st, given, 1.0f / 60, true, nullptr);
    check(near(ab.yaw, 1.2f) && near(ab.pitch, -0.3f), "absolute look sets the orbit as given");
    given.yaw = -2.0f;
    given.pitch = 5.0f;
    View ab2 = owned.update(framing(), st, given, 1.0f / 60, true, nullptr);
    check(near(ab2.yaw, -2.0f) && ab2.pitch <= 1.0f + 1e-4f, "absolute look follows at once and still clamps pitch");

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
