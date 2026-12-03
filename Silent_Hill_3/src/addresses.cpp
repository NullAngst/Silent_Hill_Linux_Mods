#include "addresses.hpp"

#include "log.hpp"
#include "pattern.hpp"

#include <cstring>

namespace sh3
{
    namespace
    {
        pattern::Section text;
        int missing = 0;

        uint8_t* find(const char* name, const char* bytes, ptrdiff_t offset = 0)
        {
            uint8_t* hit = pattern::find_unique(text, pattern::parse(bytes));
            if (!hit)
            {
                logfile::line("  %-15s NOT FOUND", name);
                ++missing;
                return nullptr;
            }
            logfile::line("  %-15s %p", name, static_cast<void*>(hit + offset));
            return hit + offset;
        }

        template<class T>
        T* pointer_at(uint8_t* at)
        {
            if (!at || !pattern::readable(at, 4))
                return nullptr;
            uint32_t value = 0;
            std::memcpy(&value, at, sizeof(value));
            return reinterpret_cast<T*>(static_cast<uintptr_t>(value));
        }
    }

    bool resolve(Addresses& a)
    {
        text = pattern::section(nullptr, ".text");
        if (!text.valid())
        {
            logfile::line("  sh3.exe has no .text section: a packed or protected exe? Use the plain one.");
            return false;
        }
        missing = 0;

        a.safeMode = find("SafeMode", "BF 01 00 00 00 68 ? ? ? ? 68 ? ? ? ? 6A 01 E8 ? ? ? ? 83 C4 08 50 E8 ? ? ? ? 83 C4 08 85 C0 74 09 50 E8 ? ? ? ? 83 C4 04 8B C7 5F");
        a.windowStyle = find("WindowStyle", "68 00 03 00 00 FF 15 ? ? ? ? 5E");
        a.pacing = find("Pacing", "4A 03 C8 A3 ? ? ? ? 89 15");
        a.frameWait = find("FrameWait", "55 8B EC 83 E4 F8 83 EC 38 A1 ? ? ? ? 53 55 33 ED 3B C5 56 57 0F 84");
        a.frameTicks = a.frameWait ? pointer_at<int32_t>(a.frameWait + 10) : nullptr;
        a.firstBoot = find("FirstBoot", "33 C0 A3 ? ? ? ? A3 ? ? ? ? C6 05 ? ? ? ? 01 66 A3");
        a.sh2Reference = find("SH2Reference", "A0 ? ? ? ? 84 C0 ? ? E8 ? ? ? ? A2 ? ? ? ? C6 05");
        a.reverbCheck = find("ReverbCheck", "E8 ? ? ? ? 83 C4 04 85 C0 7D 19 53 68");
        a.partitionWait = find("PartitionWait", "83 C4 10 83 F8 03 74 ? E8 ? ? ? ? 56 E8 ? ? ? ? 83 C4 04 83 F8 03 75");
        a.waveCacheWait = find("WaveCacheWait", "83 C4 14 83 F8 03 74 ? 8B FF E8 ? ? ? ? 56 E8 ? ? ? ? 83 C4 04 83 F8 03 75");
        a.audioAffinity = find("AudioAffinity", "8B 15 ? ? ? ? 6A 01 52 FF D6 85 C0 74 ? A1 ? ? ? ? 6A 01 50 FF D6 85 C0 75 ? 68 ? ? ? ? E8 ? ? ? ? 83 C4 04 83 C8 FF 5E C3 33 C0 5E C3");
        a.registryRead = find("RegistryRead", "83 EC 14 53 57 8B D8 8D 44 24 0C 50 68 19 00 02 00 6A 00 68 ? ? ? ? 68 02 00 00 80 FF 15");

        // Our own: the game's "does this room have a mirror" check compares
        // the current room with 3 (the mall washroom) and the storeroom
        if (uint8_t* mirror = find("MirrorCheck", "8B 44 24 04 85 C0 75 05 A1 ? ? ? ? 83 F8 03 74 0A 3D ? ? 00 00 74 03 33 C0 C3"))
        {
            a.room = pointer_at<int32_t>(mirror + 9);
            std::memcpy(&a.mirrorRoom, mirror + 0x13, sizeof(a.mirrorRoom));
            logfile::line("  %-15s room number at %p, storeroom is room 0x%X", "", static_cast<void*>(a.room), a.mirrorRoom);
        }

        if (uint8_t* p = find("Player", "FF A1 ? ? ? ? 89 35 ? ? ? ? 89 86 80 01 00 00 8B 0D ? ? ? ?"))
            a.player = pointer_at<uint8_t*>(p + 8);
        // Our own: the motion state the movement code switches on, read from
        // the instruction FusionFix's heading pattern ends at
        if (uint8_t* p = find("MotionState", "0F B6 0D ? ? ? ? 83 C4 08 D9 1C 8D ? ? ? ? 8B 15 ? ? ? ? 8B 0D ? ? ? ? 8D 41 FE 83 F8 2A"))
            a.motionState = pointer_at<int32_t>(p + 25);

        if (uint8_t* p = find("AimFlags", "A1 ? ? ? ? 83 EC 08 85 C0 0F 84 ? ? ? ? 8A 0D ? ? ? ? 84 C9 0F 84 ? ? ? ?"))
        {
            a.lockedTarget = pointer_at<int32_t>(p + 1);
            a.aiming = pointer_at<uint8_t>(p + 18);
        }
        if (uint8_t* p = find("EventId", "E8 ? ? ? ? 8B 15 ? ? ? ? 53 52 57 E8 ? ? ? ? 83 C4 0C 83 F8 FF A3 ? ? ? ? 89 1D ? ? ? ?"))
            a.eventId = pointer_at<int32_t>(p + 26);
        if (uint8_t* p = find("CameraMode", "A1 ? ? ? ? 83 EC 2C 83 F8 01 0F 84 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 83 F8 08"))
            a.cameraMode = pointer_at<int32_t>(p + 1);
        if (uint8_t* p = find("CameraFlags", "A1 ? ? ? ? 8B 4C 24 0C 83 E0 FB 83 C8 01 85 C9 A3 ? ? ? ? 74 08 83 C8 04 A3 ? ? ? ?"))
            a.cameraFlags = pointer_at<uint32_t>(p + 1);
        if (uint8_t* p = find("RenderMode", "A2 ? ? ? ? A2 ? ? ? ? 74 4D 49"))
            a.renderMode = pointer_at<uint8_t>(p + 1);
        if (uint8_t* p = find("Pause", "A0 ? ? ? ? 83 EC 24 84 C0 75 09 B8 01 00 00 00 83 C4 24 C3 C6 05"))
            a.pauseActive = pointer_at<uint8_t>(p + 1);
        if (uint8_t* p = find("Projection", "85 C0 74 ? E8 ? ? ? ? 51 D9 1C 24 E8 ? ? ? ?"))
        {
            uint8_t* target = p + 13;
            int32_t rel = 0;
            std::memcpy(&rel, target + 1, sizeof(rel));
            a.setProjection = target + 5 + rel;
            a.projectionDistance = pointer_at<float>(a.setProjection + 5);
        }

        logfile::line("  %d not found", missing);
        return a.frameWait && a.frameTicks;
    }
}
