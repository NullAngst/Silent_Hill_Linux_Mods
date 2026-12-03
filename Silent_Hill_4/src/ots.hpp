// The over-the-shoulder camera for SH4's third person sections.
//
// The game's outdoor camera task keeps running; its result (the camera matrix
// the renderer takes) is replaced with common/camera.cpp's view, turned with
// the right stick or the mouse. Movement follows the camera, through the
// game's own camera-relative movement basis. The apartment's first person
// views, cutscenes, scripted cameras, menus, the item ring and the map stay
// the game's own.
//
// Where it hooks in and when the view is free play come from ThirteenAG's
// SilentHill4.FusionFix (Camera.ixx, GPL-3.0); the camera itself is this
// repo's common one, the same as SH2 and SH3.
#pragma once

#include "config.hpp"
#include "game.hpp"

namespace sh4
{
    void install_camera(const Settings& s, const Game& g);

    // Photo mode holds the shoulder camera off while it is open; the camera
    // starts again from the game's view afterwards
    void suspend_camera(bool suspend);
}
