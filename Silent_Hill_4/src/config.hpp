// sh4_linux.ini, read once at startup. Every value has a default, so a
// missing file or key just means the default.
#pragma once

#include <string>
#include <vector>

namespace sh4
{
    struct Settings
    {
        // [Input]
        bool analogSticks = true;       // the sticks move Henry and the camera by how far they are pushed
        float stickDeadzone = 0.2f;     // 0 to 0.9
        bool linearLookPitch = true;    // first person: up and down respond like left and right
        bool rumble = true;             // the game's rumble through Xidi (GOG's own wrapper is set aside)
        float mouseSensitivity = 1.0f;  // shoulder camera
        float stickSensitivity = 1.0f;
        bool invertX = false;
        bool invertY = false;

        // [Camera]
        bool camera = true;             // over-the-shoulder camera outside the apartment
        float distance = 2.0f;          // metres behind Henry
        float height = 0.0f;            // metres above shoulder height
        float shoulder = 0.45f;         // metres to the side, negative = left
        float aimDistance = 1.3f;
        float aimShoulder = 0.55f;
        float fieldOfView = 0.0f;       // vertical degrees, 0 = the game's own
        bool smoothing = true;
        float smoothingSpeed = 8.0f;
        bool collision = true;
        bool aimWhereLooking = true;    // readying a weapon with no target turns Henry to the camera's view

        // [Keys]
        int toggleKey = 0x71;           // F2
        int swapShoulderKey = 0x72;     // F3

        // [Log]
        bool log = true;
        bool crashDump = true;
        int checkSeconds = 0;           // 0: log the display checks once; N: also every N seconds
    };

    Settings load(const std::wstring& path, std::vector<std::wstring>& problems);
}
