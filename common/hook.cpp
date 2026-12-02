#include "hook.hpp"
#include "pattern.hpp"

#include <MinHook.h>
#include <cstring>
#include <cctype>

namespace hook
{
    namespace
    {
        bool initialized = false;
    }

    bool init()
    {
        if (initialized)
            return true;
        const MH_STATUS status = MH_Initialize();
        initialized = (status == MH_OK || status == MH_ERROR_ALREADY_INITIALIZED);
        return initialized;
    }

    bool create(void* target, void* detour, void** original)
    {
        if (!init() || !target || !detour)
            return false;
        if (MH_CreateHook(target, detour, original) != MH_OK)
            return false;
        return MH_QueueEnableHook(target) == MH_OK;
    }

    bool apply()
    {
        if (!initialized)
            return true;   // nothing was queued
        return MH_ApplyQueued() == MH_OK;
    }

    bool write(void* address, const void* data, size_t size)
    {
        if (!address || !data || !size)
            return false;
        DWORD old = 0;
        if (!VirtualProtect(address, size, PAGE_EXECUTE_READWRITE, &old))
            return false;
        std::memcpy(address, data, size);
        DWORD unused = 0;
        VirtualProtect(address, size, old, &unused);
        FlushInstructionCache(GetCurrentProcess(), address, size);
        return true;
    }

    namespace
    {
        bool write_branch(uint8_t opcode, void* address, const void* destination)
        {
            uint8_t code[5];
            code[0] = opcode;
            const int32_t rel = static_cast<int32_t>(reinterpret_cast<intptr_t>(destination) -
                (reinterpret_cast<intptr_t>(address) + 5));
            std::memcpy(code + 1, &rel, sizeof(rel));
            return write(address, code, sizeof(code));
        }
    }

    bool write_call(void* address, const void* destination)
    {
        return write_branch(0xE8, address, destination);
    }

    bool write_jump(void* address, const void* destination)
    {
        return write_branch(0xE9, address, destination);
    }

    void* branch_target(const void* address)
    {
        if (!pattern::readable(address, 5))
            return nullptr;
        auto p = static_cast<const uint8_t*>(address);
        if (p[0] != 0xE8 && p[0] != 0xE9)
            return nullptr;
        int32_t rel = 0;
        std::memcpy(&rel, p + 1, sizeof(rel));
        return const_cast<uint8_t*>(p + 5 + rel);
    }

    bool read_u32(const void* address, uint32_t& out)
    {
        if (!pattern::readable(address, sizeof(out)))
            return false;
        std::memcpy(&out, address, sizeof(out));
        return true;
    }

