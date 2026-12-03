// The photo mode's free camera: fly anywhere, look around, roll. No game
// memory and no Windows calls, so tests/freecam_test.cpp runs it on Linux.
// Same world convention as camera.hpp: Y down, yaw 0 looks along +Z, pitch
// positive looks up, radians; world[] is camera to world, rows right, down,
// forward, eye.
#pragma once

#include <functional>

#include "camera.hpp"

namespace ots
{
    struct FreeInput
    {
        float forward = 0, right = 0, up = 0;   // -1 .. 1 each
        float yaw = 0, pitch = 0, roll = 0;     // radians to add this frame
        float speedScale = 1.0f;                // 1 normal, more for fast, less for slow
    };

    struct FreeLimits
    {
        float speed = 2.0f;         // metres per second at speedScale 1
        float unitsPerMetre = 500.0f;
        float leash = 20.0f;        // metres from the anchor, 0 = no limit
        bool collision = true;      // stop at walls
    };

    class FreeCam
    {
    public:
        void start(const Vec3& eye, float yaw, float pitch);

        // Moves and turns. free_fraction(from, to) gives the part of the move
        // that is free of walls (0..1, or < 0 for unknown); used only with
        // collision on.
        void update(const FreeInput& in, const FreeLimits& limits, float dt, const Vec3& anchor,
            const std::function<float(const Vec3&, const Vec3&)>& free_fraction);

        const float* world() const { return world_; }
        const Vec3& eye() const { return eye_; }
        float yaw() const { return yaw_; }
        float pitch() const { return pitch_; }
        float roll() const { return roll_; }
        void set_roll(float r) { roll_ = r; build(); }

    private:
        void build();

        Vec3 eye_;
        float yaw_ = 0, pitch_ = 0, roll_ = 0;
        float world_[16] = {};
    };
}
