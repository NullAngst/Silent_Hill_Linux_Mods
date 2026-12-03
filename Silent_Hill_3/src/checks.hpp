// What the log says about the setup, and the one-time conflict warning.
#pragma once

#include <string>
#include <vector>

namespace sh3
{
    // Wine version, the Direct3D 8 path in use, the loader, Xidi and the
    // sh3.exe SHA-256, one log line each.
    void log_diagnostics(const void* initCaller);

    // Files from other SH3 patches or other DLL loaders in the game folder.
    std::vector<std::wstring> find_conflicts();

    // Logs them, and shows one message box naming them unless the same list
    // was already shown before (remembered in sh3_linux_state.ini).
    void warn_conflicts(const std::vector<std::wstring>& found, bool messageBox);

    // True when another patch of the same code is loaded or about to load
    // (FusionFix, the old Widescreen Fix, Steam006's PC Fix). The patch then
    // stays off: two plugins patching the same bytes crash the game.
    bool other_patch_present(const std::vector<std::wstring>& found);
}
