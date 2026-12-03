// Image quality (shadow, blur, pause screen and fog detail, anisotropic
// filtering, a texture flaw) and the pad's sticks and button names.
#pragma once

#include "config.hpp"

namespace sh3
{
    void install_quality(const Settings& s);

    // Called every frame right after the stick values are fixed, from the
    // same place in the game. The camera uses it to centre the right stick.
    void set_after_sticks(void (*callback)());
}
