#include "log.hpp"

#include <windows.h>
#include <cstdarg>
#include <cstdio>

namespace logfile
{
    namespace
    {
        HANDLE file = INVALID_HANDLE_VALUE;
        CRITICAL_SECTION lock;
        bool lockReady = false;

        std::wstring folder_of(const std::wstring& path)
        {
            const auto slash = path.find_last_of(L"\\/");
            return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash + 1);
        }
    }

    bool open(const std::wstring& path)
    {
        if (!lockReady)
        {
            InitializeCriticalSection(&lock);
            lockReady = true;
        }
        if (file != INVALID_HANDLE_VALUE)
            return true;
        // Keep the last run's log as <name>.previous.log, so a crash is not
        // lost when the game is started again right after it
        std::wstring previous = path;
        const auto dot = previous.find_last_of(L'.');
        previous = (dot == std::wstring::npos ? previous : previous.substr(0, dot)) + L".previous.log";
        MoveFileExW(path.c_str(), previous.c_str(), MOVEFILE_REPLACE_EXISTING);
        file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        return file != INVALID_HANDLE_VALUE;
    }

    bool is_open()
    {
        return file != INVALID_HANDLE_VALUE;
    }

    namespace
    {
        bool debugOn = false;

        void write_line(const char* prefix, const char* format, va_list args)
        {
            if (file == INVALID_HANDLE_VALUE)
                return;

            char text[1024];
            SYSTEMTIME now;
            GetLocalTime(&now);
            int used = std::snprintf(text, sizeof(text), "%02u:%02u:%02u.%03u  ",
                now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
            if (used < 0)
                return;
            used += std::snprintf(text + used, sizeof(text) - static_cast<size_t>(used), "%s", prefix);

            const int body = std::vsnprintf(text + used, sizeof(text) - static_cast<size_t>(used) - 2, format, args);
            if (body < 0)
                return;
            used += body;
            if (used > static_cast<int>(sizeof(text)) - 3)
                used = static_cast<int>(sizeof(text)) - 3;
            text[used++] = '\r';
            text[used++] = '\n';

            EnterCriticalSection(&lock);
            DWORD written = 0;
            WriteFile(file, text, static_cast<DWORD>(used), &written, nullptr);
            FlushFileBuffers(file);
            LeaveCriticalSection(&lock);
        }
    }

    void line(const char* format, ...)
    {
        va_list args;
        va_start(args, format);
        write_line("", format, args);
        va_end(args);
    }

    void set_debug(bool on)
    {
        debugOn = on;
    }

    bool debug()
    {
        return debugOn;
    }

    void debug_line(const char* format, ...)
    {
        if (!debugOn)
            return;
        va_list args;
        va_start(args, format);
        write_line("debug: ", format, args);
        va_end(args);
    }

    std::wstring game_folder()
    {
        wchar_t path[MAX_PATH * 2] = {};
        GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        return folder_of(path);
    }

    std::wstring module_folder(const void* address)
    {
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                static_cast<LPCWSTR>(address), &module))
            return game_folder();
        wchar_t path[MAX_PATH * 2] = {};
        GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
        return folder_of(path);
    }
}
