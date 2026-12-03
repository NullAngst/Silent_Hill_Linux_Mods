// Save backups: a copy of the save file each time the game writes it, kept
// beside the saves. See saves.cpp.
#pragma once

#include "config.hpp"

namespace sh4
{
    void install_saves(const Settings& s);
}
