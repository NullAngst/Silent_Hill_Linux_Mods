// Save backups, our own, the same as sh3_linux's and sh4_linux's. The game
// keeps its saves under data\save beside the exe, in subfolders ("Folder 01"
// and so on). A file in there the game wrote to is copied, once the game
// closes it, to data\save\sh2_ots_backup as <path>.<date-time>, where <path>
// is the file's place under data\save with each \ turned into a +, so
// "Folder 01+<file>". The newest Backups copies of each file are kept, older
// ones deleted. Loading a save writes nothing, so it makes no copy.
//
// The game's own file format is untouched, so saves stay compatible with the
// plain game.

#include "saves.hpp"

#include <windows.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "hook.hpp"
#include "log.hpp"

namespace sh2
{
    namespace
    {
        int keep = 10;
        std::string folder;     // exe folder\data\save\, lower case
        constexpr const char* BackupFolder = "sh2_ots_backup";
        struct Open
        {
            std::string path;
            bool written = false;
        };
        std::map<HANDLE, Open> open;
        CRITICAL_SECTION lock;
        decltype(&CreateFileA) realCreateFileA = nullptr;
        decltype(&WriteFile) realWriteFile = nullptr;
        decltype(&CloseHandle) realCloseHandle = nullptr;

        std::string lower(std::string s)
        {
            if (!s.empty())
                CharLowerBuffA(&s[0], static_cast<DWORD>(s.size()));
            return s;
        }

        std::string full_path(const char* name)
        {
            char buffer[MAX_PATH * 2];
            const DWORD n = GetFullPathNameA(name, sizeof(buffer), buffer, nullptr);
            return n && n < sizeof(buffer) ? std::string(buffer, n) : std::string(name);
        }

        std::string directory(const std::string& path)
        {
            const size_t slash = path.find_last_of("\\/");
            return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
        }

        void prune(const std::string& backupDir, const std::string& name)
        {
            std::vector<std::string> copies;
            WIN32_FIND_DATAA found;
            HANDLE find = FindFirstFileA((backupDir + name + ".*").c_str(), &found);
            if (find == INVALID_HANDLE_VALUE)
                return;
            do
            {
                // only <name>.<yyyymmdd-hhmmss>, not the copies of a longer name that starts the same
                const std::string file = found.cFileName;
                if (file.size() == name.size() + 16 && file.find('.', name.size() + 1) == std::string::npos)
                    copies.push_back(file);
            }
            while (FindNextFileA(find, &found));
            FindClose(find);
            std::sort(copies.begin(), copies.end());    // the date-time suffix sorts oldest first
            for (size_t i = 0; i + static_cast<size_t>(keep) < copies.size(); ++i)
                DeleteFileA((backupDir + copies[i]).c_str());
        }

        void back_up(const std::string& path)
        {
            // folder is lower case and path may not be, but they have the same length
            std::string name = path.substr(folder.size());
            for (char& c : name)
            {
                if (c == '\\' || c == '/')
                    c = '+';
            }
            const std::string backupDir = path.substr(0, folder.size()) + BackupFolder + "\\";
            CreateDirectoryA(backupDir.c_str(), nullptr);
            SYSTEMTIME t;
            GetLocalTime(&t);
            char stamp[32];
            wsprintfA(stamp, ".%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            if (CopyFileA(path.c_str(), (backupDir + name + stamp).c_str(), FALSE))
            {
                prune(backupDir, name);
                logfile::line("Saves: backed up %s", name.c_str());
            }
            else
                logfile::line("Saves: backup of %s FAILED (error %lu)", name.c_str(), GetLastError());
        }

        HANDLE WINAPI create_file(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE templ)
        {
            HANDLE h = realCreateFileA(name, access, share, sa, disposition, flags, templ);
            if (h == INVALID_HANDLE_VALUE || !name || !(access & GENERIC_WRITE))
                return h;
            const std::string path = full_path(name);
            const std::string where = lower(directory(path));
            if (where.compare(0, folder.size(), folder) != 0 || where.find(std::string("\\") + BackupFolder + "\\") != std::string::npos)
                return h;
            logfile::debug_line("Saves: the game opened %s for writing", path.c_str());
            EnterCriticalSection(&lock);
            open[h] = { path, false };
            LeaveCriticalSection(&lock);
            return h;
        }

        BOOL WINAPI write_file(HANDLE h, LPCVOID data, DWORD size, LPDWORD written, LPOVERLAPPED overlapped)
        {
            const BOOL result = realWriteFile(h, data, size, written, overlapped);
            if (size)
            {
                EnterCriticalSection(&lock);
                auto it = open.find(h);
                if (it != open.end())
                    it->second.written = true;
                LeaveCriticalSection(&lock);
            }
            return result;
        }

        BOOL WINAPI close_handle(HANDLE h)
        {
            std::string path;
            EnterCriticalSection(&lock);
            auto it = open.find(h);
            if (it != open.end())
            {
                if (it->second.written)
                    path = it->second.path;
                open.erase(it);
            }
            LeaveCriticalSection(&lock);
            const BOOL result = realCloseHandle(h);
            if (!path.empty())
                back_up(path);
            return result;
        }
    }

    void install_saves(const ots::Settings& s)
    {
        if (s.saveBackups <= 0)
        {
            logfile::line("Saves: backups off (Backups = 0)");
            return;
        }
        keep = s.saveBackups;
        char exe[MAX_PATH * 2] = {};
        GetModuleFileNameA(nullptr, exe, sizeof(exe));
        folder = lower(directory(exe) + "data\\save\\");
        InitializeCriticalSection(&lock);
        const bool ok =
            hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "CreateFileA"), reinterpret_cast<void*>(&create_file),
                reinterpret_cast<void**>(&realCreateFileA)) &&
            hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "WriteFile"), reinterpret_cast<void*>(&write_file),
                reinterpret_cast<void**>(&realWriteFile)) &&
            hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "CloseHandle"), reinterpret_cast<void*>(&close_handle),
                reinterpret_cast<void**>(&realCloseHandle));
        logfile::line("Saves: backups %s, keeping %d of each file in data\\save\\%s", ok ? "on" : "NOT SET", keep, BackupFolder);
    }
}
