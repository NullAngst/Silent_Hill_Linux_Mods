// Writes what crashed into the plugin's log: the exception, the module and
// offset it happened in, the registers, and the return addresses found on the
// stack, each with its module. Enough to tell which DLL to look at without a
// debugger, a minidump or a terminal.
#pragma once

#include <string>

namespace crashlog
{
    // Installs a vectored exception handler. It only logs and never handles
    // anything, so the game, Wine and other DLLs see every exception as before.
    void install();

    // Also writes a minidump to path when the game crashes for good (an
    // exception nothing handled). Readable with WinDbg or Wine's winedbg.
    void enable_dump(const std::wstring& path);
}
