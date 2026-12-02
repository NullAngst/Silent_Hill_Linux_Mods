// SHA-256 of a file, for the log line that identifies the game executable.
// Our own small implementation, since the plugins import only kernel32,
// user32 and msvcrt (no bcrypt or advapi32 crypto).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace sha256
{
    class Hasher
    {
    public:
        Hasher();
        void update(const void* data, size_t size);
        // Lowercase hex, 64 characters. The hasher is spent afterwards.
        std::string hex();

    private:
        void block(const uint8_t* p);
        uint32_t h_[8];
        uint8_t buffer_[64];
        size_t used_ = 0;
        uint64_t total_ = 0;
    };

    std::string of(const void* data, size_t size);
}
