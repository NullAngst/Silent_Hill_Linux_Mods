// The message file layout comes from our own reading of data/msg.arc (see
// RE_NOTES.md): a table of 16-bit offsets in 2-byte units, whose first entry
// is also the message count, then the messages. A text page is the word
// 0x8000, the text, and FF FF, padded to an even length; the words between
// pages (0x1000 another page follows, 0x9000 or 0x8000 the end) and any
// other word are copied as they are.

#include "text.hpp"

#include <algorithm>
#include <cstring>

namespace sh3::text
{
    namespace
    {
        const Known knownFiles[] = {
            {   0, 13906, 215, 0x82223FDB, "amusement_east" },
            {   2,  7058,  77, 0xF3A0ACE9, "amusement_south" },
            {   4,  5728,  78, 0x57D95B7A, "amusement_west" },
            {   6,  9790, 193, 0xE92B9515, "apart" },
            {   8,  6684,  67, 0xD55C765C, "building_back_1f" },
            {  10,  5120,  95, 0x84225C20, "building_back_2f" },
            {  12,  4540,  59, 0xD798877F, "building_back_4f" },
            {  14,  2944,  49, 0xD734B773, "building_back_5f" },
            {  16,  3664,  63, 0x2FCEF0BA, "building_face_2f" },
            {  18,  4824,  75, 0x0C7ACA46, "building_face_3f" },
            {  20,  4862,  75, 0xB37B9033, "building_face_5f" },
            {  22,  3914,  84, 0x46F18E56, "car" },
            {  24,  5556,  84, 0xA1C231D1, "church_chapel" },
            {  26,  2080,  44, 0x94A442DB, "church_last" },
            {  28, 20490, 249, 0xE41ABB9A, "church_lower" },
            {  30, 11952, 129, 0x8BBECEF5, "church_upper" },
            {  32,  1918,  39, 0x93B4E511, "common" },
            {  34,  4534,  67, 0xF9A9C92E, "construct_building" },
            {  36,  5458,  57, 0xD553EEDD, "hospital_back_1f" },
            {  38,  3858,  72, 0x79973721, "hospital_back_2f" },
            {  40,  5570,  64, 0x977ED4F9, "hospital_back_3f" },
            {  42,  7484,  72, 0xD251B927, "hospital_face_1f" },
            {  44,  7882,  69, 0x9D45C943, "hospital_face_2f" },
            {  46, 10896,  97, 0x4D475AC3, "hospital_face_3f" },
            {  48,  3216,  53, 0x9C746D5B, "hospital_face_bf" },
            {  50,  3990,  77, 0x6D4F7C7E, "hospital_turning" },
            {  52, 17046, 278, 0xBAF85630, "item" },
            {  54,  4648,  73, 0x9FBEC9A5, "mall_back_1f" },
            {  56,  5426,  79, 0xB670C60C, "mall_back_2f" },
            {  58,  3086,  49, 0x316ABDEC, "mall_back_3f" },
            {  60,  6502, 120, 0xB262E98F, "mall_face_1f" },
            {  62,  7114, 101, 0xBB45178B, "mall_face_2f" },
            {  64, 34392, 138, 0xE4DDDBCD, "memo" },
            {  66,  5794, 170, 0xC05BC7E7, "memory_card" },
            {  68,  4556,  94, 0x3EDD7837, "motel" },
            {  70,  6516,  83, 0x60EFB38D, "sewer_lower" },
            {  72,  6030,  86, 0x47EF3666, "sewer_upper" },
            {  74,  3310,  44, 0xB1D9B8A7, "subway_platform" },
            {  76,  5810,  64, 0x287403F4, "subway_station" },
            {  78,  2338,  44, 0x0C23D74D, "town" },
            {  80,  2930,  48, 0x5FF95B5F, "city" },
            {  82,  4594, 169, 0x32012394, "option" },
            {  84,  4510,  89, 0xD39868E1, "system" },
            { 258,  3148,  44, 0xDACA3BA7, "heaven" },
            { 266,  4514, 108, 0xD33E8CC2, "result" },
            { 270,  2402,  46, 0x97C6EBE6, "subway_train" },
        };

        // Our own corrections, found by reading the English text. The sewer
        // line is our translation of the Japanese one the English release
        // left out (it repeated the line before it instead).
        const Edit editTable[] = {
            { 76, 51, Typos, "To get on the other side the/turnstile,", "To get to the other side of the/turnstile," },
            { 76, 61, Typos, "There are stepladder and", "There are stepladders and" },
            { 6, 166, Typos, "who's stuff", "whose stuff" },
            { 6, 170, Typos, "makes me head hurt", "makes my head hurt" },
            { 80, 41, Typos, "Daisy Villa Apartment", "Daisy Villa Apartments" },   // as the building's sign reads
            { 6, 166, Typos, "None of it is really can help", "None of it can really help" },
            { 44, 47, Typos, "layed out", "laid out" },
            { 52, 186, Typos, "Seal of Metraton", "Seal of Metatron" },
            { 72, 51, Typos, "The body must've been crushed/by something heavy.", "I'm not going to take the ones/that still have wine in them." },
            { 72, 51, Typos, "With that, then?/God, how awful...",
                "They're heavy and would just get in/the way. Besides, Dad and I aren't/really big drinkers." },
            { -1, -1, Typos, "You  cannot load", "You cannot load" },
            { -1, -1, WishHouse, "Hope House", "Wish House" },
        };

        uint16_t word(const uint8_t* p)
        {
            return static_cast<uint16_t>(p[0] | (p[1] << 8));
        }

        void put_word(std::vector<uint8_t>& v, size_t at, uint16_t w)
        {
            v[at] = static_cast<uint8_t>(w & 0xFF);
            v[at + 1] = static_cast<uint8_t>(w >> 8);
        }

