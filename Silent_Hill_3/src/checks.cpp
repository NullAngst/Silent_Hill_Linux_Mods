#include "checks.hpp"

#include <windows.h>

#include <algorithm>
#include <cwctype>

#include "ini.hpp"
#include "log.hpp"
#include "sha256.hpp"
#include "wine.hpp"

namespace sh3
{
    namespace
    {
        struct KnownExe
        {
            const char* sha256;
            const char* name;
        };

        // sh3.exe builds this patch was checked against, pattern by pattern
        const KnownExe Known[] =
        {
            { "a51f956bd5be21fd704c4d19cf0674a175d002081da43b1d377be83226c36e5e", "PC 1.0, the no-DVD exe most installs use" },
        };

        std::wstring module_path(HMODULE module)
        {
            wchar_t path[MAX_PATH * 2] = {};
            GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
            return path;
        }

        std::wstring lower(std::wstring s)
        {
            for (auto& c : s)
                c = static_cast<wchar_t>(std::towlower(c));
            return s;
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

        std::wstring state_path()
        {
            return logfile::module_folder(reinterpret_cast<const void*>(&find_conflicts)) + L"sh3_linux_state.ini";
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

        // Which Direct3D 8 is in use. Wine's own d3d8 sits on wined3d; DXVK's
        // d3d8 sits on DXVK's d3d9 and never loads wined3d.
        if (HMODULE d3d8 = GetModuleHandleW(L"d3d8.dll"))
        {
            const std::wstring path = module_path(d3d8);
            const std::wstring game = logfile::game_folder();
            const char* kind = "unknown";
            if (lower(path).rfind(lower(game), 0) == 0)
                kind = "a wrapper in the game folder (Steam006's d3d8.dll?)";
            else if (GetModuleHandleW(L"wined3d.dll"))
                kind = "WineD3D (OpenGL or Vulkan through wined3d)";
            else if (GetModuleHandleW(L"d3d9.dll") && wine::version())
                kind = "DXVK (d3d8 over DXVK's d3d9, Vulkan)";
            else if (!wine::version())
                kind = "Windows' own";
            logfile::line("Direct3D 8: %s, %s", narrow(path).c_str(), kind);
        }
        else
            logfile::line("Direct3D 8: not loaded yet");

        const std::wstring xidi = logfile::game_folder() + L"Xidi.32.dll";
        logfile::line("Xidi: %s", exists(xidi) ? "Xidi.32.dll present, pads go through it" : "not present, the game sees pads through DirectInput only");

        const std::wstring exe = module_path(nullptr);
        const std::string hash = file_sha256(exe);
        const char* name = nullptr;
        for (const auto& k : Known)
        {
            if (hash == k.sha256)
                name = k.name;
        }
        logfile::line("sh3.exe SHA-256 %s (%s)", hash.empty() ? "unreadable" : hash.c_str(),
            name ? name : "not a build this patch was checked against; patterns decide what works");
    }

    std::vector<std::wstring> find_conflicts()
    {
        const std::wstring game = logfile::game_folder();
        std::vector<std::wstring> found;
        auto check = [&](const std::wstring& relative)
        {
            if (exists(game + relative))
                found.push_back(relative);
        };

        // Steam006's PC Fix
        for (const wchar_t* f : { L"Silent_Hill_3_PC_Fix.dll", L"d3d8.dll", L"d3d8R.dll", L"d3d9on12.dll", L"dxbcSigner.dll" })
            check(f);
        // sh3proxy and older wrappers
        check(L"sh3proxy.ini");
        check(L"sh3proxy.dll");
        // FusionFix and the Widescreen Fix it replaced patch the same code
        for (const wchar_t* f : { L"SilentHill3.FusionFix.asi", L"SilentHill3.WidescreenFix.asi" })
        {
            check(f);
            check(std::wstring(L"scripts\\") + f);
        }
        // Other DLL loaders or wrappers that load instead of Wine's own
        for (const wchar_t* f : { L"dsound.dll", L"winmm.dll", L"version.dll", L"d3d9.dll", L"dinput.dll", L"ddraw.dll",
                                  L"wininet.dll", L"winhttp.dll", L"vorbisFile.dll", L"msacm32.dll", L"msvfw32.dll", L"xlive.dll" })
            check(f);
        return found;
    }

    bool other_patch_present(const std::vector<std::wstring>& found)
    {
        for (const auto& f : found)
        {
            const std::wstring l = lower(f);
            if (l.find(L"fusionfix") != std::wstring::npos || l.find(L"widescreenfix") != std::wstring::npos ||
                l.find(L"silent_hill_3_pc_fix") != std::wstring::npos)
                return true;
        }
        return GetModuleHandleW(L"Silent_Hill_3_PC_Fix.dll") != nullptr;
    }

    void warn_conflicts(const std::vector<std::wstring>& found, bool messageBox)
    {
        if (found.empty())
        {
            logfile::line("Conflicts: none");
            WritePrivateProfileStringW(L"Conflicts", L"Warned", nullptr, state_path().c_str());
            return;
        }
        std::wstring list;
        for (const auto& f : found)
        {
            logfile::line("Conflict: %s", narrow(f).c_str());
            list += (list.empty() ? L"" : L", ") + f;
        }
        if (!messageBox)
            return;

        const std::wstring state = state_path();
        wchar_t warned[4096] = {};
        GetPrivateProfileStringW(L"Conflicts", L"Warned", L"", warned, 4096, state.c_str());
        if (list == warned)
        {
            logfile::line("Conflicts: same files as last time, no message box");
            return;
        }
        WritePrivateProfileStringW(L"Conflicts", L"Warned", list.c_str(), state.c_str());

        std::wstring text = L"These files in the Silent Hill 3 folder come from other patches or DLL loaders "
                            L"and can clash with sh3_linux:\n\n";
        for (const auto& f : found)
            text += L"    " + f + L"\n";
        text += L"\nRerun sh3_linux.sh to move them into a backup folder, or move them out by hand. "
                L"If FusionFix or Steam006's fix is among them, sh3_linux stays off until they are gone.\n\n"
                L"This message shows once for this list. Details are in sh3_linux.log.";
        MessageBoxW(nullptr, text.c_str(), L"sh3_linux", MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
    }
}
