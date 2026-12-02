#include "wine.hpp"

#include <windows.h>

namespace wine
{
    const char* version()
    {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll)
            return nullptr;
        using Fn = const char*(__cdecl*)();
        auto fn = reinterpret_cast<Fn>(GetProcAddress(ntdll, "wine_get_version"));
        return fn ? fn() : nullptr;
    }

    void host(const char*& sysname, const char*& release)
    {
        sysname = nullptr;
        release = nullptr;
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll)
            return;
        using Fn = void(__cdecl*)(const char**, const char**);
        auto fn = reinterpret_cast<Fn>(GetProcAddress(ntdll, "wine_get_host_version"));
        if (fn)
            fn(&sysname, &release);
    }
}
