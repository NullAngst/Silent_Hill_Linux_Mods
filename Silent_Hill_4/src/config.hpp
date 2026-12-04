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
        int photoKey = 0x73;            // F4
        int minimapKey = 0x74;          // F5

        // [Photo]
        bool photoMode = true;
        float photoSpeed = 2.0f;        // metres per second
        float photoRange = 30.0f;       // metres from Henry the camera may fly, 0 = no limit
        bool photoStopTime = true;      // opening photo mode stops the game

        // [Minimap]
        bool minimap = true;
        int minimapCorner = 2;          // minimap::Corner, BottomLeft
        float minimapSize = 0.28f;      // share of the screen's height
        float minimapRange = 10.0f;     // metres
        float minimapOpacity = 0.85f;
        bool minimapRemember = true;

        // [Saves]
        int saveBackups = 10;           // copies kept of the save file, 0 = no backups

        // [Log]
        bool log = true;
        bool crashDump = true;
        int checkSeconds = 0;           // 0: log the display checks once; N: also every N seconds
        bool debug = false;             // more detail in the log, for testing
    };

    Settings load(const std::wstring& path, std::vector<std::wstring>& problems);
}
