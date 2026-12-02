// sh3_linux.ini, read once at start.
#pragma once

#include <string>
#include <vector>

namespace sh3
{
    struct Settings
    {
        // [Display]
        int windowMode = 2;         // 0 full screen, 1 window, 2 borderless
        int width = 0, height = 0;  // 0 = the desktop's
        int renderWidth = 0, renderHeight = 0;  // 0 = the same as the screen
        float fovFactor = 1.0f;     // gameplay FOV multiplier, 0.5 to 2
        float hudAspect = 0.0f;     // 0 = Auto: side HUD at the screen edge
        int cutsceneBorders = 3;    // 0 off, 1 letterbox, 2 pillarbox, 3 both
        int movies = 1;             // 0 in the 4:3 area, 1 fill the screen
        bool fullscreenImages = false;
        bool pauseOnFocusLoss = true;
        bool confineCursor = true;

        // [Fixes]
        int fpsLimit = 60;          // frames per second; 0 unlimited, -1 the monitor's rate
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
