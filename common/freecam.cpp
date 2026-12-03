#include "freecam.hpp"

#include <algorithm>
#include <cmath>

namespace ots
{
    namespace
    {
        constexpr float MaxPitch = 1.53f;   // about 88 degrees
        constexpr float MaxRoll = 0.79f;    // about 45 degrees

        Vec3 add(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
        Vec3 sub(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
        Vec3 mul(const Vec3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }
        float length(const Vec3& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
    }

    void FreeCam::start(const Vec3& eye, float yaw, float pitch)
    {
        eye_ = eye;
        yaw_ = yaw;
        pitch_ = std::clamp(pitch, -MaxPitch, MaxPitch);
        roll_ = 0.0f;
        build();
    }

    void FreeCam::update(const FreeInput& in, const FreeLimits& limits, float dt, const Vec3& anchor,
        const std::function<float(const Vec3&, const Vec3&)>& free_fraction)
    {
        yaw_ += in.yaw;
        pitch_ = std::clamp(pitch_ + in.pitch, -MaxPitch, MaxPitch);
        roll_ = std::clamp(roll_ + in.roll, -MaxRoll, MaxRoll);

        Vec3 right, up, forward;
        basis(yaw_, pitch_, right, up, forward);
        const float step = limits.speed * in.speedScale * limits.unitsPerMetre * dt;
        // Forward follows the view, up is always the world's up (-Y)
        Vec3 move = add(mul(forward, in.forward * step), mul(right, in.right * step));
        move = add(move, Vec3{ 0.0f, -in.up * step, 0.0f });

        Vec3 next = add(eye_, move);
        if (limits.leash > 0.0f)
        {
            const float max = limits.leash * limits.unitsPerMetre;
            const Vec3 off = sub(next, anchor);
            const float d = length(off);
            if (d > max)
                next = add(anchor, mul(off, max / d));
        }
        if (limits.collision && free_fraction && length(sub(next, eye_)) > 0.0f)
        {
            const float f = free_fraction(eye_, next);
            // stop a little short of the wall so the near plane does not cut it
            if (f >= 0.0f && f < 1.0f)
                next = add(eye_, mul(sub(next, eye_), std::max(0.0f, f - 0.1f)));
        }
        eye_ = next;
        build();
    }

    void FreeCam::build()
    {
        Vec3 right, up, forward;
        basis(yaw_, pitch_, right, up, forward);
        // Roll turns right and up around the view direction
        const float c = std::cos(roll_), s = std::sin(roll_);
        const Vec3 r = add(mul(right, c), mul(up, s));
        const Vec3 u = sub(mul(up, c), mul(right, s));
        const Vec3 down = mul(u, -1.0f);
        const float w[16] =
        {
            r.x,       r.y,       r.z,       0.0f,
            down.x,    down.y,    down.z,    0.0f,
            forward.x, forward.y, forward.z, 0.0f,
            eye_.x,    eye_.y,    eye_.z,    1.0f,
        };
        std::copy(std::begin(w), std::end(w), world_);
    }
}
