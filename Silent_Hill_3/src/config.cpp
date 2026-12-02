#include "config.hpp"

#include "ini.hpp"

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

        const int fps = ini.integer(L"Fixes", L"FPSLimit", s.fpsLimit, 30, 60);
        if (fps != 30 && fps != 60)
        {
            problems.push_back(L"Fixes.FPSLimit (only 30 or 60 for now, using 60)");
            s.fpsLimit = 60;
        }
        else
            s.fpsLimit = fps;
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
