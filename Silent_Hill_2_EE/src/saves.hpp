// Save backups: a copy of each save file each time the game writes it, kept
// under the saves. See saves.cpp.
#pragma once

#include "config.hpp"

namespace sh2
{
    void install_saves(const ots::Settings& s);
}
