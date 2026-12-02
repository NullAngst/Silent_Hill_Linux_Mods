// The decisions sh3_linux makes each frame, kept free of game memory and
// Windows calls so tests/logic_test.cpp can run them on Linux.
#pragma once

#include <string>

#include "camera.hpp"

namespace sh3
{
    // Glue: Heather turns to face where the camera looks.
    //
    // FusionFix's modern camera already makes movement camera-relative and
    // steers her while she walks. What it leaves out is standing still: turn
    // the camera and she keeps facing her old way. Glue fills that gap and
    // stays out of the game's way otherwise:
    //   - it starts when the camera turns while she stands still,
    //   - it stops the moment she moves, the left stick is pushed, or the game
    //     turns her itself (keyboard steering, a turn animation, a script),
    //   - it never runs while aiming: FusionFix and the game own facing then.
    struct GlueInput
    {
        ots::Vec3 position;       // Heather's origin
        float heading = 0;        // her yaw now, radians
        float cameraYaw = 0;      // the camera's yaw this frame
        float stick = 0;          // left stick deflection, 0..1
        float dt = 0;             // seconds
        bool aiming = false;
        bool targetLocked = false;
        float unitsPerMetre = 500.0f;
    };

    class Glue
    {
    public:
        // Returns true and sets heading when she should turn this frame.
        bool update(const GlueInput& in, float& heading);
        void reset();
        // How many times the game took the turn back while she stood still.
        // Logged, so a game state that fights glue shows up in testing.
        int fights() const { return fightsTotal_; }

    private:
        bool have_ = false;
        ots::Vec3 lastPos_;
        float lastHeading_ = 0;     // her yaw as we left it last frame
        float lastCameraYaw_ = 0;
        bool armed_ = false;        // turning her towards the camera
        bool wroteLast_ = false;
        float holdoff_ = 0;         // seconds before glue may start again
        int fightsRecent_ = 0;
        int fightsTotal_ = 0;
    };

    // Mirror room cap: FusionFix's frame limit goes to 30 in the Nightmare
    // Hospital storeroom and back to the player's value after it.
    //
    // FusionFix stores every change in its settings file, so the value to put
    // back is also kept in our state file; a crash inside the room is undone
    // at the next start (see recover()).
    class MirrorCap
    {
    public:
        enum class Action { None, Cap, Restore };

        // limit: FusionFix's MAIN.FPSLimit now. 0 is unlimited, -1 the
        // monitor's rate, anything else frames per second.
        Action update(bool inRoom, int limit);

        // The value to put back after Action::Cap, and after a crash.
        int saved() const { return saved_; }
        bool capped() const { return capped_; }

        // At start: what the state file said. Returns true if limit is still
        // our 30 and should go back to saved.
        static bool recover(bool stateCapped, int stateSaved, int limit);

        // A limit faster than 30 FPS, the case the cap is for
        static bool above_30(int limit) { return limit <= 0 || limit > 30; }

        static constexpr int CapFps = 30;

    private:
        bool capped_ = false;
        bool userOverride_ = false;   // the player changed the limit inside the room
        int saved_ = 0;
    };

    // "60", " -1 ", "30fps" -> number. false for anything else.
    bool parse_int(const std::string& text, int& out);
}
