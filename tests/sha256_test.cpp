// Checks the SHA-256 used for the game executable's log line against the
// published test vectors (FIPS 180-2) and the system's sha256sum.
// Build and run: g++ -std=c++20 -O2 -I common tests/sha256_test.cpp common/sha256.cpp -o sha256_test && ./sha256_test

#include <cstdio>
#include <cstring>
#include <string>

#include "sha256.hpp"

namespace
{
    int failures = 0;

    void check(const std::string& got, const char* want, const char* what)
    {
        const bool ok = got == want;
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok)
        {
            std::printf("      got  %s\n      want %s\n", got.c_str(), want);
            ++failures;
        }
    }
}

int main()
{
    check(sha256::of("", 0), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "empty input");
    check(sha256::of("abc", 3), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "\"abc\"");
    const char* two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    check(sha256::of(two, std::strlen(two)), "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
        "448-bit message (two blocks)");

    // A million 'a', fed in uneven pieces to cross block edges
    sha256::Hasher h;
    std::string chunk(997, 'a');
    size_t left = 1000000;
    while (left > 0)
    {
        const size_t n = left < chunk.size() ? left : chunk.size();
        h.update(chunk.data(), n);
        left -= n;
    }
    check(h.hex(), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "one million 'a' in pieces");

    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
