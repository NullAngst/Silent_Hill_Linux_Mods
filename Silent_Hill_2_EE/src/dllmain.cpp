// sh2_ots.asi: over-the-shoulder camera for Silent Hill 2 Enhanced Edition.
//
// SH2EE's own ASI loader (d3d8.dll, [Plugins] LoadPlugins = 1) loads this file
// from the game folder and then calls the exported InitializeASI(). DllMain
// only remembers the module handle; everything else happens in
// InitializeASI(), once, before the game loop starts.

#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

#include "addresses.hpp"
#include "automap.hpp"
#include "config.hpp"
#include "display.hpp"
#include "ini.hpp"
#include "log.hpp"
#include "ots.hpp"
#include "photo.hpp"
#include "saves.hpp"
#include "wine.hpp"

namespace
{
    HMODULE self = nullptr;
    bool initialized = false;

    std::wstring module_path(HMODULE module)
    {
        wchar_t path[MAX_PATH * 2] = {};
        GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
        return path;
    }

    // SH2EE's d3d8.dll carries "sh2-enhce" and "Silent Hill 2: Enhanced
    // Edition" in its version resource. Read the resource straight from the
    // loaded module so only kernel32 is needed.
    bool resource_mentions(HMODULE module, const wchar_t* text)
    {
        HRSRC info = FindResourceW(module, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(16));   // RT_VERSION
        if (!info)
            return false;
        HGLOBAL loaded = LoadResource(module, info);
        const DWORD size = SizeofResource(module, info);
        auto data = static_cast<const uint8_t*>(LockResource(loaded));
        if (!data || size < 2)
            return false;
        const size_t needle = std::wcslen(text) * sizeof(wchar_t);
        for (DWORD i = 0; i + needle <= size; i += 2)
        {
            if (std::memcmp(data + i, text, needle) == 0)
                return true;
        }
        return false;
    }

    HMODULE find_sh2ee()
    {
        HMODULE d3d8 = GetModuleHandleW(L"d3d8.dll");
        if (!d3d8)
            return nullptr;
        if (resource_mentions(d3d8, L"sh2-enhce") || resource_mentions(d3d8, L"Silent Hill 2: Enhanced Edition"))
            return d3d8;
        return nullptr;
    }

    std::string caller_module(const void* address)
    {
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                static_cast<LPCWSTR>(address), &module))
            return "unknown";
        return narrow(module_path(module));
    }
}

extern "C" __declspec(dllexport) void WINAPI InitializeASI()
{
    if (initialized)
        return;
    initialized = true;

    const std::wstring folder = logfile::module_folder(reinterpret_cast<const void*>(&InitializeASI));
    std::vector<std::wstring> problems;
    const ots::Settings settings = ots::load(folder + L"sh2_ots.ini", problems);

    if (settings.log)
        logfile::open(logfile::game_folder() + L"sh2_ots.log");
    logfile::set_debug(settings.log && settings.debug);

    logfile::line("sh2_ots %s, Silent_Hill_Linux_Mods", MODS_VERSION);
    logfile::line("Plugin: %s", narrow(module_path(self)).c_str());
    logfile::line("Called from: %s", caller_module(__builtin_return_address(0)).c_str());
    if (const char* wineVersion = wine::version())
    {
        const char* sys = nullptr;
        const char* rel = nullptr;
        wine::host(sys, rel);
        logfile::line("Wine %s on %s %s", wineVersion, sys ? sys : "?", rel ? rel : "?");
    }
    else
        logfile::line("Windows (no Wine detected)");
    for (const auto& p : problems)
        logfile::line("Config: %s", narrow(p).c_str());

    HMODULE sh2ee = find_sh2ee();
    if (!sh2ee)
    {
        logfile::line("SH2EE's d3d8.dll is not loaded, so nothing is installed. "
                      "This plugin must be loaded by SH2EE (LoadPlugins = 1 in d3d8.ini), not by another ASI loader.");
        return;
    }
    logfile::line("SH2EE: %s", narrow(module_path(sh2ee)).c_str());

    const sh2::Version version = sh2::detect_version();
    logfile::line("Game executable: %s", sh2::version_name(version));
    if (version == sh2::Version::Unknown)
    {
        logfile::line("Unknown sh2pc.exe, so nothing is installed. Supported: v1.0, v1.1, Director's Cut.");
        return;
    }

    if (logfile::debug())
        logfile::line("Debug logging on ([Log] Debug = 1)");
    logfile::line("Resolving addresses:");
    sh2::resolve_all(version);
    sh2::install_saves(settings);
    if (!ots::install(settings))
    {
        logfile::line("Minimap and photo mode: NOT AVAILABLE, they run from the camera's frame hook");
        return;
    }
    ots::on_frame(&sh2::display::poll);
    sh2::install_minimap(settings);
    sh2::install_photo(settings);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        self = instance;
        DisableThreadLibraryCalls(instance);
    }
    else if (reason == DLL_PROCESS_DETACH && !reserved)
    {
        // Unloaded while the game keeps running: put back what we changed.
        // At process exit (reserved != nullptr) the memory goes away anyway.
        ots::shutdown();
    }
    return TRUE;
}
