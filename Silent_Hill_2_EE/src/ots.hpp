// Runs the camera each frame: decides whether it may drive the view, reads
// input, and writes the result into the game.
#pragma once

#include "config.hpp"

namespace ots
{
    // Call from InitializeASI() after sh2::resolve_all(). Installs the frame
    // hook if everything the camera needs was found. Returns false and logs
    // why when the camera has to stay off.
    bool install(const Settings& settings);

    // Undo anything written into game memory that the game would keep.
    void shutdown();
}
