// Save backups, our own. The game reads data.sys (its system save) from the
// save folder at start; that tells us where the saves are. Every file the game
// then opens for writing in that folder is copied, once the game closes it, to
// sh3_linux_backup inside the save folder as <name>.<date-time>. The newest
// SaveBackups copies of each file are kept, older ones deleted.
//
// The game's own file format and encryption are untouched, so saves stay
// compatible with the plain game and with any other patch.

#include "saves.hpp"

#include <windows.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "hook.hpp"
#include "log.hpp"

namespace sh3
{
    namespace
    {
        int keep = 10;
        std::string folder;     // the save folder, with a trailing backslash, lower case
        std::string folderReal; // as the game spelled it
        std::map<HANDLE, std::string> writing;
        CRITICAL_SECTION lock;
        decltype(&CreateFileA) realCreateFileA = nullptr;
        decltype(&CloseHandle) realCloseHandle = nullptr;
        bool loggedFolder = false;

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
            const std::string dir = directory(path);
            const std::string name = path.substr(dir.size());
            const std::string backupDir = dir + "sh3_linux_backup\\";
            CreateDirectoryA(backupDir.c_str(), nullptr);
            SYSTEMTIME t;
            GetLocalTime(&t);
            char stamp[32];
            wsprintfA(stamp, ".%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            const std::string target = backupDir + name + stamp;
            if (CopyFileA(path.c_str(), target.c_str(), FALSE))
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
            if (h == INVALID_HANDLE_VALUE || !name)
                return h;
            const std::string path = full_path(name);
            const std::string low = lower(path);
            EnterCriticalSection(&lock);
            if (folder.empty() && low.size() > 9 && low.compare(low.size() - 9, 9, "\\data.sys") == 0)
            {
                folder = lower(directory(path));
                folderReal = directory(path);
                if (!loggedFolder)
                {
                    loggedFolder = true;
                    logfile::line("Saves: save folder is %s, backups go to its sh3_linux_backup folder", folderReal.c_str());
                }
            }
            if ((access & GENERIC_WRITE) && !folder.empty() && lower(directory(path)) == folder)
                writing[h] = path;
            LeaveCriticalSection(&lock);
            return h;
        }

        BOOL WINAPI close_handle(HANDLE h)
        {
            std::string path;
            EnterCriticalSection(&lock);
            auto it = writing.find(h);
            if (it != writing.end())
            {
                path = it->second;
                writing.erase(it);
            }
            LeaveCriticalSection(&lock);
            const BOOL result = realCloseHandle(h);
            if (!path.empty())
                back_up(path);
            return result;
        }
    }

    void install_saves(const Settings& s)
    {
        if (s.saveBackups <= 0)
        {
            logfile::line("Saves: backups off (SaveBackups = 0)");
            return;
        }
        keep = s.saveBackups;
        InitializeCriticalSection(&lock);
        const bool ok = hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "CreateFileA"), reinterpret_cast<void*>(&create_file),
                            reinterpret_cast<void**>(&realCreateFileA)) &&
            hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "CloseHandle"), reinterpret_cast<void*>(&close_handle),
                reinterpret_cast<void**>(&realCloseHandle));
        logfile::line("Saves: backups %s, keeping %d of each file", ok ? "on" : "NOT SET", keep);
    }
}
