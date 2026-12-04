#include "config.hpp"

#include "ini.hpp"
#include "keys.hpp"
#include "minimap.hpp"

#include <cwchar>

namespace sh3
{
    Settings load(const std::wstring& path, std::vector<std::wstring>& problems)
    {
        Settings s;
        Ini ini(path);
        if (!ini.exists())
        {
            problems.push_back(L"sh3_linux.ini not found, using defaults");
            return s;
        }

        s.windowMode = ini.integer(L"Display", L"WindowMode", s.windowMode, 0, 2);
        s.screenWidth = ini.integer(L"Display", L"Width", s.screenWidth, 0, 16384);
        s.screenHeight = ini.integer(L"Display", L"Height", s.screenHeight, 0, 16384);
        s.renderWidth = ini.integer(L"Display", L"RenderWidth", s.renderWidth, 0, 16384);
        s.renderHeight = ini.integer(L"Display", L"RenderHeight", s.renderHeight, 0, 16384);
        s.fovFactor = ini.number(L"Display", L"FOVFactor", s.fovFactor, 0.5f, 2.0f);
        const std::wstring hud = ini.text(L"Display", L"HudAspectRatio");
        if (!hud.empty() && _wcsicmp(hud.c_str(), L"Auto") != 0)
        {
            float a = 0.0f, b = 0.0f;
            if (swscanf(hud.c_str(), L"%f:%f", &a, &b) == 2 && a > 0.0f && b > 0.0f)
                s.hudAspect = a / b;
            else if (swscanf(hud.c_str(), L"%f", &a) == 1 && a > 0.0f)
                s.hudAspect = a;
            else
                problems.push_back(L"Display.HudAspectRatio (Auto, a ratio like 16:9, or a number like 1.78; using Auto)");
        }
        s.cutsceneBorders = ini.integer(L"Display", L"CutsceneBorders", s.cutsceneBorders, 0, 3);
        s.movies = ini.integer(L"Display", L"Movies", s.movies, 0, 1);
        // Normal or Fill (1 and 0 also work)
        auto normalOrFill = [&](const wchar_t* key, bool& out)
        {
            const std::wstring v = ini.text(L"Display", key);
            if (v.empty())
                return;
            if (_wcsicmp(v.c_str(), L"Fill") == 0 || v == L"1")
                out = true;
            else if (_wcsicmp(v.c_str(), L"Normal") == 0 || v == L"0")
                out = false;
            else
                problems.push_back(std::wstring(L"Display.") + key + L" (Normal or Fill; using Normal)");
        };
        normalOrFill(L"FullscreenImages", s.fullscreenImages);
        normalOrFill(L"Menus", s.fillMenus);
        s.vsync = ini.flag(L"Display", L"VSync", s.vsync);
        s.pauseOnFocusLoss = ini.flag(L"Display", L"PauseOnFocusLoss", s.pauseOnFocusLoss);
        s.confineCursor = ini.flag(L"Display", L"ConfineCursor", s.confineCursor);

        s.camera = ini.flag(L"Camera", L"Enabled", s.camera);
        s.distance = ini.number(L"Camera", L"Distance", s.distance, 0.3f, 6.0f);
        s.height = ini.number(L"Camera", L"Height", s.height, -1.0f, 1.5f);
        s.shoulder = ini.number(L"Camera", L"Shoulder", s.shoulder, -1.5f, 1.5f);
        s.aimDistance = ini.number(L"Camera", L"AimDistance", s.aimDistance, 0.3f, 6.0f);
        s.aimShoulder = ini.number(L"Camera", L"AimShoulder", s.aimShoulder, -1.5f, 1.5f);
        s.fieldOfView = ini.number(L"Camera", L"FieldOfView", s.fieldOfView, 0.0f, 110.0f);
        if (s.fieldOfView > 0.0f && s.fieldOfView < 30.0f)
        {
            problems.push_back(L"Camera.FieldOfView (below 30, raised to 30)");
            s.fieldOfView = 30.0f;
        }
        s.smoothing = ini.flag(L"Camera", L"Smoothing", s.smoothing);
        s.smoothingSpeed = ini.number(L"Camera", L"SmoothingSpeed", s.smoothingSpeed, 1.0f, 60.0f);
        s.collision = ini.flag(L"Camera", L"Collision", s.collision);
        s.glueToCamera = ini.flag(L"Camera", L"GlueToCamera", s.glueToCamera);

        s.mouseSensitivity = ini.number(L"Input", L"MouseSensitivity", s.mouseSensitivity, 0.05f, 10.0f);
        s.stickSensitivity = ini.number(L"Input", L"StickSensitivity", s.stickSensitivity, 0.05f, 10.0f);
        s.invertX = ini.flag(L"Input", L"InvertX", s.invertX);
        s.invertY = ini.flag(L"Input", L"InvertY", s.invertY);
        s.stickDeadzone = ini.number(L"Input", L"StickDeadzone", s.stickDeadzone, 0.0f, 0.9f);
        s.buttonIcons = ini.integer(L"Input", L"ButtonIcons", s.buttonIcons, 0, 2);
        s.smallMotor = ini.number(L"Input", L"SmallMotor", s.smallMotor, 0.0f, 1.0f);

        auto key = [&](const wchar_t* name, int& out)
        {
            const std::wstring text = ini.text(L"Keys", name);
            if (text.empty())
                return;
            if (const int vk = keys::from_name(text))
                out = vk;
            else
                problems.push_back(std::wstring(L"Keys.") + name + L" (unknown key " + text + L")");
        };
        key(L"Toggle", s.toggleKey);
        key(L"SwapShoulder", s.swapShoulderKey);
        key(L"PhotoMode", s.photoKey);
        key(L"Minimap", s.minimapKey);

        s.minimap = ini.flag(L"Minimap", L"Enabled", s.minimap);
        {
            const std::wstring corner = ini.text(L"Minimap", L"Position");
            minimap::Corner c = static_cast<minimap::Corner>(s.minimapCorner);
            if (!corner.empty() && !minimap::corner_from_name(corner, c))
                problems.push_back(L"Minimap.Position (" + corner + L"; TopLeft, TopRight, BottomLeft or BottomRight)");
            s.minimapCorner = static_cast<int>(c);
            const std::wstring size = ini.text(L"Minimap", L"Size");
            if (!size.empty() && !minimap::size_from_name(size, s.minimapSize))
                problems.push_back(L"Minimap.Size (" + size + L"; Small, Medium or Large)");
        }
        s.minimapRange = ini.number(L"Minimap", L"Range", s.minimapRange, 3.0f, 100.0f);
        s.minimapOpacity = ini.number(L"Minimap", L"Opacity", s.minimapOpacity, 0.1f, 1.0f);
        s.minimapRemember = ini.flag(L"Minimap", L"Remember", s.minimapRemember);

        s.photoMode = ini.flag(L"Photo", L"Enabled", s.photoMode);
        s.photoSpeed = ini.number(L"Photo", L"Speed", s.photoSpeed, 0.1f, 20.0f);
        s.photoRange = ini.number(L"Photo", L"Range", s.photoRange, 0.0f, 1000.0f);

        s.shadowResolution = ini.integer(L"Quality", L"ShadowResolution", s.shadowResolution, 0, 8192);
        s.blurResolution = ini.integer(L"Quality", L"BlurResolution", s.blurResolution, 0, 4096);
        s.pauseScreenResolution = ini.integer(L"Quality", L"PauseScreenResolution", s.pauseScreenResolution, 0, 2048);
        s.fogDetail = ini.integer(L"Quality", L"FogDetail", s.fogDetail, 0, 100);
        s.anisotropy = ini.integer(L"Quality", L"AnisotropicFiltering", s.anisotropy, 0, 16);

        s.fpsLimit = ini.integer(L"Fixes", L"FPSLimit", s.fpsLimit, -1, 1000);
        if (s.fpsLimit > 0 && s.fpsLimit < 30)
        {
            problems.push_back(L"Fixes.FPSLimit (below 30, raised to 30)");
            s.fpsLimit = 30;
        }
        s.mirrorRoomCap = ini.flag(L"Fixes", L"MirrorRoomCap", s.mirrorRoomCap);
        s.skipIntro = ini.flag(L"Fixes", L"SkipIntro", s.skipIntro);
        s.sh2References = ini.flag(L"Fixes", L"SH2References", s.sh2References);
        s.soundFixes = ini.flag(L"Fixes", L"SoundFixes", s.soundFixes);
        s.textFixes = ini.flag(L"Extras", L"TextFixes", s.textFixes);
        s.wishHouse = ini.flag(L"Extras", L"WishHouse", s.wishHouse);
        s.godMode = ini.flag(L"Extras", L"GodMode", s.godMode);
        s.restoredDialogue = ini.flag(L"Extras", L"RestoredDialogue", s.restoredDialogue);
        s.endingBetaSound = ini.flag(L"Extras", L"EndingBetaSound", s.endingBetaSound);
        s.unmuteAtStart = ini.flag(L"Extras", L"UnmuteAtStart", s.unmuteAtStart);
        s.saveBackups = ini.integer(L"Extras", L"SaveBackups", s.saveBackups, 0, 100);
        s.menuPhoto = ini.flag(L"Extras", L"MenuPhoto", s.menuPhoto);
        s.infinite = ini.flag(L"Extras", L"Infinite", s.infinite);
        s.bypassPassword = ini.flag(L"Extras", L"AnyCostumePassword", s.bypassPassword);
        s.actionLevel = ini.integer(L"Extras", L"ActionLevel", s.actionLevel, 0, 13);
        s.riddleLevel = ini.integer(L"Extras", L"RiddleLevel", s.riddleLevel, 0, 3);
        s.warnConflicts = ini.flag(L"Checks", L"WarnConflicts", s.warnConflicts);
        s.log = ini.flag(L"Log", L"Enabled", s.log);
        s.crashDump = ini.flag(L"Log", L"CrashDump", s.crashDump);
        s.debug = ini.flag(L"Log", L"Debug", s.debug);

        for (const auto& p : ini.problems())
            problems.push_back(p);
        return s;
    }
}
