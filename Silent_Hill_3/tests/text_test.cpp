// Checks the message file rebuild on a made-up file, no game data needed.
// Build and run from the repo root:
// g++ -std=c++20 -O2 -I Silent_Hill_3/src Silent_Hill_3/tests/text_test.cpp Silent_Hill_3/src/text.cpp -o sh3_text_test && ./sh3_text_test

#include <cstdio>
#include <cstring>
#include <vector>

#include "text.hpp"

using namespace sh3::text;

namespace
{
    int failures = 0;

    void check(bool ok, const char* what)
    {
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok)
            ++failures;
    }

    using Bytes = std::vector<uint8_t>;

    void word(Bytes& b, uint16_t w)
    {
        b.push_back(static_cast<uint8_t>(w & 0xFF));
        b.push_back(static_cast<uint8_t>(w >> 8));
    }

    // One text page the way the game stores it: 0x8000, text, FF FF, padded
    void page(Bytes& b, const char* s)
    {
        word(b, 0x8000);
        Bytes t = encode(s);
        b.insert(b.end(), t.begin(), t.end());
        b.push_back(0xFF);
        b.push_back(0xFF);
        if (b.size() & 1)
            b.push_back(0x00);
    }

    // Three messages: a header word and a one-page system line ending in
    // 0x8000, a two-page area message ending in 0x9000, and a last message
    // with more text after its end, the way some real files have it.
    Bytes sample()
    {
        Bytes b(6, 0);
        std::vector<uint16_t> offsets;

        offsets.push_back(static_cast<uint16_t>(b.size() / 2));
        word(b, 0x0BB4);
        page(b, "Yes.");
        word(b, 0x8000);

        offsets.push_back(static_cast<uint16_t>(b.size() / 2));
        page(b, "The body must've been crushed/by something heavy.");
        word(b, 0x1000);
        page(b, "Hope House, odd");
        word(b, 0x9000);

        offsets.push_back(static_cast<uint16_t>(b.size() / 2));
        page(b, "You  cannot load the game.");
        word(b, 0x9000);
        page(b, "Tail: Hope House.");
        word(b, 0x9000);

        for (size_t i = 0; i < offsets.size(); ++i)
        {
            b[2 * i] = static_cast<uint8_t>(offsets[i] & 0xFF);
            b[2 * i + 1] = static_cast<uint8_t>(offsets[i] >> 8);
        }
        return b;
    }

    bool contains(const Bytes& b, const char* s)
    {
        Bytes e = encode(s);
        for (size_t i = 0; i + e.size() <= b.size(); ++i)
            if (std::memcmp(&b[i], e.data(), e.size()) == 0)
                return true;
        return false;
    }

    uint16_t offset(const Bytes& b, int m)
    {
        return static_cast<uint16_t>(b[2 * m] | (b[2 * m + 1] << 8));
    }
}

int main()
{
    std::printf("Encoding\n");
    {
        Bytes e = encode("Hi, I'm 38/ok?");
        const Bytes want = { 0x28, 0x49, 0x0C, 0x00, 0x29, 0x07, 0x4D, 0x00, 0x13, 0x18, 0xFF, 0xFD, 0x4F, 0x4B, 0x1F };
        check(e == want, "letters, digits, punctuation and line breaks");
    }

    const Bytes in = sample();
    const Edit table[] = {
        { 7, 1, Typos, "The body must've been crushed/by something heavy.", "A much longer replacement line, with/a second line and then a third/line." },
        { -1, -1, Typos, "You  cannot", "You cannot" },
        { -1, -1, WishHouse, "Hope House", "Wish House" },
        { 8, -1, Typos, "Yes.", "No!" },
    };

    std::printf("Rebuild\n");
    {
        Bytes out;
        check(rebuild(in.data(), in.size(), 7, 0, out, table, 4) == 0, "no groups: nothing replaced");
        check(out == in, "no groups: the file comes back byte for byte");
    }
    {
        Bytes out;
        const int hits = rebuild(in.data(), in.size(), 7, Typos | WishHouse, out, table, 4);
        check(hits == 4, "four replacements (one line, a double space, Wish House twice)");
        check(contains(out, "A much longer replacement line, with/a second line and then a third/line."), "a longer line is in");
        check(!contains(out, "crushed"), "the old line is gone");
        check(contains(out, "You cannot load"), "the double space is gone");
        check(contains(out, "Tail: Wish House."), "text after a message's end is fixed too");
        check(contains(out, "Yes."), "another file's edit is left alone");
        check(out.size() > in.size(), "the file grew");
        check(offset(out, 0) == 3 && offset(out, 1) == offset(in, 1), "offsets before the change stay");
        check(offset(out, 2) > offset(in, 2), "offsets after the change move");
        check(out.size() % 2 == 0, "the file stays an even length");
        // the moved third message still starts with its text page
        check(out[2 * offset(out, 2)] == 0x00 && out[2 * offset(out, 2) + 1] == 0x80, "the third message starts where its offset says");
        // the header word and the system line's 0x8000 end are kept
        check(out[6] == 0xB4 && out[7] == 0x0B, "the header word is kept");
    }
    {
        Bytes out;
        Bytes odd = in;
        odd.pop_back();
        check(rebuild(odd.data(), odd.size(), 7, Typos, out, table, 4) == -1, "an odd-length file is refused");
        Bytes broken = in;
        broken[0] = 0xFF;
        check(rebuild(broken.data(), broken.size(), 7, Typos, out, table, 4) == -1, "a bad offset table is refused");
    }

    std::printf("Buffers\n");
    {
        std::vector<uint8_t> buffer(0xA000, 0);
        std::memcpy(buffer.data(), in.data(), in.size());
        int hits = 0;
        check(fix_buffer(buffer.data(), buffer.size(), Typos | WishHouse, hits) == nullptr && hits == 0,
            "a file that is not one of the game's English files is left alone");
        check(std::memcmp(buffer.data(), in.data(), in.size()) == 0, "and its bytes are untouched");
        check(fix_buffer(nullptr, 0, Typos, hits) == nullptr, "no buffer, nothing done");

        size_t n = 0;
        const Known* k = known(n);
        bool unique = true;
        for (size_t i = 0; i < n; ++i)
            for (size_t j = i + 1; j < n; ++j)
                if (k[i].hash == k[j].hash || k[i].index == k[j].index)
                    unique = false;
        check(n == 46 && unique, "46 English files, each with its own hash");
        size_t en = 0;
        const Edit* e = edits(en);
        bool targets = true;
        for (size_t i = 0; i < en; ++i)
        {
            if (e[i].file == -1)
                continue;
            bool found = false;
            for (size_t j = 0; j < n; ++j)
                found = found || k[j].index == e[i].file;
            targets = targets && found;
        }
        check(targets, "every edit names a known file");
    }

    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
