// sh4_linux.asi: Silent Hill 4 (GOG) patched for Linux (and Windows):
// analog sticks, rumble through Xidi, an over-the-shoulder camera outside
// the apartment, photo mode, save backups, and the log lines the in-game
// checks need.
//
// Loaded from scripts\ by this repo's dinput8.dll, which calls InitializeASI()
// at the game's entry point: every DLL is loaded, no game code has run, and
// no loader lock is held. Everything is installed there, once.

#include <windows.h>

#include <string>
#include <vector>

#include "checks.hpp"
#include "config.hpp"
#include "crashlog.hpp"
#include "display.hpp"
#include "game.hpp"
#include "hook.hpp"
#include "ini.hpp"
#include "input.hpp"
#include "log.hpp"
#include "ots.hpp"
#include "automap.hpp"
#include "photo.hpp"
#include "registry.hpp"
#include "saves.hpp"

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
    const sh4::Settings settings = sh4::load(folder + L"sh4_linux.ini", problems);
    if (settings.log)
        logfile::open(logfile::game_folder() + L"sh4_linux.log");
    logfile::set_debug(settings.log && settings.debug);

    logfile::line("sh4_linux %s, Silent_Hill_Linux_Mods", MODS_VERSION);
    if (settings.log)
        crashlog::install();
    if (settings.crashDump)
        crashlog::enable_dump(logfile::game_folder() + L"sh4_linux_crash.dmp");
    sh4::log_diagnostics(__builtin_return_address(0));
    if (logfile::debug())
        logfile::line("Debug logging on ([Log] Debug = 1)");
    for (const auto& p : problems)
        logfile::line("Config: %s", narrow(p).c_str());

    sh4::install_registry();
    sh4::install_saves(settings);

    logfile::line("Finding the game's code:");
    sh4::Game game;
    const int missing = sh4::resolve(game);
    if (missing)
        logfile::line("%d lookup(s) not found; the features that need them stay off", missing);

    sh4::install_checks(settings, game);
    sh4::input::install(settings, game);
    sh4::display::install();
    sh4::install_camera(settings, game);
    sh4::install_photo(settings, game);
    sh4::install_minimap(settings, game);
    logfile::line(hook::apply() ? "Hooks applied" : "FAILED to apply hooks");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(instance);
    return TRUE;
}
