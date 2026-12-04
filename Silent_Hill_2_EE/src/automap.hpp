// The minimap for Silent Hill 2: an outline of the rooms around James, from
// the game's own collision, drawn in a corner of the screen. The map itself
// is common/minimap.cpp; this file reads SH2's collision into it.
#pragma once

#include "config.hpp"

namespace sh2
{
    // After sh2::resolve_all() and ots::install()
    void install_minimap(const ots::Settings& s);
    // Photo mode tells the minimap to stay out of its pictures
    void minimap_photo_open(bool open);
}
