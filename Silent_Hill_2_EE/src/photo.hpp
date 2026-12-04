// Photo mode: stop the game, fly the camera anywhere and save the frame as a
// PNG. Opens with F4 or L3 + R3 while James is free to move.
//
// Our own work, the same as sh3_linux's and sh4_linux's photo mode. The
// camera is common/freecam.cpp, walls come from the same line query as the
// shoulder camera's, and the panel is drawn over the frame by us. The game's
// interface is not hidden: in free play SH2 shows little of it anyway.
#pragma once

#include "config.hpp"

namespace sh2
{
    // After sh2::resolve_all() and ots::install()
    void install_photo(const ots::Settings& s);
}
