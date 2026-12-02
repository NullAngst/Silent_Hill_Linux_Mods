// Wine detection, for the log line only.
//
// Rule: never change behavior based on this unless a measured bug needs it,
// and then the branch carries a comment naming the bug.
#pragma once

namespace wine
{
    // "9.0" etc. under Wine, nullptr on Windows.
    const char* version();

    // Host system name and release under Wine ("Linux", "6.12.1"), or nullptrs.
    void host(const char*& sysname, const char*& release);
}
