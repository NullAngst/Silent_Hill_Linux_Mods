// The game refuses to start ("The game is not properly installed") without
// HKLM\SOFTWARE\Konami\SILENT HILL 4\1.00.000, which GOG's installer writes.
// A copy of the game folder in a new bottle or a Steam prefix has no such
// key, so when it is missing the patch answers for it: the install and movie
// paths are the game's own folder, the language is English, and the safe
// mode flag writes are accepted and dropped. A key that exists is used as is.
//
// Follows ThirteenAG's SilentHill4.FusionFix (System.ixx, GPL-3.0).

#include "registry.hpp"

#include <windows.h>

#include <cstring>
#include <string>

#include "hook.hpp"
#include "log.hpp"

namespace sh4
{
    namespace
    {
        constexpr const char* InstallKey = "SOFTWARE\\Konami\\SILENT HILL 4\\1.00.000";

        HKEY portable_key()
        {
            static uint8_t key;
            return reinterpret_cast<HKEY>(&key);
        }

        std::string game_folder()
        {
            char path[MAX_PATH * 2] = {};
            GetModuleFileNameA(nullptr, path, sizeof(path));
            std::string folder = path;
            folder.erase(folder.find_last_of("\\/"));
            return folder;
        }

        using OpenFn = LSTATUS(WINAPI*)(HKEY, LPCSTR, PHKEY);
        using QueryFn = LSTATUS(WINAPI*)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
        using SetFn = LSTATUS(WINAPI*)(HKEY, LPCSTR, DWORD, DWORD, const BYTE*, DWORD);
        using DeleteFn = LSTATUS(WINAPI*)(HKEY, LPCSTR);
        using CloseFn = LSTATUS(WINAPI*)(HKEY);
        // Set from advapi32 before any slot is patched (looked up, not
        // imported, so the plugin's import list stays the usual one)
        OpenFn realOpen = nullptr;
        QueryFn realQuery = nullptr;
        SetFn realSet = nullptr;
        DeleteFn realDelete = nullptr;
        CloseFn realClose = nullptr;
        bool announced = false;

        LSTATUS WINAPI reg_open(HKEY root, LPCSTR path, PHKEY out)
        {
            const LSTATUS result = realOpen(root, path, out);
            if (result == ERROR_SUCCESS || root != HKEY_LOCAL_MACHINE || !path || _stricmp(path, InstallKey) != 0 || !out)
                return result;
            if (!announced)
            {
                announced = true;
                logfile::line("Registry: no install key (a copied game folder); answering it from the game folder");
            }
            *out = portable_key();
            return ERROR_SUCCESS;
        }

        LSTATUS WINAPI reg_query(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
        {
            if (key != portable_key())
                return realQuery(key, name, reserved, type, data, size);
            if (reserved || !name || !size)
                return ERROR_INVALID_PARAMETER;
            std::string value;
            if (_stricmp(name, "Movie Install") == 0 || _stricmp(name, "Install Path") == 0)
                value = game_folder();
            else if (_stricmp(name, "Install Language") == 0)
                value = "English";
            else
                return ERROR_FILE_NOT_FOUND;
            const DWORD bytes = static_cast<DWORD>(value.size() + 1);
            const DWORD capacity = data ? *size : 0;
            *size = bytes;
            if (type)
                *type = REG_SZ;
            if (data && capacity < bytes)
                return ERROR_MORE_DATA;
            if (data)
                std::memcpy(data, value.c_str(), bytes);
            return ERROR_SUCCESS;
        }

        LSTATUS WINAPI reg_set(HKEY key, LPCSTR name, DWORD reserved, DWORD type, const BYTE* data, DWORD size)
        {
            if (key != portable_key())
                return realSet(key, name, reserved, type, data, size);
            return ERROR_SUCCESS;
        }

        LSTATUS WINAPI reg_delete(HKEY key, LPCSTR name)
        {
            if (key != portable_key())
                return realDelete(key, name);
            return ERROR_SUCCESS;
        }

        LSTATUS WINAPI reg_close(HKEY key)
        {
            if (key == portable_key())
                return ERROR_SUCCESS;
            return realClose(key);
        }

        template<class F>
        bool slot(const char* name, F detour, F& original)
        {
            void* old = nullptr;
            if (!hook::patch_slot(hook::iat_slot(nullptr, "advapi32.dll", name), reinterpret_cast<void*>(detour), &old))
                return false;
            original = reinterpret_cast<F>(old);
            return true;
        }
    }

    void install_registry()
    {
        HMODULE advapi = LoadLibraryW(L"advapi32.dll");
        if (!advapi)
        {
            logfile::line("Registry: NOT HOOKED (advapi32 did not load)");
            return;
        }
        realOpen = reinterpret_cast<OpenFn>(GetProcAddress(advapi, "RegOpenKeyA"));
        realQuery = reinterpret_cast<QueryFn>(GetProcAddress(advapi, "RegQueryValueExA"));
        realSet = reinterpret_cast<SetFn>(GetProcAddress(advapi, "RegSetValueExA"));
        realDelete = reinterpret_cast<DeleteFn>(GetProcAddress(advapi, "RegDeleteValueA"));
        realClose = reinterpret_cast<CloseFn>(GetProcAddress(advapi, "RegCloseKey"));
        if (!realOpen || !realQuery || !realSet || !realDelete || !realClose)
        {
            logfile::line("Registry: NOT HOOKED (advapi32 lacks a function)");
            return;
        }
        const bool ok = slot("RegOpenKeyA", &reg_open, realOpen) && slot("RegQueryValueExA", &reg_query, realQuery) &&
            slot("RegSetValueExA", &reg_set, realSet) && slot("RegDeleteValueA", &reg_delete, realDelete) &&
            slot("RegCloseKey", &reg_close, realClose);
        logfile::line(ok ? "Registry: the install key is answered if it is missing" : "Registry: NOT HOOKED (the game needs GOG's install key)");
    }
}
