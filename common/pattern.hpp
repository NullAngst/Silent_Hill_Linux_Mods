// Byte-pattern scanner for the game executable.
//
// Patterns are written as hex bytes with ? for a wildcard, the same notation
// Hooking.Patterns and SH2EE use: "8B 0D ? ? ? ? 85 C9". Scans are limited
// to one PE section of one module so a match can never land in a heap or in
// another DLL.
#pragma once

#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

namespace pattern
{
    struct Bytes
    {
        std::vector<uint8_t> value;
        std::vector<uint8_t> mask;   // 1 = must match, 0 = wildcard

        bool empty() const { return value.empty(); }
        size_t size() const { return value.size(); }
    };

    // Parses "8B 0D ? ? ? ?". Returns an empty Bytes on a malformed string.
    Bytes parse(const char* text);

    struct Section
    {
        uint8_t* begin = nullptr;
        uint8_t* end = nullptr;
        bool valid() const { return begin && end > begin; }
    };

    // Finds a section by name (".text", ".rdata", ".data") in a loaded module.
    // module = nullptr means the game executable.
    Section section(HMODULE module, const char* name);

    // The whole loaded image, for when a module has no section by that name.
    Section image(HMODULE module);

    // Every match inside the section.
    std::vector<uint8_t*> find_all(const Section& where, const Bytes& what);

    // The match only if there is exactly one, else nullptr.
    uint8_t* find_unique(const Section& where, const Bytes& what);

    // Searches [start - before, start + after) only, clamped to the section,
    // and returns the hit closest to start. This is how SH2EE re-finds an
    // address that moved a little between builds.
    uint8_t* find_near(const Section& where, const Bytes& what, uintptr_t start, size_t before, size_t after);

    // True if the bytes at address match, and the memory is readable.
    bool matches(const void* address, const Bytes& what);

    // True if [address, address + size) is committed, readable memory.
    bool readable(const void* address, size_t size);
}
