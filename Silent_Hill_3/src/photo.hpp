// Photo mode: stop the game, fly the camera anywhere, hide the interface and
// save the frame as a PNG. Opens with F4 or L3 + R3 during free play.
//
// Our own work. The camera is common/freecam.cpp; the game's camera matrix,
// projection and collision are the ones the shoulder camera uses (ots.cpp);
// stopping time is the game's own debug pause (fixes.cpp); hiding the
// interface moves the 4:3 layer off the screen (widescreen.cpp).
#pragma once

#include "config.hpp"

namespace sh3
{
    // After install_camera(), install_fixes() and install_widescreen().
    void install_photo(const Settings& s);
    // Photo mode is open (the minimap hides)
    bool photo_open();
}
