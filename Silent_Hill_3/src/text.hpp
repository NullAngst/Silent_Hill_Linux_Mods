#pragma once

// English message text fixes: typos, the missing sewer line and the Wish
// House name. The game keeps the current message files in two buffers; each
// file is recognised by its size and hash, so only the original English files
// are ever touched, and rebuilt in memory with its offset table redone, which
// lets a fix change the length of a line. Pure logic, no Windows calls, so the
// tests run it on Linux.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sh3::text
{
    enum Group : unsigned
    {
        Typos = 1,
        WishHouse = 2,
    };

    struct Known
    {
        uint16_t index; // entry in data/msg.arc
        uint16_t size;
        uint16_t count; // messages, the file's first word
        uint32_t hash;  // FNV-1a of the whole file
        const char* name;
    };

    struct Edit
    {
        int16_t file;    // msg.arc entry, -1 for every known file
        int16_t message; // message number, -1 for any
        Group group;
        const char* find;
        const char* replace;
    };

    // The game's encoding: space 0, lowercase as ASCII capitals, capitals
    // 0x20 lower, digits 0x10 up, '/' a line break (FF FD)
    std::vector<uint8_t> encode(const char* s);
    uint32_t fnv1a(const uint8_t* data, size_t size);

    // Rebuilds a message file with the edits for `file` in `groups`. Returns
    // the number of replacements, or -1 if the file does not parse; `out` is
    // the new file. With no replacements `out` equals the input.
    int rebuild(const uint8_t* in, size_t size, int file, unsigned groups, std::vector<uint8_t>& out,
        const Edit* edits, size_t editCount);

    // The built-in tables
    const Known* known(size_t& count);
    const Edit* edits(size_t& count);

    // If `buffer` holds an original English file, rewrites it in place (as
    // long as the result fits in `capacity`) and returns that file, with the
    // number of replacements; otherwise nullptr.
    const Known* fix_buffer(uint8_t* buffer, size_t capacity, unsigned groups, int& replacements);
}
