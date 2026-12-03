// The fixes that make the PC port behave, applied once at start.
#pragma once

#include "addresses.hpp"
#include "config.hpp"

namespace sh3
{
    // Queues hooks and writes patches. The caller runs hook::apply() after.
    void install_fixes(const Settings& s, const Addresses& a);

    // Photo mode: while set, every frame advances the game by zero ticks, the
    // way the game's own debug pause does, so the world stops but the frame
    // is still drawn. False if the tick hook is not in.
    bool set_frozen(bool frozen);
}
