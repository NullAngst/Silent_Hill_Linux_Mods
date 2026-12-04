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
        int screenWidth = 0, screenHeight = 0;  // 0 = the desktop's
        int renderWidth = 0, renderHeight = 0;  // 0 = the same as the screen
        float fovFactor = 1.0f;     // gameplay FOV multiplier, 0.5 to 2
        float hudAspect = 0.0f;     // 0 = Auto: side HUD at the screen edge
        int cutsceneBorders = 3;    // 0 off, 1 letterbox, 2 pillarbox, 3 both
        int movies = 1;             // 0 in the 4:3 area, 1 fill the screen
        bool fullscreenImages = false;  // Fill: crop full-screen notes and pictures to fill the screen
        bool fillMenus = false;         // Fill: crop menus, inventory and save/load to fill the screen
        bool vsync = false;         // wait for the monitor's refresh at Present
        bool pauseOnFocusLoss = true;
        bool confineCursor = true;

        // [Camera]
        bool camera = true;             // the over-the-shoulder camera; F2 flips it in game
        float distance = 3.2f;          // metres behind Heather
        float height = 0.25f;           // metres above shoulder height
        float shoulder = 0.45f;         // metres to the side, negative = left
        float aimDistance = 0.9f;
        float aimShoulder = 0.55f;
        float fieldOfView = 0.0f;       // vertical degrees, 0 = the game's own
        bool smoothing = true;
        float smoothingSpeed = 12.0f;
        bool collision = true;
        bool glueToCamera = false;      // standing still, Heather turns to face where the camera looks

        // [Input]
        float mouseSensitivity = 1.0f;
        float stickSensitivity = 1.0f;
        bool invertX = false;
        bool invertY = false;
        int buttonIcons = 1;            // 0 off, 1 Xbox style, 2 PlayStation style
        float smallMotor = 0.45f;       // rumble small motor strength, 0 = the game's own (too weak to feel)
        float stickDeadzone = 0.18f;

        // [Keys]
        int toggleKey = 0x71;           // F2
        int swapShoulderKey = 0x72;     // F3
        int photoKey = 0x73;            // F4
        int minimapKey = 0x74;          // F5

        // [Photo]
        bool photoMode = true;
        float photoSpeed = 2.0f;        // camera speed, metres per second
        float photoRange = 30.0f;       // metres from Heather the camera may go, 0 = no limit

        // [Minimap]
        bool minimap = true;
        int minimapCorner = 2;          // 0 top left, 1 top right, 2 bottom left, 3 bottom right
        float minimapSize = 0.28f;      // diameter as a share of the screen's height
        float minimapRange = 10.0f;     // metres from the middle to the edge
        float minimapOpacity = 0.85f;
        bool minimapRemember = true;    // rooms you have been in stay on the map between sessions

        // [Quality] 0 = the game's own
        int shadowResolution = 2048;
        int blurResolution = 2048;
        int pauseScreenResolution = 1024;
        int fogDetail = 75;             // finer fog with higher values, 0 = the game's
        int anisotropy = 16;            // 0, 2, 4, 8, 16

        // [Fixes]
        int fpsLimit = 60;          // frames per second; 0 unlimited, -1 the monitor's rate
        bool mirrorRoomCap = true;  // 30 FPS in the Nightmare Hospital storeroom
        bool skipIntro = true;      // start at the title menu
        bool sh2References = true;  // keep the SH2 references in new games
        bool soundFixes = true;     // sounds without reverb when Wine has no DirectSound effects

        // [Extras]
        bool textFixes = true;          // English text: typos and the missing sewer line
        bool wishHouse = true;          // English text: Hope House becomes Wish House
        bool godMode = false;
        bool restoredDialogue = true;   // Lisa.mp3 and TV.mp3 from sh3_linux_sounds, if there
        bool endingBetaSound = false;   // SH3_20016.mp3 during the ending, if there
        bool unmuteAtStart = true;      // put the game's volume back if a crash left it at 0
        int saveBackups = 10;           // copies kept of each save file, 0 = no backups
        bool menuPhoto = false;         // main menu background: the photo of Harry and Heather
        bool infinite = false;          // items and ammo are never used up
        bool bypassPassword = false;    // any Extra Costume password works
        int actionLevel = 0;            // 1 Easy, 2 Normal, 3 Hard, 4 to 13 Extreme 1 to X; 0 = the save's
        int riddleLevel = 3;            // 0 Easy, 1 Normal, 2 Hard; 3 = the save's

        // [Checks]
        bool warnConflicts = true;

        // [Log]
        bool log = true;
        bool crashDump = true;      // sh3_linux_crash.dmp when the game crashes
        bool debug = false;         // more detail in the log, for testing
    };

    // Missing file or keys keep the defaults. problems lists what was wrong.
    Settings load(const std::wstring& path, std::vector<std::wstring>& problems);
}
