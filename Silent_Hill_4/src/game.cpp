#include "game.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>

#include "log.hpp"
#include "pattern.hpp"

namespace sh4
{
    namespace
    {
        int missing = 0;

        uint8_t* find(const char* name, const char* signature, int index = 0)
        {
            static const pattern::Section text = pattern::section(GetModuleHandleW(nullptr), ".text");
            const auto hits = pattern::find_all(text, pattern::parse(signature));
            if (static_cast<int>(hits.size()) <= index)
            {
                logfile::line("  %-18s NOT FOUND", name);
                ++missing;
                return nullptr;
            }
            logfile::line("  %-18s %p%s", name, static_cast<void*>(hits[index]), hits.size() > 1 ? " (first of several)" : "");
            return hits[index];
        }

        template<class T>
        T* pointer_at(uint8_t* match, int offset)
        {
            return match ? *reinterpret_cast<T**>(match + offset) : nullptr;
        }
    }

    int resolve(Game& g)
    {
        missing = 0;

        uint8_t* m = find("PlayerStatus", "55 8B EC 83 E4 F0 83 EC 14 8B 0D ? ? ? ? A1 ? ? ? ? 8B 15 ? ? ? ? 53 56 89 0D");
        g.playerStatus = pointer_at<uint8_t>(m, 0x10);
        m = find("MoveIntent", "B8 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 8B 15");
        g.moveIntent = pointer_at<float>(m, 1);
        g.controlLocked = pointer_at<int32_t>(m, 17);
        m = find("Character", "8B 45 08 83 F8 02 7C 02 33 C0 69 C0 20 04 00 00 05");
        g.character = pointer_at<uint8_t*>(m, 0x16);
        m = find("GameMode", "A1 ? ? ? ? 8B 34 85 ? ? ? ? 33 FF");
        g.gameMode = pointer_at<int32_t>(m, 1);
        m = find("SceneFlags", "A1 ? ? ? ? 83 E0 01 C3 90 90 90 90 90 90 90 55 8B EC 83 EC 1C");
        g.sceneFlags = pointer_at<int32_t>(m, 1);
        m = find("SceneFlag2", "A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 55 8B EC 66 8B 45 08 66");
        g.sceneFlag2 = pointer_at<int32_t>(m, 1);
        m = find("ThirdPerson", "A1 ? ? ? ? 85 C0 75 ? 6A 00 E8 ? ? ? ? 83 C4 04 EB ? E8");
        g.thirdPerson = pointer_at<int32_t>(m, 1);
        m = find("ScriptedCamera", "A1 ? ? ? ? C3 90 90 90 90 90 90 90 90 90 90 33 C0 A3 ? ? ? ? A3 ? ? ? ? A3 ? ? ? ? C3");
        g.scriptedCamera = pointer_at<int32_t>(m, 1);
        m = find("AutoWalk", "89 0D ? ? ? ? C7 05 ? ? ? ? 01 00 00 00 C3");
        g.autoWalk = pointer_at<int32_t>(m, 8);
        m = find("CameraOverride", "C7 05 ? ? ? ? 01 00 00 00 D9 00");
        g.cameraOverride = pointer_at<int32_t>(m, 2);
        m = find("GameOver", "E8 ? ? ? ? C7 05 ? ? ? ? 01 00 00 00 C3 C7 05 ? ? ? ? 01 00 00 00");
        g.gameOver = pointer_at<int32_t>(m, 7);

        m = find("ApplyCamera", "68 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? 68 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 50 E8 ? ? ? ? 83 C4 10 E9");
        g.cameraMatrix = pointer_at<float>(m, 1);
        g.cameraFov = pointer_at<float>(m, 0x1A);
        g.applyCamera = reinterpret_cast<void(__cdecl*)()>(m);
        m = find("CameraTasks", "55 8B EC A1 ? ? ? ? 83 F8 01 74 0C 83 F8 0A 74 07 B8 01 00 00 00 EB 02 33 C0 5D FF 24 85");
        g.cameraTasks = pointer_at<void*>(m, 0x1F);
        m = find("MoveBasis", "83 EC 08 8B 4C 24 0C D9 41 08 D9 01 D9 C0 D8 C9 D9 C2 D8 CB DE C1");
        g.moveBasisLength = pointer_at<float>(m, 0x48);
        g.moveBasisYaw = pointer_at<float>(m, 0x74);
        g.segmentHit = reinterpret_cast<decltype(g.segmentHit)>(
            find("SegmentHit", "55 8B EC 83 E4 F0 83 EC 24 53 56 57 E8 ? ? ? ? A1 ? ? ? ? 85 C0 0F 84 F4 00 00 00"));
        g.hitDistance = reinterpret_cast<decltype(g.hitDistance)>(
            find("HitDistance", "55 8B EC 83 E4 F0 83 EC 1C 8B 45 0C D9 40 04 56 8B 75 10 D8 4E 04"));
        g.setEye = reinterpret_cast<decltype(g.setEye)>(
            find("SetEye", "55 8B EC 8B 45 08 85 C0 74 23 8B 08 89 0D ? ? ? ? 8B 50 04 89 15 ? ? ? ? 8B 40 08 A3"));
        g.setTarget = reinterpret_cast<decltype(g.setTarget)>(
            find("SetTarget", "55 8B EC 8B 45 08 85 C0 74 24 8B 08 89 0D ? ? ? ? 8B 50 04 89 15 ? ? ? ? 8B 48 08 89 0D"));
        m = find("SetFov", "55 8B EC 8B 45 08 8B 0D ? ? ? ? 50 51 E8 ? ? ? ? A1 ? ? ? ? 83 C4 08 83 C8 01 A3 ? ? ? ? 5D C3 "
                           "90 90 90 90 90 90 90 90 90 90 90 A1 ? ? ? ? 50 E8 ? ? ? ? 59 C3");
        g.setFov = reinterpret_cast<decltype(g.setFov)>(m);
        g.renderer = pointer_at<uint8_t*>(m, 8);
        // Main loop: cmp [debug pause], esi / jne / call update / call / call / cmp [debug pause], esi / jne / call draw
        m = find("UpdateCall", "39 35 ? ? ? ? 75 05 E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? 39 35 ? ? ? ? 75 05 E8");
        g.updateCall = m ? m + 8 : nullptr;
        g.moveIntentFunction = find("MoveIntentFn", "55 8B EC 83 E4 F0 83 EC 24 A1 ? ? ? ? 8B 0D ? ? ? ? 53 8B 1D ? ? ? ? 56 8B 35");

        g.inputFrame = find("InputFrame", "E8 ? ? ? ? 8B C8 E9 ? ? ? ? 90 90 90 90 55 8B EC 83 E4 F8 81 EC 1C 02 00 00");
        g.analogWords = find("AnalogWords", "E8 ? ? ? ? 66 8B 48 3C 8B 54 24 04 66 89 0A 66 8B 48 3E 8B 54 24 08");
        m = find("Bindings", "8B 51 FC 89 90 ? ? ? ? 8B 11 89 90 ? ? ? ? 83 C0 04 83 C1 08 83 F8 4C");
        g.keyBindings = pointer_at<uint32_t>(m, 5);
        g.padBindings = pointer_at<uint32_t>(m, 0x0D);
        g.mouseX = pointer_at<int32_t>(find("MouseX", "8B 0D ? ? ? ? 33 C0 85 C9 74 05 B8 01 00 00", 0), 2);
        g.mouseY = pointer_at<int32_t>(find("MouseY", "8B 0D ? ? ? ? 33 C0 85 C9 74 05 B8 01 00 00", 1), 2);
        g.lookPitchSquare = find("LookPitch", "D9 C0 D8 C9 DE CA DD D8 D9 16 D8 47 60 D9 5F 60");
        g.vibrationOn = find("VibrationOn",
            "8B 44 24 08 83 F8 01 75 0A 50 E8 ? ? ? ? 83 C4 04 C3 83 F8 02 75 07 50 E8 ? ? ? ? 59 C3 8B 44 24 08 83 F8 01 75");
        g.vibrationOff = find("VibrationOff",
            "8B 44 24 08 83 F8 01 75 0A 50 E8 ? ? ? ? 83 C4 04 C3 83 F8 02 75 07 50 E8 ? ? ? ? 59 C3 56 33 F6 6A 00 6A 00 6A");
        g.vibrationStopAll = find("VibrationStop", "56 33 F6 6A 00 6A 00 6A 00 56 E8 ? ? ? ? 83 C4 10 46 83 FE 04 7C EB");

        m = find("CameraAspect", "C7 46 40 ? ? ? ? C7 46 48 ? ? ? ? C7 46 44");
        g.cameraAspect = m ? reinterpret_cast<float*>(m + 10) : nullptr;
        g.displayWidth = pointer_at<int32_t>(find("DisplayWidth", "A1 ? ? ? ? 8B 0D ? ? ? ? 6A 00 50 51 E8"), 7);
        g.displayHeight = pointer_at<int32_t>(find("DisplayHeight", "8B 0D ? ? ? ? 89 44 24 1C 39"), 2);
        return missing;
    }

    float free_fraction(const Game& g, const float* from, const float* to)
    {
        if (!g.segmentHit || !g.hitDistance)
            return -1.0f;
        float segment[8] = { from[0], from[1], from[2], 1.0f, to[0], to[1], to[2], 1.0f };
        float plane[4] = {};
        if (!g.segmentHit(segment, plane))
            return 1.0f;
        float t = 0.0f;
        if (!g.hitDistance(&t, segment, plane))
            return 1.0f;
        const float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
        const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
        return length > 1.0f ? std::clamp(t / length, 0.0f, 1.0f) : 1.0f;
    }
}
