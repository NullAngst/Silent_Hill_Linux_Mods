#include "logic.hpp"

#include <cmath>
#include <cstdlib>

namespace sh3
{
    namespace
    {
        constexpr float GlueRate = 12.0f;            // per second, exponential, the same as sh2_ots
        constexpr float AlignedRadians = 0.01f;      // close enough to snap
        constexpr float MovingMetresPerSecond = 0.3f;
        constexpr float StickDeadzone = 0.25f;
        constexpr float CameraTurnRadians = 0.002f;  // per frame, counts as the camera turning
        constexpr float GameTurnRadians = 0.004f;    // per frame, counts as the game turning her
        constexpr float MoveHoldoff = 0.25f;         // seconds
        constexpr float TurnHoldoff = 0.35f;
        constexpr float FightHoldoff = 2.0f;
        constexpr int FightLimit = 4;
    }

    void Glue::reset()
    {
        have_ = false;
        armed_ = false;
        wroteLast_ = false;
        holdoff_ = 0.0f;
        fightsRecent_ = 0;
    }

    bool Glue::update(const GlueInput& in, float& heading)
    {
        if (!std::isfinite(in.heading) || !std::isfinite(in.cameraYaw))
        {
            reset();
            return false;
        }
        const float dt = std::isfinite(in.dt) ? std::fmax(0.0f, std::fmin(in.dt, 0.1f)) : 0.0f;

        if (in.aiming || in.targetLocked)
        {
            // Facing belongs to the game and FusionFix while a weapon is up
            reset();
            return false;
        }
        if (!have_)
        {
            have_ = true;
            lastPos_ = in.position;
            lastHeading_ = in.heading;
            lastCameraYaw_ = in.cameraYaw;
            holdoff_ = 0.2f;    // let a fresh view settle first
            return false;
        }

        const float dx = in.position.x - lastPos_.x, dz = in.position.z - lastPos_.z;
        const float speed = dt > 0.0f ? std::sqrt(dx * dx + dz * dz) / dt / in.unitsPerMetre : 0.0f;
        const bool moving = speed > MovingMetresPerSecond;
        const bool stick = in.stick > StickDeadzone;
        const bool gameTurned = std::fabs(ots::wrap_angle(in.heading - lastHeading_)) > GameTurnRadians;
        const bool cameraTurned = std::fabs(ots::wrap_angle(in.cameraYaw - lastCameraYaw_)) > CameraTurnRadians;

        if (gameTurned && wroteLast_ && !moving && !stick)
        {
            // Standing still, no input, and the game undid our turn
            ++fightsRecent_;
            ++fightsTotal_;
        }

        if (moving || stick)
        {
            holdoff_ = MoveHoldoff;
            armed_ = false;
        }
        else if (gameTurned)
        {
            holdoff_ = fightsRecent_ >= FightLimit ? FightHoldoff : TurnHoldoff;
            if (fightsRecent_ >= FightLimit)
                fightsRecent_ = 0;
            armed_ = false;
        }

        lastPos_ = in.position;
        lastCameraYaw_ = in.cameraYaw;
        wroteLast_ = false;

        if (holdoff_ > 0.0f)
        {
            holdoff_ -= dt;
            lastHeading_ = in.heading;
            return false;
        }

        const float delta = ots::wrap_angle(in.cameraYaw - in.heading);
        if (cameraTurned && std::fabs(delta) > AlignedRadians)
            armed_ = true;
        if (!armed_)
        {
            lastHeading_ = in.heading;
            return false;
        }

        if (std::fabs(delta) <= AlignedRadians)
        {
            heading = in.cameraYaw;
            armed_ = false;
            fightsRecent_ = 0;
        }
        else
            heading = ots::wrap_angle(in.heading + delta * std::fmin(1.0f, GlueRate * dt));
        lastHeading_ = heading;
        wroteLast_ = true;
        return true;
    }

    MirrorCap::Action MirrorCap::update(bool inRoom, int limit)
    {
        if (inRoom)
        {
            if (capped_)
            {
                if (limit != CapFps)
                {
                    // Changed by hand inside the room: theirs to keep, no restore
                    capped_ = false;
                    userOverride_ = true;
                }
                return Action::None;
            }
            if (userOverride_ || !above_30(limit))
                return Action::None;
            saved_ = limit;
            capped_ = true;
            return Action::Cap;
        }

        userOverride_ = false;
        if (!capped_)
            return Action::None;
        capped_ = false;
        // Changed by hand while capped: leave their new value alone
        return limit == CapFps ? Action::Restore : Action::None;
    }

    bool MirrorCap::recover(bool stateCapped, int stateSaved, int limit)
    {
        return stateCapped && limit == CapFps && above_30(stateSaved);
    }

    bool parse_int(const std::string& text, int& out)
    {
        const char* p = text.c_str();
        while (*p == ' ' || *p == '\t')
            ++p;
        char* end = nullptr;
        const long v = std::strtol(p, &end, 10);
        if (end == p)
            return false;
        out = static_cast<int>(v);
        return true;
    }
}
