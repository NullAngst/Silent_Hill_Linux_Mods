#include "checks.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwctype>
#include <string>
#include <vector>

#include "ini.hpp"
#include "input.hpp"
#include "log.hpp"
#include "sha256.hpp"
#include "wine.hpp"

namespace sh4
{
    namespace
    {
        struct KnownExe
        {
            const char* sha256;
            const char* name;
        };

        // Builds this patch was checked against, pattern by pattern
        const KnownExe Known[] =
        {
            { "1f846769ebc68f953bbe29936f9475b6f9facdef19abdeb404cf71c358f26833", "GOG 1.0 v7 (December 2025)" },
        };

        Settings settings;
        Game game;

        std::wstring module_path(HMODULE module)
        {
            wchar_t path[MAX_PATH * 2] = {};
            GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
            return path;
        }

        bool exists(const std::wstring& path)
        {
            return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
        }

        std::string file_sha256(const std::wstring& path)
        {
            HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                return {};
            sha256::Hasher h;
            static char buffer[1 << 16];
            DWORD got = 0;
            while (ReadFile(file, buffer, sizeof(buffer), &got, nullptr) && got > 0)
                h.update(buffer, got);
            CloseHandle(file);
            return h.hex();
        }

        // A DLL's FileDescription and FileVersion from its version resource
        std::string describe(const std::wstring& path)
        {
            // version.dll is loaded here, not imported, so the plugin's import list stays the usual one
            static HMODULE version = LoadLibraryW(L"version.dll");
            using SizeFn = DWORD(WINAPI*)(LPCWSTR, LPDWORD);
            using InfoFn = BOOL(WINAPI*)(LPCWSTR, DWORD, DWORD, LPVOID);
            using QueryFn = BOOL(WINAPI*)(LPCVOID, LPCWSTR, LPVOID*, PUINT);
            static const auto GetFileVersionInfoSizeW = version ? reinterpret_cast<SizeFn>(GetProcAddress(version, "GetFileVersionInfoSizeW")) : nullptr;
            static const auto GetFileVersionInfoW = version ? reinterpret_cast<InfoFn>(GetProcAddress(version, "GetFileVersionInfoW")) : nullptr;
            static const auto VerQueryValueW = version ? reinterpret_cast<QueryFn>(GetProcAddress(version, "VerQueryValueW")) : nullptr;
            if (!GetFileVersionInfoSizeW || !GetFileVersionInfoW || !VerQueryValueW)
                return "no version information";
            DWORD unused = 0;
            const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &unused);
            if (!size)
                return "no version information";
            std::vector<char> data(size);
            if (!GetFileVersionInfoW(path.c_str(), 0, size, data.data()))
                return "no version information";
            struct Translation
            {
                WORD language, codepage;
            }* t = nullptr;
            UINT length = 0;
            if (!VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&t), &length) || !length)
                return "no version information";
            auto value = [&](const wchar_t* name) -> std::string
            {
                wchar_t key[96];
                std::swprintf(key, 96, L"\\StringFileInfo\\%04x%04x\\%ls", t->language, t->codepage, name);
                wchar_t* text = nullptr;
                UINT n = 0;
                if (VerQueryValueW(data.data(), key, reinterpret_cast<void**>(&text), &n) && n)
                    return narrow(text);
                return {};
            };
            return value(L"FileDescription") + " " + value(L"FileVersion");
        }

        std::string where(const wchar_t* dll)
        {
            HMODULE m = GetModuleHandleW(dll);
            if (!m)
                return "not loaded yet";
            const std::wstring path = module_path(m);
            return narrow(path) + " (" + describe(path) + ")";
        }

        // A pad code as the button or stick it names
        std::string pad_code(uint32_t code)
        {
            char out[32];
            const uint32_t kind = code & 0xFF, offset = code >> 8;
            static const char* buttons[] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Back", "Start", "LS", "RS" };
            if (kind == 0x80 && offset >= 0x30 && offset < 0x3C)
                return buttons[offset - 0x30];
            if (kind == 0x80 && offset >= 0x30)
                std::snprintf(out, sizeof(out), "Button %u", offset - 0x30 + 1);
            else if (offset == 0x20 && kind >= 1 && kind <= 4)
            {
                static const char* hats[] = { "D-pad up", "D-pad right", "D-pad down", "D-pad left" };
                return hats[kind - 1];
            }
            else
            {
                const char* axis = offset == 0x00 ? "LS X" : offset == 0x04 ? "LS Y" : offset == 0x08 ? "RS Y" : offset == 0x14 ? "RS X" : "axis";
                std::snprintf(out, sizeof(out), "%s%s", axis, kind == 1 ? "-" : kind == 3 ? "+" : "?");
            }
            return out;
        }

        // ---- While playing ----

        int lastWidth = -1, lastHeight = -1;
        DWORD lastLog = 0;

        void frame()
        {
            if (!game.displayWidth || !game.displayHeight || !game.gameMode || !game.thirdPerson)
                return;
            const int w = *game.displayWidth, h = *game.displayHeight;
            const DWORD now = GetTickCount();
            const bool sizeChanged = w != lastWidth || h != lastHeight;
            const bool due = settings.checkSeconds > 0 && now - lastLog >= DWORD(settings.checkSeconds) * 1000;
            if (!sizeChanged && !due)
                return;
            lastWidth = w, lastHeight = h, lastLog = now;
            const float fov = game.cameraFov ? *game.cameraFov * 180.0f / 3.14159265f : 0.0f;
            logfile::line("Check: game display %dx%d (%.3f:1), camera aspect constant %.4f, camera angle %.1f deg, %s, game mode %d",
                w, h, h ? float(w) / float(h) : 0.0f, game.cameraAspect ? *game.cameraAspect : 0.0f, fov,
                *game.thirdPerson ? "third person" : "first person", *game.gameMode);
        }
    }

    void log_diagnostics(const void* initCaller)
    {
        if (const char* version = wine::version())
        {
            const char* sys = nullptr;
            const char* rel = nullptr;
            wine::host(sys, rel);
            logfile::line("Wine %s on %s %s", version, sys ? sys : "?", rel ? rel : "?");
        }
        else
            logfile::line("Windows (no Wine detected)");

        HMODULE caller = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            static_cast<LPCWSTR>(initCaller), &caller);
        logfile::line("Loaded by: %s", caller ? narrow(module_path(caller)).c_str() : "unknown");

        const std::wstring exe = module_path(nullptr);
        const std::string hash = file_sha256(exe);
        const char* name = nullptr;
        for (const auto& k : Known)
        {
            if (hash == k.sha256)
                name = k.name;
        }
        logfile::line("Game: %s, %s", narrow(exe).c_str(), name ? name : "NOT a build this patch was checked against");
        if (!name)
            logfile::line("  sha256 %s. Missing lookups below switch features off one by one", hash.c_str());

        // GOG's wrappers. d3d8.dll (DirectX 8 to 9) and dshow.dll (the movie player) stay;
        // its dinput8.dll is set aside for our loader and Xidi.
        const std::wstring folder = logfile::game_folder();
        logfile::line("Direct3D 8: %s", where(L"d3d8.dll").c_str());
        const std::string d3d9 = where(L"d3d9.dll");
        // Wine's own DLLs describe themselves as "Wine ..."; DXVK's carry Microsoft's names.
        // (wined3d.dll is loaded either way: GOG's movie player uses DirectDraw.)
        const char* backend = d3d9.find("not loaded") != std::string::npos ? "" :
            d3d9.find("(Wine") != std::string::npos ? ", WineD3D" : ", DXVK or another native d3d9";
        logfile::line("Direct3D 9 under it: %s%s", d3d9.c_str(), backend);
        logfile::line("Movies: %s", where(L"dshow.dll").c_str());
        logfile::line("Sound: %s", where(L"dsound.dll").c_str());
        logfile::line("Xidi: %s", exists(folder + L"Xidi.32.dll") ? "Xidi.32.dll present, pads go through it" :
            "not present: the game sees pads through DirectInput only, with no rumble");
        if (exists(folder + L"goginput.ini"))
            logfile::line("GOG's input wrapper: not in use (sh4_linux.sh keeps its dinput8.dll in _sh4_linux_backup; -u puts it back)");

        const std::wstring dxcfg = folder + L"dxcfg.ini";
        if (exists(dxcfg))
        {
            Ini ini(dxcfg);
            std::string line = "GOG wrapper settings (dxcfg.ini):";
            for (const wchar_t* key : { L"display", L"presentation", L"aspect", L"scaling", L"vsync", L"gamma" })
                line += " " + narrow(key) + "=" + narrow(ini.text(L"general", key));
            for (const wchar_t* key : { L"anisotropic", L"antialiasing" })
                line += " " + narrow(key) + "=" + narrow(ini.text(L"enhancements", key));
            line += " fpslimit=" + narrow(ini.text(L"additional", L"fpslimit"));
            logfile::line("%s", line.c_str());
        }
        else
            logfile::line("GOG wrapper settings: no dxcfg.ini");
    }

    void install_checks(const Settings& s, const Game& g)
    {
        settings = s;
        game = g;
        if (g.padBindings)
        {
            // The analog actions (turn right/left, forward/back, camera right/left/up/down) and the camera-behind button
            std::string line = "Pad bindings: turn " + pad_code(g.padBindings[21]) + "/" + pad_code(g.padBindings[22]) +
                ", move " + pad_code(g.padBindings[23]) + "/" + pad_code(g.padBindings[24]) +
                ", camera " + pad_code(g.padBindings[25]) + "/" + pad_code(g.padBindings[26]) + " " +
                pad_code(g.padBindings[27]) + "/" + pad_code(g.padBindings[28]) +
                ", camera behind " + pad_code(g.padBindings[13]);
            logfile::line("%s", line.c_str());
        }
        input::on_frame(&frame);
        logfile::line("Checks: the display line repeats %s",
            s.checkSeconds > 0 ? ("every " + std::to_string(s.checkSeconds) + " s").c_str() : "only when the size changes");
    }
}
