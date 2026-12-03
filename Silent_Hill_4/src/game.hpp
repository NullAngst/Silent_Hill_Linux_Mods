// Where things are in SILENT HILL 4.exe, found by pattern at startup.
//
// The patterns and what each address means come from ThirteenAG's
// SilentHill4.FusionFix (WidescreenFixesPack, source/SilentHill4.FusionFix,
// GPL-3.0), checked one by one against the GOG v7 exe (see RE_NOTES.md).
// Every lookup is logged; a missing one switches off only the feature that
// needs it.
//
// World conventions: about 200 units per metre, Y points down, yaw 0 looks
// along +Z, matrices are camera to world with rows right, down, forward, eye.
#pragma once

#include <cstdint>

namespace sh4
{
    struct Game
    {
        // Player and state
        uint8_t* playerStatus = nullptr;    // +0 position (x, y, z), +0x84 yaw, +0xC4 status (3 to 5: weapon ready)
        float* moveIntent = nullptr;        // +0x08 desired yaw, +0x50 ready weapon held
        uint8_t** character = nullptr;      // the current character: +0x23C locked-on target
        int32_t* gameMode = nullptr;        // 0 play, 1 event, 2 overlay
        int32_t* sceneFlags = nullptr;      // bit 0: scripted scene
        int32_t* sceneFlag2 = nullptr;
        int32_t* controlLocked = nullptr;
        int32_t* thirdPerson = nullptr;     // 0 in the apartment's first person views
        int32_t* scriptedCamera = nullptr;
        int32_t* autoWalk = nullptr;
        int32_t* cameraOverride = nullptr;
        int32_t* gameOver = nullptr;

        // Camera
        float* cameraMatrix = nullptr;      // the camera task's result, 16 floats
        float* cameraFov = nullptr;         // radians, the horizontal angle of the 4:3 frame
        void(__cdecl* applyCamera)() = nullptr;     // hands the result to the renderer
        void** cameraTasks = nullptr;       // the camera task table; [1] is the outdoor (third person) camera
        float* moveBasisLength = nullptr;   // camera-relative movement
        float* moveBasisYaw = nullptr;
        int(__cdecl* segmentHit)(float* segment, float* plane) = nullptr;
        int(__cdecl* hitDistance)(float* t, float* segment, float* plane) = nullptr;
        int(__cdecl* setEye)(float* eye, int smooth) = nullptr;
        int(__cdecl* setTarget)(float* target, int smooth) = nullptr;
        void* moveIntentFunction = nullptr;
        void(__cdecl* setFov)(float radians) = nullptr;     // the renderer's angle, clamped by the game
        uint8_t** renderer = nullptr;       // *renderer + 0x40: the angle the renderer uses now

        // The frame: the main loop's call to the game update (the mode and
        // every task), which the scene drawing after it does not need
        uint8_t* updateCall = nullptr;      // E8 rel32

        // Input
        void* inputFrame = nullptr;         // reads keyboard, mouse and pad once a frame
        void* analogWords = nullptr;        // hands the four stick words to the game's analog code
        uint32_t* padBindings = nullptr;    // 29 pad codes: 21 digital actions, then 8 analog ones
        uint32_t* keyBindings = nullptr;    // the same for the keyboard (DirectInput key codes)
        int32_t* mouseX = nullptr;          // this frame's mouse movement
        int32_t* mouseY = nullptr;
        uint8_t* lookPitchSquare = nullptr; // first person: the pitch input is squared here
        void* vibrationOn = nullptr;
        void* vibrationOff = nullptr;
        uint8_t* vibrationStopAll = nullptr;

        // Display, for the checks
        float* cameraAspect = nullptr;      // the constant the 3D camera's aspect starts from
        int32_t* displayWidth = nullptr;
        int32_t* displayHeight = nullptr;
    };

    // Finds everything, logs each, returns how many were not found
    int resolve(Game& g);

    float free_fraction(const Game& g, const float* from, const float* to);
}
