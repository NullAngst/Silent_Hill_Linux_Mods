// Plain-text log beside the game executable. One line per call, flushed at
// once so the file is useful after a crash. Does nothing until open().
#pragma once

#include <string>

namespace logfile
{
    // Opens the file fresh; the last run's log is kept as <name>.previous.log.
    // path is UTF-16 since game folders can hold any characters.
    bool open(const std::wstring& path);
    bool is_open();

    // printf-style. Adds a timestamp and a newline.
    void line(const char* format, ...) __attribute__((format(printf, 1, 2)));

    // Debug logging ([Log] Debug = 1): more detail for testing. debug_line()
    // writes only while it is on, marked "debug:". Callers log changes and
    // timings, never every frame, since each line is flushed to disk.
    void set_debug(bool on);
    bool debug();
    void debug_line(const char* format, ...) __attribute__((format(printf, 1, 2)));

    // The game executable's folder, with a trailing backslash.
    std::wstring game_folder();

    // The folder of the module containing address, with a trailing backslash.
    std::wstring module_folder(const void* address);
}
