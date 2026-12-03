// Pads and mouse for SH4.
//
// The PC port turns every stick into on/off presses, so Henry either stands
// or runs at full tilt and the camera jerks. The PS2 game's analog code is
// still there: it reads four 16-bit stick words, which the port fills from
// those presses. Here they get the real stick, read through XInput, so the
// game's own movement and camera code gets proportional values again.
// Whichever pad elements the player bound to turning, moving and the camera
// (input.ini) are honoured.
//
// With GOG's input wrapper set aside for Xidi, the game's rumble (one on/off
// effect per motor) goes to the pad through Xidi here.
//
// Design and the hook points follow ThirteenAG's SilentHill4.FusionFix
// (Input.ixx, GPL-3.0); the pad codes are GOG v7's (see RE_NOTES.md).
#pragma once

#include <utility>

#include "config.hpp"
#include "game.hpp"

namespace sh4::input
{
    struct Pad
    {
        float lx = 0, ly = 0, rx = 0, ry = 0;   // dead zone removed, up positive
        bool connected = false;
        bool recentre = false;                  // this frame: the "camera behind" control was pressed
    };

    void install(const Settings& s, const Game& g);

    // This frame's pad, read at the start of the game's input frame
    const Pad& pad();

    // While the shoulder camera runs, the game's camera gets no stick or
    // mouse input; the mouse movement collects here instead
    void camera_owns_look(bool owns);
    std::pair<int, int> take_look_mouse();

    // Called once a frame after the input is read (the display checks use it)
    void on_frame(void (*callback)());
}
