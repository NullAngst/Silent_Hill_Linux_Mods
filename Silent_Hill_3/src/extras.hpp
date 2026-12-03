// Steam006's extras, from our own reading of sh3.exe: the audio wake-up fix,
// god mode, and the action and riddle levels.
#pragma once

#include "addresses.hpp"
#include "config.hpp"

namespace sh3
{
    void install_extras(const Settings& s, const Addresses& a);
}
