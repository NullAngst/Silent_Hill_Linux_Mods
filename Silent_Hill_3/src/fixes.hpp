// The fixes that make the PC port behave, applied once at start.
#pragma once

#include "addresses.hpp"
#include "config.hpp"

namespace sh3
{
    // Queues hooks and writes patches. The caller runs hook::apply() after.
    void install_fixes(const Settings& s, const Addresses& a);
}