    void** iat_slot(HMODULE module, const char* dll, const char* function, unsigned ordinal)
    {
        auto base = reinterpret_cast<uint8_t*>(module ? module : GetModuleHandleW(nullptr));
        auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE)
            return nullptr;
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (!dir.VirtualAddress)
            return nullptr;
        auto same = [](const char* a, const char* b)
        {
            for (; *a && *b; ++a, ++b)
            {
                if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
                    return false;
            }
            return *a == *b;
        };
        for (auto desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); desc->Name; ++desc)
        {
            if (!same(reinterpret_cast<const char*>(base + desc->Name), dll))
                continue;
            // Without the name table the slots hold bound addresses only,
            // so there is nothing to match against
            if (!desc->OriginalFirstThunk)
                return nullptr;
            auto names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + desc->OriginalFirstThunk);
            auto slots = reinterpret_cast<void**>(base + desc->FirstThunk);
            for (size_t i = 0; names[i].u1.AddressOfData; ++i)
            {
                if (IMAGE_SNAP_BY_ORDINAL(names[i].u1.Ordinal))
                {
                    if (!function && IMAGE_ORDINAL(names[i].u1.Ordinal) == ordinal)
                        return &slots[i];
                    continue;
                }
                auto byName = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names[i].u1.AddressOfData);
                if (function && std::strcmp(reinterpret_cast<const char*>(byName->Name), function) == 0)
                    return &slots[i];
            }
        }
        return nullptr;
    }

    bool patch_slot(void** slot, void* replacement, void** original)
    {
        if (!slot || !pattern::readable(slot, sizeof(void*)))
            return false;
        if (original)
            *original = *slot;
        return write(slot, &replacement, sizeof(replacement));
    }

    namespace
    {
        // Executable memory for stubs, carved from 64 KiB blocks
        uint8_t* stub_memory(size_t size)
        {
            static uint8_t* block = nullptr;
            static size_t left = 0;
            size = (size + 15) & ~size_t(15);
            if (!block || left < size)
            {
                block = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
                left = block ? 0x10000 : 0;
                if (!block)
                    return nullptr;
            }
            uint8_t* p = block;
            block += size;
            left -= size;
            return p;
        }

        constexpr size_t StubSize = 256;
    }

    Stub::Stub(void* at, size_t length) : at_(static_cast<uint8_t*>(at)), length_(length)
    {
        ok_ = at_ && length_ >= 5 && pattern::readable(at_, length_);
        code_ = ok_ ? stub_memory(StubSize) : nullptr;
        ok_ = ok_ && code_;
    }

    void Stub::emit(uint8_t b)
    {
        if (!ok_ || used_ + 1 > StubSize)
        {
            ok_ = false;
            return;
        }
        code_[used_++] = b;
    }

    void Stub::emit32(uint32_t v)
    {
        for (int i = 0; i < 4; ++i)
            emit(uint8_t(v >> (8 * i)));
    }

    Stub& Stub::raw(std::initializer_list<uint8_t> bytes)
    {
        for (uint8_t b : bytes)
            emit(b);
        return *this;
    }

    Stub& Stub::raw_address(std::initializer_list<uint8_t> opcode, const void* address)
    {
        raw(opcode);
        emit32(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(address)));
        return *this;
    }

    Stub& Stub::call_to(const void* target)
    {
        emit(0xE8);
        const intptr_t next = reinterpret_cast<intptr_t>(code_ + used_ + 4);
        emit32(static_cast<uint32_t>(reinterpret_cast<intptr_t>(target) - next));
        return *this;
    }

    Stub& Stub::call(void(__cdecl* callback)(Regs*))
    {
        raw({ 0x9C, 0x60, 0x54 });          // pushfd, pushad, push esp (the Regs)
        call_to(reinterpret_cast<const void*>(callback));
        raw({ 0x83, 0xC4, 0x04, 0x61, 0x9D });  // add esp, 4; popad; popfd
        return *this;
    }

    Stub& Stub::original()
    {
        if (!ok_)
            return *this;
        const uint8_t first = at_[0];
        if ((first == 0xE8 || first == 0xE9) && length_ == 5)
        {
            void* target = branch_target(at_);
            if (first == 0xE8)
                call_to(target);
            else
            {
                emit(0xE9);
                const intptr_t next = reinterpret_cast<intptr_t>(code_ + used_ + 4);
                emit32(static_cast<uint32_t>(reinterpret_cast<intptr_t>(target) - next));
            }
            return *this;
        }
        // Refuse anything that starts with a relative branch we cannot see past
        if (first == 0xE8 || first == 0xE9 || first == 0xEB || (first >= 0x70 && first <= 0x7F) ||
            (first == 0x0F && (at_[1] & 0xF0) == 0x80))
        {
            ok_ = false;
            return *this;
        }
        for (size_t i = 0; i < length_; ++i)
            emit(at_[i]);
        return *this;
    }

    bool Stub::finish()
    {
        if (!ok_)
            return false;
        // Back to the game after the replaced bytes
        emit(0xE9);
        const intptr_t next = reinterpret_cast<intptr_t>(code_ + used_ + 4);
        emit32(static_cast<uint32_t>(reinterpret_cast<intptr_t>(at_ + length_) - next));
        if (!ok_)
            return false;
        FlushInstructionCache(GetCurrentProcess(), code_, used_);

        uint8_t patch[32];
        if (length_ > sizeof(patch))
            return false;
        patch[0] = 0xE9;
        const int32_t rel = static_cast<int32_t>(reinterpret_cast<intptr_t>(code_) - reinterpret_cast<intptr_t>(at_ + 5));
        std::memcpy(patch + 1, &rel, sizeof(rel));
        for (size_t i = 5; i < length_; ++i)
            patch[i] = 0x90;
        return write(at_, patch, length_);
    }
}
