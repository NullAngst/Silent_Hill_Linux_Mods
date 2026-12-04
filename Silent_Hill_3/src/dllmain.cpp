// sh3_linux.asi: Silent Hill 3 patched to run well on Linux (and Windows).
//
// Loaded from scripts\ by this repo's dinput8.dll, which calls InitializeASI()
// at the game's entry point: every DLL is loaded, no game code has run, and
// no loader lock is held. Everything is installed there, once.

#include <windows.h>

#include <string>
#include <vector>

#include "addresses.hpp"
#include "automap.hpp"
#include "checks.hpp"
#include "config.hpp"
#include "crashlog.hpp"
#include "display.hpp"
#include "extras.hpp"
#include "fixes.hpp"
#include "hook.hpp"
#include "ini.hpp"
#include "log.hpp"
#include "ots.hpp"
#include "pad_extras.hpp"
#include "photo.hpp"
#include "quality.hpp"
#include "restored_audio.hpp"
#include "saves.hpp"
#include "widescreen.hpp"

namespace
{
    bool initialized = false;
}

extern "C" __declspec(dllexport) void WINAPI InitializeASI()
{
    if (initialized)
        return;
    initialized = true;

    const std::wstring folder = logfile::module_folder(reinterpret_cast<const void*>(&InitializeASI));
    std::vector<std::wstring> problems;
    const sh3::Settings settings = sh3::load(folder + L"sh3_linux.ini", problems);
    if (settings.log)
        logfile::open(logfile::game_folder() + L"sh3_linux.log");
    logfile::set_debug(settings.log && settings.debug);

    logfile::line("sh3_linux %s, Silent_Hill_Linux_Mods", MODS_VERSION);
    if (settings.log)
        crashlog::install();
    if (settings.crashDump)
        crashlog::enable_dump(logfile::game_folder() + L"sh3_linux_crash.dmp");
    sh3::log_diagnostics(__builtin_return_address(0));
    for (const auto& p : problems)
        logfile::line("Config: %s", narrow(p).c_str());

    const auto conflicts = sh3::find_conflicts();
    sh3::warn_conflicts(conflicts, settings.warnConflicts);
    if (sh3::other_patch_present(conflicts))
    {
        logfile::line("Another SH3 patch (FusionFix, the Widescreen Fix or Steam006's PC Fix) is installed. "
                      "sh3_linux changes nothing until it is removed; rerun sh3_linux.sh to move it aside.");
        return;
    }

    logfile::line("Finding the game's code:");
    sh3::Addresses addresses;
    if (!sh3::resolve(addresses))
    {
        logfile::line("The frame pacing code was not found, so nothing is installed. Is this a supported sh3.exe?");
        return;
    }

    sh3::restored::install(settings);
    sh3::install_fixes(settings, addresses);
    sh3::display::install(static_cast<sh3::display::Mode>(settings.windowMode), settings.confineCursor, settings.pauseOnFocusLoss, settings.vsync);
    sh3::install_widescreen(settings, addresses);
    sh3::install_quality(settings);
    sh3::install_camera(settings, addresses);
    sh3::install_extras(settings, addresses);
    sh3::install_pad(settings);
    sh3::install_saves(settings);
    sh3::install_photo(settings);
    sh3::install_minimap(settings, addresses);
    logfile::line(hook::apply() ? "Hooks applied" : "FAILED to apply hooks");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(instance);
    return TRUE;
}
