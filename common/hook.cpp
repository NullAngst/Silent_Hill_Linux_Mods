#include "hook.hpp"
#include "pattern.hpp"

#include <MinHook.h>
#include <cstring>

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
}
