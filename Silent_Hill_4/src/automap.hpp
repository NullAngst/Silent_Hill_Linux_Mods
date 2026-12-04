// The minimap for Silent Hill 4: an outline of the rooms around Henry, from
// the game's own collision, drawn in a corner of the screen. The map itself
// is common/minimap.cpp; this file reads SH4's collision into it.
#pragma once

#include "config.hpp"
#include "game.hpp"

namespace sh4
{
    // After display::install()
    void install_minimap(const Settings& s, const Game& g);
}
