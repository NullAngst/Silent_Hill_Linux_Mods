// The decisions sh3_linux makes each frame, kept free of game memory and
// Windows calls so tests/logic_test.cpp can run them on Linux.
#pragma once

#include "camera.hpp"

namespace sh3
{
    // Glue: Heather turns to face where the camera looks.
    //
    // The camera makes movement camera-relative and steers her while she
    // walks. What that leaves out is standing still: turn the camera and she
    // keeps facing her old way. Glue fills that gap and stays out of the
    // game's way otherwise:
    //   - it starts when the camera turns while she stands still,
    //   - it stops the moment she moves, the left stick is pushed, or the game
    //     turns her itself (keyboard steering, a turn animation, a script),
    //   - it never runs while aiming: the aim code owns facing then.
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

    // Frame pacing. The game counts time in 1/60 s ticks and waits for a
    // frame interval of whole ticks: 1 is 60 FPS, 2 is 30 FPS. 60 and 30 keep
    // that native pacing; any other limit skips the native wait and paces at
    // Present, and each frame then advances the game by the time that really
    // passed. In-engine cutscenes always keep the native pacing, since their
    // animation, camera and voice timing were made for it.

    // The limit in force: the mirror room holds 30 when it is on and the
    // player's limit is faster (its effects and audio were timed for 30;
    // Steam006's fix caps it there for the same reason).
    int effective_limit(int fpsLimit, bool mirrorCap, bool inMirrorRoom);
    bool native_pacing(int limit, bool cutscene);
    // The interval the game should wait for this frame, in ticks
    int frame_ticks(int ticks, int limit, bool native);
    // The limit for the Present limiter: 0 off, -1 the monitor's rate
    double present_limit(int limit, bool native);

}
