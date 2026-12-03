// dinput8.dll for Silent Hill 3 and 4: this repo's own plugin loader.
//
// Both games import dinput8.dll, so with dinput8 set to "native, builtin" in
// the bottle Wine loads this file from the game folder first. It does two
// jobs and nothing else:
//
//   1. Loads every scripts\*.asi in name order and calls its InitializeASI(),
//      just before the game's own code starts (at the exe's entry point, so
//      every DLL is ready and nothing runs under the loader lock).
//   2. Hands DirectInput8Create to Xidi.32.dll when it sits beside the exe
//      (Xidi turns XInput pads into the DirectInput device the game reads),
//      or to the system's dinput8.dll when it does not.
//
// Every step is written to LOADER_LOG (sh3_loader.log or sh4_loader.log,
// set by the build) beside the exe.

#include <windows.h>
#include <unknwn.h>

#ifndef LOADER_LOG
#define LOADER_LOG L"sh3_loader.log"
#endif

#include <cstdint>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <string>
#include <vector>

namespace
{
    HMODULE self = nullptr;
    std::wstring gameFolder;     // with a trailing backslash
    FILE* logFile = nullptr;

    uint8_t* entryPoint = nullptr;
    uint8_t savedEntry[5] = {};

    void log(const char* format, ...)
    {
        if (!logFile)
            return;
        SYSTEMTIME t;
        GetLocalTime(&t);
        std::fprintf(logFile, "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        va_list args;
        va_start(args, format);
        std::vfprintf(logFile, format, args);
        va_end(args);
        std::fputc('\n', logFile);
        std::fflush(logFile);
    }

    std::string narrow(const std::wstring& s)
    {
        if (s.empty())
            return {};
        const int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
        std::string out(static_cast<size_t>(n), '\0');
        WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n, nullptr, nullptr);
        return out;
    }

    std::wstring module_path(HMODULE module)
    {
        wchar_t path[MAX_PATH * 2] = {};
        GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
        return path;
    }

    bool write_code(void* address, const void* data, size_t size)
    {
        DWORD old = 0;
        if (!VirtualProtect(address, size, PAGE_EXECUTE_READWRITE, &old))
            return false;
        std::memcpy(address, data, size);
        DWORD unused = 0;
        VirtualProtect(address, size, old, &unused);
        FlushInstructionCache(GetCurrentProcess(), address, size);
        return true;
    }

    void load_plugins()
    {
        const std::wstring scripts = gameFolder + L"scripts\\";
        std::vector<std::wstring> names;
        WIN32_FIND_DATAW found;
        HANDLE search = FindFirstFileW((scripts + L"*.asi").c_str(), &found);
        if (search != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                    names.emplace_back(found.cFileName);
            } while (FindNextFileW(search, &found));
            FindClose(search);
        }
        std::sort(names.begin(), names.end(), [](const std::wstring& a, const std::wstring& b)
        {
            return _wcsicmp(a.c_str(), b.c_str()) < 0;
        });
        if (names.empty())
            log("No plugins in %s", narrow(scripts).c_str());

        for (const auto& name : names)
        {
            const std::wstring path = scripts + name;
            HMODULE plugin = LoadLibraryW(path.c_str());
            if (!plugin)
            {
                log("FAILED to load %s (error %lu)", narrow(name).c_str(), GetLastError());
                continue;
            }
            auto init = reinterpret_cast<void(WINAPI*)()>(GetProcAddress(plugin, "InitializeASI"));
            log("Loaded %s%s", narrow(name).c_str(), init ? ", calling InitializeASI" : " (no InitializeASI)");
            if (init)
                init();
        }
    }

}

// The exe's entry point jumps here once. Puts the entry back and loads the
// plugins; the stub below then carries on into the game.
extern "C" void WINAPI sh3_loader_at_entry()
{
    write_code(entryPoint, savedEntry, sizeof(savedEntry));
    log("Entry point reached, loading plugins");
    load_plugins();
    log("Plugins done, starting the game");
}

extern "C" {
uint8_t* sh3_loader_entry = nullptr;
}

// Keeps every register and flag as the system left them for the entry point,
// then jumps to it.
extern "C" __attribute__((naked)) void sh3_loader_entry_stub()
{
    asm volatile(
        "pushal\n\t"
        "pushfl\n\t"
        "call _sh3_loader_at_entry@0\n\t"
        "popfl\n\t"
        "popal\n\t"
        "jmp *_sh3_loader_entry\n\t");
}

