// The game's own DirectInput devices, for photo mode. While blocked, the game
// sees no keys, buttons, sticks or mouse (releases still reach it, so nothing
// stays held down). Mouse movement and the wheel collect here either way.
// The same approach as sh3_linux's and sh4_linux's.
#pragma once

#include <utility>

namespace sh2::gameinput
{
    // Takes DirectInput8Create from the exe's imports. Logs whether it could.
    void install();

    void block_game(bool block);
    std::pair<long, long> take_mouse();
    long take_wheel();
}
