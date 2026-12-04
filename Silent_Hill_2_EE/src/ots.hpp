// Runs the camera each frame: decides whether it may drive the view, reads
// input, and writes the result into the game.
#pragma once

#include "camera.hpp"
#include "config.hpp"

namespace ots
{
    // Call from InitializeASI() after sh2::resolve_all(). Installs the frame
    // hook if everything the camera needs was found. Returns false and logs
    // why when the camera has to stay off.
    bool install(const Settings& settings);

    // Undo anything written into game memory that the game would keep.
    void shutdown();

    // For the minimap and photo mode. Free play: in game with no menu,
    // cutscene, loading, fade or fullscreen image, and James alive.
    bool in_free_play();
    // Free play and James has control: photo mode may open
    bool player_has_control();
    // Free share of the line from -> to, 1 when nothing is in the way
    float free_fraction(const Vec3& from, const Vec3& to);

    // Photo mode owns the view while set: the camera lets go, and view() runs
    // every frame where the camera would write its own, just before the game
    // builds the drawn view
    void set_photo_view(void (*view)());
    // Called at the start of every game frame (the display hook uses it)
    void on_frame(void (*callback)());
}
