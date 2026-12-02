#include "config.hpp"

#include "ini.hpp"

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
        s.width = ini.integer(L"Display", L"Width", s.width, 0, 16384);
        s.height = ini.integer(L"Display", L"Height", s.height, 0, 16384);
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
        s.fullscreenImages = ini.flag(L"Display", L"FullscreenImages", s.fullscreenImages);
        s.pauseOnFocusLoss = ini.flag(L"Display", L"PauseOnFocusLoss", s.pauseOnFocusLoss);
        s.confineCursor = ini.flag(L"Display", L"ConfineCursor", s.confineCursor);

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
        s.warnConflicts = ini.flag(L"Checks", L"WarnConflicts", s.warnConflicts);
        s.log = ini.flag(L"Log", L"Enabled", s.log);

        for (const auto& p : ini.problems())
            problems.push_back(p);
        return s;
    }
}
