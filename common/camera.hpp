// The over-the-shoulder camera itself: orbit, framing, smoothing and
// collision. No game memory and no Windows calls in here, so it builds and
// runs on its own (tests/camera_test.cpp does that on Linux).
//
// Design follows ThirteenAG's SH3 modern camera (WidescreenFixesPack,
// source/SilentHill3.FusionFix/Camera.ixx, GPL-3.0), with its numbers taken
// from each plugin's INI. sh2_ots drives the orbit itself; sh3_linux hands in
// FusionFix's orbit each frame (Look::absolute) and only reframes it.
//
// World convention, the same in SH2 and SH3 (see Silent_Hill_2_EE/src/RE_NOTES.md):
// Y points down, yaw 0 looks along +Z, yaw grows towards +X, pitch is positive
// looking up, all in radians. Both games' camera matrices are row-major with
// rows right, down, forward and eye, which is exactly View::world.
#pragma once

#include <functional>

namespace ots
{
    struct Vec3
    {
        float x = 0, y = 0, z = 0;
    };

    struct Framing
    {
        // All in metres; converted with unitsPerMetre inside update()
        float distance, height, shoulder;
        float aimDistance, aimShoulder;
        bool smoothing;
        float smoothingSpeed;
        bool collision;
        float unitsPerMetre;
        float headHeight;   // metres from the character's origin to the pivot, before Height is added
    };

    struct Look
    {
        float yaw = 0;        // radians to add this frame
        float pitch = 0;      // radians to add this frame (positive looks up)
        bool recentre = false;
        // true: yaw and pitch are the orbit itself, set as given, and
        // recentre is ignored. For when another camera owns the orbit.
        bool absolute = false;
    };

    struct Subject
    {
        Vec3 position;            // the character's origin (the feet)
        float yaw = 0;            // the character's heading
        bool aiming = false;
        Vec3 gameEye;             // where the game's own camera is
        bool haveGameEye = false;
        Vec3 gameTarget;          // what the game's own camera looks at
        bool haveGameTarget = false;
    };

    struct View
    {
        Vec3 eye, target, right, up, forward;
        float yaw = 0, pitch = 0;
        float world[16] = {};     // camera to world, row-major, translation in the last row
        float view[16] = {};      // world to camera (the inverse), row-major
    };

    // Fraction of the segment from -> to that is free of level geometry, 0..1.
    // Return a negative number when no query is available.
    using SegmentFree = std::function<float(const Vec3& from, const Vec3& to)>;

    class OtsCamera
    {
    public:
        // Call every frame the camera is not driving the view. The orbit is
        // kept, so coming back from a menu or alt-tab looks the same way.
        void idle();

        // Forget the orbit, so the next update starts where the game camera
        // was looking. For room changes, cutscenes and scripted camera moves.
        void reset();

        // Call every frame the camera drives the view. dt in seconds.
        View update(const Framing& f, const Subject& s, const Look& look, float dt, bool rightShoulder,
            const SegmentFree& freeFraction);

        bool everActive() const { return haveOrbit_; }

    private:
        bool haveOrbit_ = false;
        float yaw_ = 0, pitch_ = 0;
        float distance_ = 0, shoulder_ = 0, height_ = 0;
        float collision_ = 0;
        float recentre_ = 0;
    };

    // Helpers, exposed for the test
    float wrap_angle(float a);
    float approach(float current, float target, float rate, float dt);
    void basis(float yaw, float pitch, Vec3& right, Vec3& up, Vec3& forward);
    float yaw_towards(const Vec3& from, const Vec3& to);
}
