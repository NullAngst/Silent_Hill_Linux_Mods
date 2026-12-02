// Save backups: a copy of every save file the game writes, kept beside the
// saves. See saves.cpp.
#pragma once

#include "config.hpp"

namespace sh3
{
    void install_saves(const Settings& s);
}
