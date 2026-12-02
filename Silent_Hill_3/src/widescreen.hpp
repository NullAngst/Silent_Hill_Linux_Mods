// Any resolution and aspect ratio: Hor+ 3D, the interface in a centred 4:3
// area, effects across the whole screen, movies and cutscene borders.
#pragma once

#include "addresses.hpp"
#include "config.hpp"

namespace sh3
{
    // Call after display::install(). Patches at once; MinHook hooks are
    // queued for hook::apply().
    void install_widescreen(const Settings& s, const Addresses& a);
}
