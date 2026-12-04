// sh2_ots.ini, read once at load. Distances are in metres here and converted
// to game units once, in camera.cpp.
#pragma once

#include <windows.h>
#include <string>
#include <vector>

namespace ots
{
    struct Settings
    {
        // [Camera]
        bool enabled = true;
        float distance = 3.2f;
        float height = 0.25f;
        float shoulder = 0.45f;
        float aimDistance = 0.9f;
        float aimShoulder = 0.55f;
        float fieldOfView = 0.0f;     // degrees, 0 = the game's
        bool smoothing = true;
        float smoothingSpeed = 12.0f;
        bool collision = true;
        bool force2D = true;          // camera-relative 2D controls while the camera runs
        bool glueToCamera = true;     // James always faces the camera's direction (3D controls)
        bool turnWithCamera = true;   // steer James with the camera while he moves and it is behind him
        float turnWithCameraAngle = 30.0f;   // degrees either side of his back that count as "behind"

        // [Input]
        float mouseSensitivity = 1.0f;
        float stickSensitivity = 1.0f;
        bool invertX = false;
        bool invertY = false;
        float stickDeadzone = 0.18f;

        // [Keys]
        int toggleKey = VK_F2;
        int swapShoulderKey = VK_F3;
        int photoKey = VK_F4;
        int minimapKey = VK_F5;

        // [Photo]
        bool photoMode = true;
        float photoSpeed = 2.0f;      // metres per second
        float photoRange = 30.0f;     // metres from James, 0 = no limit
        bool photoStopTime = true;

        // [Minimap]
        bool minimap = true;
        int minimapCorner = 2;        // minimap::Corner, BottomLeft
        float minimapSize = 0.28f;    // share of the screen's height
        float minimapRange = 10.0f;   // metres
        float minimapOpacity = 0.85f;
        bool minimapRemember = true;

        // [Saves]
        int saveBackups = 10;         // copies kept of each save file, 0 = off

        // [Rooms]
        std::vector<int> excludedRooms;

        // [Log]
        bool log = true;
        bool debug = false;           // more detail in the log, for testing
    };

    // Reads the INI beside the plugin. Missing file or keys keep the defaults.
    // problems lists keys that were out of range or unreadable.
    Settings load(const std::wstring& path, std::vector<std::wstring>& problems);
}
