#include "camera.hpp"

#include <algorithm>
#include <cmath>

namespace ots
{
    namespace
    {
        constexpr float Pi = 3.14159265f;
        constexpr float RestPitch = -0.1f;        // slightly down
        constexpr float PitchDown = -0.9f;
        constexpr float PitchUp = 1.0f;
        constexpr float RecentreSeconds = 0.25f;

        Vec3 add(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
        Vec3 sub(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
        Vec3 mul(const Vec3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }
        float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
        Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return add(a, mul(sub(b, a), t)); }

        // World up is -Y (Y points down)
        const Vec3 WorldUp{ 0.0f, -1.0f, 0.0f };
    }

    float wrap_angle(float a)
    {
        if (!std::isfinite(a))
            return 0.0f;
        a = std::fmod(a + Pi, 2.0f * Pi);
        if (a < 0.0f)
            a += 2.0f * Pi;
        return a - Pi;
    }

    float approach(float current, float target, float rate, float dt)
    {
        return target + (current - target) * std::exp(-rate * dt);
    }

    void basis(float yaw, float pitch, Vec3& right, Vec3& up, Vec3& forward)
    {
        const float sy = std::sin(yaw), cy = std::cos(yaw);
        const float sp = std::sin(pitch), cp = std::cos(pitch);
        forward = { sy * cp, -sp, cy * cp };
        right = { cy, 0.0f, -sy };
        up = { -sy * sp, -cp, -cy * sp };
    }

    float yaw_towards(const Vec3& from, const Vec3& to)
    {
        const float dx = to.x - from.x, dz = to.z - from.z;
        if (std::fabs(dx) < 1e-4f && std::fabs(dz) < 1e-4f)
            return 0.0f;
        return std::atan2(dx, dz);
    }

    void OtsCamera::idle()
    {
        recentre_ = 0.0f;
    }

    void OtsCamera::reset()
    {
        haveOrbit_ = false;
        recentre_ = 0.0f;
    }

    View OtsCamera::update(const Framing& f, const Subject& s, const Look& look, float dt, bool rightShoulder,
        const SegmentFree& freeFraction)
    {
        dt = std::clamp(std::isfinite(dt) ? dt : 0.0f, 0.0f, 0.1f);
        const float U = f.unitsPerMetre;

        // First frame, or after reset(): pick up where the game's camera was
        // looking so the switch does not swing the view.
        if (!haveOrbit_)
        {
            if (s.haveGameEye && s.haveGameTarget)
                yaw_ = yaw_towards(s.gameEye, s.gameTarget);
            else if (s.haveGameEye)
                yaw_ = yaw_towards(s.gameEye, s.position);
            else
                yaw_ = s.yaw;
            pitch_ = RestPitch;
            haveOrbit_ = true;
            collision_ = 0.0f;
            distance_ = 0.0f;
        }

        // Input
        if (look.absolute)
        {
            yaw_ = wrap_angle(look.yaw);
            pitch_ = std::clamp(std::isfinite(look.pitch) ? look.pitch : RestPitch, PitchDown, PitchUp);
            recentre_ = 0.0f;
        }
        else
        {
            yaw_ = wrap_angle(yaw_ + look.yaw);
            pitch_ = std::clamp(pitch_ + look.pitch, PitchDown, PitchUp);
        }

        // Right stick click or middle mouse: swing back behind the character
        if (look.recentre && !look.absolute)
            recentre_ = RecentreSeconds;
        if (recentre_ > 0.0f)
        {
            const float t = std::min(1.0f, dt / recentre_);
            yaw_ = wrap_angle(yaw_ + wrap_angle(s.yaw - yaw_) * t);
            pitch_ += (RestPitch - pitch_) * t;
            recentre_ -= dt;
        }

        // Framing targets in game units
        const float side = rightShoulder ? 1.0f : -1.0f;
        const float targetDistance = (s.aiming ? f.aimDistance : f.distance) * U;
        const float targetShoulder = (s.aiming ? f.aimShoulder : f.shoulder) * side * U;
        const float targetHeight = (f.headHeight + f.height) * U;
        if (distance_ == 0.0f || !f.smoothing)
        {
            distance_ = targetDistance;
            shoulder_ = targetShoulder;
            height_ = targetHeight;
        }
        else
        {
            distance_ = approach(distance_, targetDistance, f.smoothingSpeed, dt);
            shoulder_ = approach(shoulder_, targetShoulder, f.smoothingSpeed, dt);
            height_ = approach(height_, targetHeight, f.smoothingSpeed, dt);
        }

        View v;
        v.yaw = yaw_;
        v.pitch = pitch_;
        basis(yaw_, pitch_, v.right, v.up, v.forward);

        // Pivot over the shoulder. The side offset fades a little when looking
        // steeply up or down, so the character does not slide off screen.
        const Vec3 centre = add(s.position, mul(WorldUp, height_));
        const float shoulderAmount = shoulder_ * (0.6f + 0.4f * std::cos(pitch_));
        Vec3 pivot = add(centre, mul(v.right, shoulderAmount));

        const bool query = f.collision && freeFraction;
        if (query)
        {
            // Keep the pivot itself out of walls first
            const float free = freeFraction(centre, pivot);
            if (free >= 0.0f && free < 1.0f)
                pivot = lerp(centre, pivot, std::max(0.0f, free - 0.15f));
        }

        float allowed = distance_;
        bool queried = false;
        if (query)
        {
            // A few parallel rays around the camera, so a thin pillar between
            // two of them still stops it
            const Vec3 desired = sub(pivot, mul(v.forward, distance_));
            const float radius = 0.12f * U;
            const float offsets[][2] = { { 0, 0 }, { radius, 0 }, { -radius, 0 }, { 0, radius }, { 0, -radius } };
            float fraction = 1.0f;
            for (const auto& o : offsets)
            {
                const Vec3 shift = add(mul(v.right, o[0]), mul(v.up, o[1]));
                const float free = freeFraction(add(pivot, mul(shift, 0.25f)), add(desired, shift));
                if (free < 0.0f)
                    break;   // query went away mid-frame; fall back to no collision
                queried = true;
                fraction = std::min(fraction, free);
            }
            if (queried)
                allowed = std::max(0.15f * U, fraction * distance_ - 0.1f * U);
        }

        if (!queried || collision_ == 0.0f || allowed < collision_)
            collision_ = allowed;                                   // in front of a wall at once
        else
            collision_ = approach(collision_, allowed, 4.0f, dt);   // back out smoothly
        const float d = std::min(collision_, distance_);

        v.eye = sub(pivot, mul(v.forward, d));
        v.target = add(pivot, mul(v.forward, 2.0f * U));

        // Camera to world: rows right, down, forward, eye (SH3's layout)
        const Vec3 down = mul(v.up, -1.0f);
        const float world[16] =
        {
            v.right.x,   v.right.y,   v.right.z,   0.0f,
            down.x,      down.y,      down.z,      0.0f,
            v.forward.x, v.forward.y, v.forward.z, 0.0f,
            v.eye.x,     v.eye.y,     v.eye.z,     1.0f,
        };
        // World to camera, for row vectors: transpose the rotation, move by -eye
        const float view[16] =
        {
            v.right.x, down.x, v.forward.x, 0.0f,
            v.right.y, down.y, v.forward.y, 0.0f,
            v.right.z, down.z, v.forward.z, 0.0f,
            -dot(v.eye, v.right), -dot(v.eye, down), -dot(v.eye, v.forward), 1.0f,
        };
        std::copy(std::begin(world), std::end(world), v.world);
        std::copy(std::begin(view), std::end(view), v.view);
        return v;
    }
}
