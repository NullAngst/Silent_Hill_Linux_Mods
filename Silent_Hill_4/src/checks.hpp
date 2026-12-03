// What the log needs for the in-game checks: which exe, which of GOG's
// wrappers are in use and how they are set, the pad bindings, and while
// playing the display size and the 3D view's angles. Nothing here changes
// the game.
#pragma once

#include "config.hpp"
#include "game.hpp"

namespace sh4
{
    void log_diagnostics(const void* initCaller);
    void install_checks(const Settings& s, const Game& g);
}
