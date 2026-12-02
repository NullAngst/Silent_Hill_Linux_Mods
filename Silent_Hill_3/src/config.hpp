// sh3_linux.ini, read once at start.
#pragma once

#include <string>
#include <vector>

namespace sh3
{
    struct Settings
    {
        // [Fixes]
        int fpsLimit = 60;          // 60 or 30, the game's own rates
        bool mirrorRoomCap = true;  // 30 FPS in the Nightmare Hospital storeroom
        bool skipIntro = true;      // start at the title menu
        bool sh2References = true;  // keep the SH2 references in new games
        bool soundFixes = true;     // sounds without reverb when Wine has no DirectSound effects

        // [Checks]
        bool warnConflicts = true;

        // [Log]
        bool log = true;
    };

    // Missing file or keys keep the defaults. problems lists what was wrong.
    Settings load(const std::wstring& path, std::vector<std::wstring>& problems);
}
