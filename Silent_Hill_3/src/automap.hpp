// The minimap for Silent Hill 3 (common/minimap.cpp draws it). This part
// reads the game's collision. See RE_NOTES.md, "Collision".
#pragma once

#include "addresses.hpp"
#include "config.hpp"

namespace sh3
{
    // After install_camera() and install_photo()
    void install_minimap(const Settings& s, const Addresses& a);
}
