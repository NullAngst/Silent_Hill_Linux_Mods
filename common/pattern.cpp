#include "pattern.hpp"

#include <cstring>

namespace pattern
{
    namespace
    {
        int hex_value(char c)
        {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        }

        bool match_at(const uint8_t* at, const Bytes& what)
        {
            for (size_t i = 0; i < what.size(); ++i)
            {
                if (what.mask[i] && at[i] != what.value[i])
                    return false;
            }
            return true;
        }
    }

    Bytes parse(const char* text)
    {
        Bytes out;
        if (!text)
            return out;
        const char* p = text;
        while (*p)
        {
            if (*p == ' ')
            {
                ++p;
                continue;
            }
            if (*p == '?')
            {
                out.value.push_back(0);
                out.mask.push_back(0);
                ++p;
                if (*p == '?')
                    ++p;
                continue;
            }
            const int hi = hex_value(p[0]);
            const int lo = hex_value(p[1]);
            if (hi < 0 || lo < 0)
                return {};
            out.value.push_back(static_cast<uint8_t>(hi * 16 + lo));
            out.mask.push_back(1);
            p += 2;
        }
        return out;
    }

    Section section(HMODULE module, const char* name)
    {
        if (!module)
            module = GetModuleHandleW(nullptr);
        auto base = reinterpret_cast<uint8_t*>(module);
        auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE)
            return {};
        auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE)
            return {};
        auto sec = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec)
        {
            char secName[9] = {};
            std::memcpy(secName, sec->Name, 8);
            if (std::strcmp(secName, name) == 0)
            {
                Section s;
                s.begin = base + sec->VirtualAddress;
                s.end = s.begin + sec->Misc.VirtualSize;
                return s;
            }
        }
        return {};
    }

    std::vector<uint8_t*> find_all(const Section& where, const Bytes& what)
    {
        std::vector<uint8_t*> hits;
        if (!where.valid() || what.empty() || static_cast<size_t>(where.end - where.begin) < what.size())
            return hits;
        if (!readable(where.begin, static_cast<size_t>(where.end - where.begin)))
            return hits;
        const uint8_t* last = where.end - what.size();
        for (uint8_t* p = where.begin; p <= last; ++p)
        {
            if (match_at(p, what))
                hits.push_back(p);
        }
        return hits;
    }

    uint8_t* find_unique(const Section& where, const Bytes& what)
    {
        auto hits = find_all(where, what);
        return hits.size() == 1 ? hits.front() : nullptr;
    }

    uint8_t* find_near(const Section& where, const Bytes& what, uintptr_t start, size_t before, size_t after)
    {
        if (!where.valid())
            return nullptr;
        uintptr_t lo = start > before ? start - before : 0;
        uintptr_t hi = start + after;
        if (lo < reinterpret_cast<uintptr_t>(where.begin))
            lo = reinterpret_cast<uintptr_t>(where.begin);
        if (hi > reinterpret_cast<uintptr_t>(where.end))
            hi = reinterpret_cast<uintptr_t>(where.end);
        if (hi <= lo)
            return nullptr;
        Section window{ reinterpret_cast<uint8_t*>(lo), reinterpret_cast<uint8_t*>(hi) };
        // The hit closest to where the address used to be wins
        uint8_t* best = nullptr;
        uintptr_t bestDistance = ~uintptr_t(0);
        for (auto hit : find_all(window, what))
        {
            const uintptr_t at = reinterpret_cast<uintptr_t>(hit);
            const uintptr_t distance = at > start ? at - start : start - at;
            if (distance < bestDistance)
            {
                best = hit;
                bestDistance = distance;
            }
        }
        return best;
    }

    Section image(HMODULE module)
    {
        if (!module)
            module = GetModuleHandleW(nullptr);
        auto base = reinterpret_cast<uint8_t*>(module);
        auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE)
            return {};
        auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE)
            return {};
        return { base, base + nt->OptionalHeader.SizeOfImage };
    }

    bool readable(const void* address, size_t size)
    {
        if (!address || !size)
            return false;
        auto p = static_cast<const uint8_t*>(address);
        const uint8_t* end = p + size;
        while (p < end)
        {
            MEMORY_BASIC_INFORMATION info{};
            if (VirtualQuery(p, &info, sizeof(info)) != sizeof(info))
                return false;
            if (info.State != MEM_COMMIT)
                return false;
            const DWORD readableFlags = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            if (!(info.Protect & readableFlags) || (info.Protect & PAGE_GUARD))
                return false;
            p = static_cast<const uint8_t*>(info.BaseAddress) + info.RegionSize;
        }
        return true;
    }

    bool matches(const void* address, const Bytes& what)
    {
        if (what.empty() || !readable(address, what.size()))
            return false;
        return match_at(static_cast<const uint8_t*>(address), what);
    }
}
