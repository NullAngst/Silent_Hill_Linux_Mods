// Photo mode: stop the game, fly the camera anywhere and save the frame as a
// PNG. Opens with F4 or L3 + R3 during free play, in the apartment and out.
//
// Our own work, the same as sh3_linux's photo mode. The camera is
// common/freecam.cpp. Stopping time skips the main loop's call to the game
// update (the mode and every task) while the scene is still drawn after it;
// the flag the loop checks first (a debug pause, never set in this build)
// would skip both. The view goes to the renderer the
// way the shoulder camera's does (ApplyCamera), and walls come from the same
// collision query.
//
// The game's interface cannot be hidden yet: unlike SH3's, its 2D drawing has
// not been mapped. Outside menus it shows little anyway.
#pragma once

#include "config.hpp"
#include "game.hpp"

namespace sh4
{
    // After input::install() and display::install()
    void install_photo(const Settings& s, const Game& g);
    // True while photo mode is open (the minimap stays out of its pictures)
    bool photo_open();
}
