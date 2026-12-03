// The over-the-shoulder camera for Silent Hill 3: sh2_ots's camera, driven
// through the places in the game SilentHill3.FusionFix's modern camera uses.
#pragma once

#include "addresses.hpp"
#include "config.hpp"

namespace sh3
{
    // Queues the hooks for hook::apply() and writes the mid-function patches.
    void install_camera(const Settings& s, const Addresses& a);
}