        int replace_all(std::vector<uint8_t>& text, const std::vector<uint8_t>& find, const std::vector<uint8_t>& with)
        {
            if (find.empty())
                return 0;
            int hits = 0;
            size_t at = 0;
            for (;;)
            {
                auto it = std::search(text.begin() + static_cast<std::ptrdiff_t>(at), text.end(), find.begin(), find.end());
                if (it == text.end())
                    return hits;
                const size_t pos = static_cast<size_t>(it - text.begin());
                text.erase(it, it + static_cast<std::ptrdiff_t>(find.size()));
                text.insert(text.begin() + static_cast<std::ptrdiff_t>(pos), with.begin(), with.end());
                at = pos + with.size();
                ++hits;
            }
        }
    }

    std::vector<uint8_t> encode(const char* s)
    {
        std::vector<uint8_t> out;
        for (; *s; ++s)
        {
            const char c = *s;
            if (c == ' ')
                out.push_back(0);
            else if (c >= 'a' && c <= 'z')
                out.push_back(static_cast<uint8_t>(c - 'a' + 'A'));
            else if (c >= 'A' && c <= 'Z')
                out.push_back(static_cast<uint8_t>(c - 0x20));
            else if (c >= '0' && c <= '9')
                out.push_back(static_cast<uint8_t>(0x10 + c - '0'));
            else if (c == '/')
            {
                out.push_back(0xFF);
                out.push_back(0xFD);
            }
            else
            {
                switch (c)
                {
                case '\'': out.push_back(0x07); break;
                case ',': out.push_back(0x0C); break;
                case '-': out.push_back(0x0D); break;
                case '.': out.push_back(0x0E); break;
                case '?': out.push_back(0x1F); break;
                case '!': out.push_back(0x01); break;
                case ':': out.push_back(0x1A); break;
                case ';': out.push_back(0x1B); break;
                default: out.push_back(0x00); break;
                }
            }
        }
        return out;
    }

    uint32_t fnv1a(const uint8_t* data, size_t size)
    {
        uint32_t h = 0x811C9DC5u;
        for (size_t i = 0; i < size; ++i)
            h = (h ^ data[i]) * 0x01000193u;
        return h;
    }

    int rebuild(const uint8_t* in, size_t size, int file, unsigned groups, std::vector<uint8_t>& out,
        const Edit* edits, size_t editCount)
    {
        out.clear();
        if (size < 2 || (size & 1))
            return -1;
        const size_t count = word(in);
        if (count == 0 || count * 2 > size)
            return -1;

        out.assign(count * 2, 0);
        int hits = 0;
        std::vector<uint8_t> text;
        for (size_t m = 0; m < count; ++m)
        {
            const size_t start = size_t(word(in + 2 * m)) * 2;
            const size_t end = m + 1 < count ? size_t(word(in + 2 * (m + 1))) * 2 : size;
            if (start < count * 2 || end < start || end > size)
                return -1;
            if (out.size() / 2 > 0xFFFF)
                return -1;
            put_word(out, 2 * m, static_cast<uint16_t>(out.size() / 2));

            bool expectText = true;
            size_t p = start;
            while (p + 1 < end)
            {
                const uint16_t w = word(in + p);
                if (expectText && w == 0x8000 && p + 2 < end)
                {
                    expectText = false;
                    size_t q = p + 2;
                    while (q + 1 < size && !(in[q] == 0xFF && in[q + 1] == 0xFF))
                        q += in[q] == 0xFF ? 2 : 1;
                    if (q + 1 >= size)
                        return -1;
                    text.assign(in + p + 2, in + q);
                    for (size_t e = 0; e < editCount; ++e)
                    {
                        const Edit& ed = edits[e];
                        if (!(groups & ed.group) || (ed.file != -1 && ed.file != file) || (ed.message != -1 && size_t(ed.message) != m))
                            continue;
                        hits += replace_all(text, encode(ed.find), encode(ed.replace));
                    }
                    out.push_back(0x00);
                    out.push_back(0x80);
                    out.insert(out.end(), text.begin(), text.end());
                    out.push_back(0xFF);
                    out.push_back(0xFF);
                    if (out.size() & 1)
                        out.push_back(0x00);
                    p = q + 2;
                    if (p & 1)
                        ++p;
                }
                else
                {
                    out.push_back(in[p]);
                    out.push_back(in[p + 1]);
                    p += 2;
                    // 0x1000: another page; 0x9000 and 0x8000 end a
                    // message, and some files keep more after the last one
                    if (w == 0x1000 || w == 0x9000 || w == 0x8000)
                        expectText = true;
                }
            }
        }
        return hits;
    }

    const Known* known(size_t& count)
    {
        count = sizeof(knownFiles) / sizeof(knownFiles[0]);
        return knownFiles;
    }

    const Edit* edits(size_t& count)
    {
        count = sizeof(editTable) / sizeof(editTable[0]);
        return editTable;
    }

    const Known* fix_buffer(uint8_t* buffer, size_t capacity, unsigned groups, int& replacements)
    {
        replacements = 0;
        if (!buffer || capacity < 2)
            return nullptr;
        const uint16_t first = word(buffer);
        for (const Known& k : knownFiles)
        {
            if (k.count != first || k.size > capacity || fnv1a(buffer, k.size) != k.hash)
                continue;
            std::vector<uint8_t> out;
            const int hits = rebuild(buffer, k.size, k.index, groups, out, editTable, sizeof(editTable) / sizeof(editTable[0]));
            if (hits <= 0 || out.size() > capacity)
                return nullptr;
            std::memcpy(buffer, out.data(), out.size());
            replacements = hits;
            return &k;
        }
        return nullptr;
    }
}