namespace
{
    bool hook_entry_point()
    {
        auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        entryPoint = base + nt->OptionalHeader.AddressOfEntryPoint;
        sh3_loader_entry = entryPoint;
        std::memcpy(savedEntry, entryPoint, sizeof(savedEntry));
        uint8_t jump[5] = { 0xE9 };
        const int32_t rel = static_cast<int32_t>(reinterpret_cast<intptr_t>(&sh3_loader_entry_stub) -
            (reinterpret_cast<intptr_t>(entryPoint) + 5));
        std::memcpy(jump + 1, &rel, sizeof(rel));
        return write_code(entryPoint, jump, sizeof(jump));
    }

    // Where DirectInput really comes from
    HMODULE input = nullptr;
    const char* inputPrefix = "";

    HMODULE input_module()
    {
        if (input)
            return input;
        const std::wstring xidi = gameFolder + L"Xidi.32.dll";
        if (GetFileAttributesW(xidi.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            input = LoadLibraryW(xidi.c_str());
            if (input && GetProcAddress(input, "dinput8_DirectInput8Create"))
            {
                inputPrefix = "dinput8_";
                log("DirectInput: Xidi.32.dll");
                return input;
            }
            log("Xidi.32.dll is there but could not be used (error %lu); falling back to the system dinput8", GetLastError());
            if (input)
                FreeLibrary(input);
            input = nullptr;
        }
        wchar_t system[MAX_PATH] = {};
        GetSystemDirectoryW(system, MAX_PATH);
        const std::wstring path = std::wstring(system) + L"\\dinput8.dll";
        input = LoadLibraryW(path.c_str());
        inputPrefix = "";
        log(input ? "DirectInput: %s" : "FAILED to load %s", narrow(path).c_str());
        return input;
    }

    FARPROC input_function(const char* name)
    {
        HMODULE m = input_module();
        if (!m)
            return nullptr;
        const std::string full = std::string(inputPrefix) + name;
        return GetProcAddress(m, full.c_str());
    }
}

extern "C" HRESULT WINAPI proxy_DirectInput8Create(HINSTANCE instance, DWORD version, REFIID iid, LPVOID* out, LPUNKNOWN outer)
{
    using Fn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
    auto real = reinterpret_cast<Fn>(input_function("DirectInput8Create"));
    if (!real)
        return E_FAIL;
    return real(instance, version, iid, out, outer);
}

extern "C" HRESULT WINAPI proxy_DllCanUnloadNow()
{
    auto real = reinterpret_cast<HRESULT(WINAPI*)()>(input_function("DllCanUnloadNow"));
    return real ? real() : S_FALSE;
}

extern "C" HRESULT WINAPI proxy_DllGetClassObject(REFCLSID clsid, REFIID iid, LPVOID* out)
{
    auto real = reinterpret_cast<HRESULT(WINAPI*)(REFCLSID, REFIID, LPVOID*)>(input_function("DllGetClassObject"));
    return real ? real(clsid, iid, out) : CLASS_E_CLASSNOTAVAILABLE;
}

extern "C" HRESULT WINAPI proxy_DllRegisterServer()
{
    auto real = reinterpret_cast<HRESULT(WINAPI*)()>(input_function("DllRegisterServer"));
    return real ? real() : E_FAIL;
}

extern "C" HRESULT WINAPI proxy_DllUnregisterServer()
{
    auto real = reinterpret_cast<HRESULT(WINAPI*)()>(input_function("DllUnregisterServer"));
    return real ? real() : E_FAIL;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    self = instance;
    DisableThreadLibraryCalls(instance);

    gameFolder = module_path(nullptr);
    gameFolder.erase(gameFolder.find_last_of(L"\\/") + 1);
    logFile = _wfopen((gameFolder + LOADER_LOG).c_str(), L"w");
    log("Silent_Hill_Linux_Mods loader %s", MODS_VERSION);
    log("Loader: %s", narrow(module_path(self)).c_str());
    log("Game: %s", narrow(module_path(nullptr)).c_str());

    if (!hook_entry_point())
        log("FAILED to hook the entry point (error %lu): no plugins will load", GetLastError());
    return TRUE;
}
