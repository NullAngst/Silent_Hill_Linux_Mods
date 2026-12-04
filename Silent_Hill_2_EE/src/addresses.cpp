// Address table for sh2_ots.asi.
//
// Entries marked SH2EE reuse the byte patterns and per-version addresses from
// Silent Hill 2 Enhancements (Patches/Common.cpp, Copyright (C) 2024 Elisha
// Riedlinger, zlib license). Altered: rewritten as table entries for this
// plugin's resolver. Version detection is SH2EE's GetGameVersion() from its
// dllmain.cpp, unaltered in logic.
//
// Entries marked new RE have no pattern yet. Each one is filled in only after
// its shape is confirmed and written down in RE_NOTES.md, since the code that
// uses it assumes that shape. Until then the parts of the camera that need it
// stay off and the log says which entry is missing.
//
// How an entry resolves:
//   1. Check the pattern at the known address for the running version.
//   2. If it moved, search 0x1000 bytes either side and take the closest hit.
//   3. at = hit + delta. If verify is set, those bytes must be at "at".
//   4. Code entries return "at". Pointer entries read a DWORD at
//      at + readOffset and add post. CallTarget entries expect an E8 call
//      at at + readOffset and return where it goes.

#include "addresses.hpp"

#include <cstring>

#include "log.hpp"
#include "pattern.hpp"

namespace sh2
{
    namespace
    {
        enum class Kind { Code, Pointer, CallTarget };

        struct Entry
        {
            Id id;
            const char* name;
            const char* source;      // "SH2EE" or "new RE"
            const char* verified;    // versions checked in game, by whom
            uint32_t at[3];          // v1.0, v1.1, DC; 0 = no known spot
            const char* bytes;       // nullptr = not found yet
            int delta;
            const char* verify;      // bytes expected at hit + delta, or nullptr
            int readOffset;
            Kind kind;
            int post;
            bool anyCopy = false;    // the game has several copies of this code: with no known spot, take the first
        };

        // clang-format off
        const Entry table[] =
        {
            // ---- From SH2EE ------------------------------------------------
            // GetRoomIDPointer: cmp eax,4 / ja ... then cmp dword ptr [RoomID]
            { Id::RoomId, "RoomId", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x0052A4A0, 0x0052A7D0, 0x0052A0F0 },
              "83 F8 04 0F 87 CE 00 00 00", 0xD7, "83 3D", 2, Kind::Pointer, 0 },

            // GetCutsceneIDPointer: function tail, then mov eax,[CutsceneID]
            { Id::CutsceneId, "CutsceneId", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x004A0293, 0x004A0543, 0x0049FE03 },
              "8B 56 08 89 10 5F 5E 5D 83 C4 50 C3", 0x1D, "A1", 1, Kind::Pointer, 0 },

            // GetEventIndexPointer
            { Id::EventIndex, "EventIndex", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x0043F28A, 0x0043F44A, 0x0043F44A },
              "5E B8 01 00 00 00 5B C3 8B FF", -0x35, nullptr, 0, Kind::Pointer, 0 },

            // GetMenuEventPointer
            { Id::MenuEvent, "MenuEvent", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x0044765D, 0x004477FD, 0x004477FD },
              "83 C4 04 33 F6 56 6A 01 68 F0 00 00 00 68 00 01 00 00 6A 1A 50 E8", -0x3E, nullptr, 0, Kind::Pointer, 0 },

            // GetFullscreenImageEventPointer
            { Id::FullscreenImageEvent, "FullscreenImageEvent", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x0048AFD6, 0x0048B276, 0x0048B486 },
              "33 C0 85 C9 0F 94 C0 C3 90 90 D9 44 24 04 D8 64 24 0C D9 1D", -0x37, nullptr, 0, Kind::Pointer, 0 },

            // GetLoadingScreenPointer
            { Id::LoadingScreen, "LoadingScreen", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x00406C13, 0x00406C13, 0x00406C23 },
              "DF E0 F6 C4 41 75 23 E8", 0x14, nullptr, 0, Kind::Pointer, 0 },

            // GetTransitionStatePointer
            { Id::TransitionState, "TransitionState", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x0048E87B, 0x0048EB1B, 0x0048ED2B },
              "83 F8 19 7E 72 83 F8 1A 75 05 BF 01 00 00 00 39 1D", 0x2A, nullptr, 0, Kind::Pointer, 0 },

            // GetJamesPosXPointer: X here, Y at +4, Z at +8
            { Id::JamesPosX, "JamesPosX", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x00538070, 0x005383A0, 0x00537CC0 },
              "4A 8D 88 CC 02 00 00 89 88 94 01 00 00 8B C1 75 EF 33 C9 89 88 94 01 00 00 B8", -0x10, nullptr, 0, Kind::Pointer, 0x1C },

            // GetInGameCameraPosYPointer: Y here, X at -4, Z at +4
            { Id::CameraPosY, "CameraPosY", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x005155ED, 0x0051591D, 0x0051523D },
              "8B 08 8B 50 04 8B 40 08 89 44 24 0C A1", 0x17, nullptr, 0, Kind::Pointer, 0 },

            // GetCameraFOVPointer
            { Id::CameraFov, "CameraFov", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x0048978E, 0x00489A2E, 0x00489C3E },
              "8D 7C 24 3C 50 F3 A5 E8", 0x0E, nullptr, 0, Kind::Pointer, 0 },

            // GetControlTypePointer
            { Id::ControlType, "ControlType", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x004676E9, 0x00467989, 0x00467B99 },
              "83 C4 10 68 B8 01 00 00 6A 1E", 0x16, nullptr, 0, Kind::Pointer, 0 },

            // GetSearchViewFlagPointer
            { Id::SearchViewFlag, "SearchViewFlag", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x0051F7A2, 0x0051FAD2, 0x0051F3F2 },
              "83 C4 08 5F 5E 83 C8 20 5D", 0x0A, nullptr, 0, Kind::Pointer, 1 },

            // GetEnableInputPointer
            { Id::EnableInput, "EnableInput", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x0048C005, 0x0048C2A5, 0x0048C4B5 },
              "C1 E0 04 03 C1 8B 40 0C 8B F0", -0x12, nullptr, 0, Kind::Pointer, 0 },

            // GetBoatFlagPointer. Short pattern, so only ever searched near its spot.
            { Id::BoatFlag, "BoatFlag", "SH2EE", "SH2EE: 1.0, 1.1, DC",
              { 0x005A58D1, 0x005A6181, 0x005A5AA1 },
              "66 89 72 FE", -0x3C, nullptr, 0, Kind::Pointer, 0xB2 },

            // ---- New reverse engineering, see RE_NOTES.md --------------------
            // Static RE on v1.0 (sh2pc.exe sha256 f31a2217...). v1.1 and DC have no
            // known spot yet, so the resolver searches the whole .text for a
            // unique match there.

            // Start of the function that turns the committed camera matrix into
            // the drawn view (0x51FE50 on v1.0). Every camera mode reaches it with
            // a tail jump. We hook it and write our matrix before it runs.
            { Id::FrameHook, "FrameHook", "new RE", "static: 1.0",
              { 0x0051FE50, 0, 0 },
              "68 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 8B 0D ? ? ? ? 8B 15 ? ? ? ? A3 ? ? ? ? A1 ? ? ? ? 68 ? ? ? ? 68", 0, nullptr, 0, Kind::Code, 0 },

            // Game camera look-at point, read from the solver's tail (0x51FC14):
            // mov esi, eye / mov edi, target / call
            { Id::CameraTarget, "CameraTarget", "new RE", "static: 1.0",
              { 0x0051FC14, 0, 0 },
              "BE ? ? ? ? BF ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 8B 54 24 20 25 80 00 00 00", 0, nullptr, 6, Kind::Pointer, 0 },

            // Camera world matrix the view is built from, read from the setter
            // at 0x51FEA0 (mov edi, matrix / rep movsd). The dword before it is
            // a flag the setter clears.
            { Id::ViewMatrix, "ViewMatrix", "new RE", "static: 1.0",
              { 0x0051FEA0, 0, 0 },
              "8B 44 24 04 56 8B 74 24 0C 57 B9 10 00 00 00 BF ? ? ? ? C7 05", 0, nullptr, 0x10, Kind::Pointer, 0 },

            { Id::CullView,        "CullView",        "new RE", "none", { 0, 0, 0 }, nullptr, 0, nullptr, 0, Kind::Pointer, 0 },

            // James's heading: same actor as SH2EE's James position (actor + 0x1C),
            // field + 0x30. Radians, yaw 0 along +Z, growing towards +X.
            { Id::JamesYaw, "JamesYaw", "new RE", "static: 1.0",
              { 0x00538070, 0x005383A0, 0x00537CC0 },
              "4A 8D 88 CC 02 00 00 89 88 94 01 00 00 8B C1 75 EF 33 C9 89 88 94 01 00 00 B8", -0x10, nullptr, 0, Kind::Pointer, 0x30 },

            // James's health: same actor as SH2EE's James position, field + 0x13C.
            // 0x589FF5 clamps it against 0.6 x the field at + 0x140 (max health).
            { Id::JamesHealth, "JamesHealth", "new RE", "static: 1.0",
              { 0x00538070, 0x005383A0, 0x00537CC0 },
              "4A 8D 88 CC 02 00 00 89 88 94 01 00 00 8B C1 75 EF 33 C9 89 88 94 01 00 00 B8", -0x10, nullptr, 0, Kind::Pointer, 0x13C },

            // Camera mode switch in the per-frame camera function (0x5193A0):
            // mov eax, [mode] / cmp eax, 3 / ja / jmp [table]. 0 = normal follow.
            { Id::CameraMode, "CameraMode", "new RE", "static: 1.0",
              { 0x005193A0, 0, 0 },
              "81 EC 44 01 00 00 E8 ? ? ? ? A1 ? ? ? ? 83 F8 03 0F 87 ? ? ? ? FF 24 85", 0, nullptr, 0xC, Kind::Pointer, 0 },

            // James's action state (01FB7CE4 on v1.0), from cmp dword ptr [state], 0x1C
            // at 0x547070. 0x1A to 0x1C is the combat block the game checks
            // together with the equipped weapon; read here as "weapon raised".
            { Id::AimState, "AimState", "new RE", "static: 1.0",
              { 0x00547070, 0, 0 },
              "83 3D ? ? ? ? 1C 74 0A A1 ? ? ? ? A3 ? ? ? ? 0F B6 05", 0, nullptr, 2, Kind::Pointer, 0 },

            // Line against floors (cl_main.c), 0x526910 on v1.0. Found
            // after the jump that ends the function before it, since the function
            // after it (0x5269D0) starts with the same bytes. Result: + 0 hit flag,
            // + 4 hit point, + 0x14 surface plane, + 0x24 face. James's floor probe
            // at 0x52EF60 uses it the same way.
            { Id::SegmentQuery, "SegmentQuery", "new RE", "static: 1.0",
              { 0x00526903, 0, 0 },
              "E9 ? ? ? ? 90 90 90 90 90 90 90 90 53 55 8B 6C 24 14 D9 45 00 56 57 8B 7C 24 20 D8 27 8B 5C 24 14", 0xD, nullptr, 0, Kind::Code, 0 },

            // The full line query (0x526A90 on v1.0), the one enemies use for line
            // of sight (0x4A74DC). Three face lists per collision group: + 0x60
            // tested by 0x523860, + 0xA0 by 0x524B60, + 0x120 by 0x524C90. Same
            // result layout as SegmentQuery. SegmentQuery only tests + 0x20, the
            // floors, which is why walls did not stop the camera with it alone.
            { Id::LineQuery, "LineQuery", "new RE", "static: 1.0",
              { 0x00526A90, 0, 0 },
              "53 55 8B 6C 24 10 D9 45 00 56 8B 74 24 18 D8 26 57 D9 45 04 8B 7C 24 14", 0, nullptr, 0, Kind::Code, 0 },

            // First auto-aim pick (0x542910 on v1.0), through its call at 0x534068:
            // if James may target and has no target, target = pick(player).
            { Id::TargetSelect, "TargetSelect", "new RE", "static: 1.0",
              { 0x00534050, 0, 0 },
              "A0 ? ? ? ? 84 C0 74 1C A1 ? ? ? ? 85 C0 75 13 A1 ? ? ? ? 50 E8 ? ? ? ? 83 C4 04 A3 ? ? ? ? C3", 0, nullptr, 0x18, Kind::CallTarget, 0 },
            { Id::AimTarget, "AimTarget", "new RE", "static: 1.0",
              { 0x00534050, 0, 0 },
              "A0 ? ? ? ? 84 C0 74 1C A1 ? ? ? ? 85 C0 75 13 A1 ? ? ? ? 50 E8 ? ? ? ? 83 C4 04 A3 ? ? ? ? C3", 0, nullptr, 0x21, Kind::Pointer, 0 },

            // Rebuilds the projection matrix from the FOV value (0x5202B0 on
            // v1.0). No arguments. Every place the game changes the FOV calls it.
            { Id::ProjectionUpdate, "ProjectionUpdate", "new RE", "static: 1.0",
              { 0x005202B0, 0, 0 },
              "56 57 E8 ? ? ? ? B9 10 00 00 00 8B F0 BF ? ? ? ? F3 A5 5F 5E C3", 0, nullptr, 0, Kind::Code, 0 },

            // Per-zone FOV target (0x51D2B0 on v1.0 sets it, 448 by default);
            // 0x51D340 eases the FOV value towards it over a few frames. This is
            // why the game's view zooms when its camera changes angle.
            { Id::FovTarget, "FovTarget", "new RE", "static: 1.0",
              { 0x0051D2B0, 0, 0 },
              "D9 44 24 04 D8 1D ? ? ? ? DF E0 F6 C4 44 7A 0C C7 05 ? ? ? ? 00 00 E0 43", 0, nullptr, 0x13, Kind::Pointer, 0 },

            // 2D movement (0x547FA0 on v1.0) asks the camera for its eye
            // (0x519B60) and for a point along its view (0x519AA0), and walks
            // relative to the line between them. Both are found through those
            // two calls, so the small getters never need their own pattern.
            { Id::CameraEyeGetter, "CameraEyeGetter", "new RE", "static: 1.0",
              { 0x00547FDA, 0, 0 },
              "8D 44 24 18 50 E8 ? ? ? ? 8D 4C 24 0C 51 E8 ? ? ? ? 83 C4 08 E8 ? ? ? ? 85 C0", 0, nullptr, 5, Kind::CallTarget, 0 },
            { Id::CameraPointGetter, "CameraPointGetter", "new RE", "static: 1.0",
              { 0x00547FDA, 0, 0 },
              "8D 44 24 18 50 E8 ? ? ? ? 8D 4C 24 0C 51 E8 ? ? ? ? 83 C4 08 E8 ? ? ? ? 85 C0", 0, nullptr, 0xF, Kind::CallTarget, 0 },

            // ---- Minimap, photo mode and the overlay (static RE on v1.0) ----

            // The device, from the main loop's TestCooperativeLevel check
            // (0x4067F3 on v1.0): call / mov eax, [device] / mov edx, [eax] / push eax / call [edx + 0x0C]
            { Id::Device, "Device", "new RE", "static: 1.0",
              { 0x004067F3, 0, 0 },
              "E8 ? ? ? ? A1 ? ? ? ? 8B 10 50 FF 52 0C 85 C0 74 ? E8", 0, nullptr, 6, Kind::Pointer, 0 },

            // Map piece lists (0x513110 on v1.0): for a piece kind, each of 8
            // slots of 0x1C bytes gives a pointer when its bit at + 0x10 is set.
            // Kind 3 is collision. Read from mov ecx, [esi * 4 + slots].
            { Id::MapSlots, "MapSlots", "new RE", "static: 1.0",
              { 0x00513110, 0, 0 },
              "BA 01 00 00 00 D3 E2 56 8B F1 84 15 ? ? ? ? 74 10 8B 0C B5", 0, nullptr, 0x15, Kind::Pointer, 0 },

            // The collision walk's start (0x524370 on v1.0, and two copies):
            // mov eax, [loaded] / ... / cmp [ecx + 0x1C], 0 skips disabled pieces
            { Id::MapLoaded, "MapLoaded", "new RE", "static: 1.0",
              { 0x00524370, 0, 0 },
              "A1 ? ? ? ? 53 56 33 DB 33 F6 3B C3 74 2F E8 ? ? ? ? 8B 08 3B CB 74 24 8D 9B 00 00 00 00 39 59 1C 75 0F 89 0C F5", 0, nullptr, 1, Kind::Pointer, 0, true },

            // The line query's walk over the scripted lists (0x523A90 on v1.0,
            // and two copies), the same layout as SH3's
            { Id::ScriptedLists, "ScriptedLists", "new RE", "static: 1.0",
              { 0x00523A90, 0, 0 },
              "83 EC 30 8B 15 ? ? ? ? 33 C0 85 D2 0F 94 C0 55 8B 6C 24 38 C7 44 24 04 00 00 00 00 69 C0 84 00 00 00 8B 88", 0, nullptr, 0x25, Kind::Pointer, 0, true },
            { Id::ScriptedSelector, "ScriptedSelector", "new RE", "static: 1.0",
              { 0x00523A90, 0, 0 },
              "83 EC 30 8B 15 ? ? ? ? 33 C0 85 D2 0F 94 C0 55 8B 6C 24 38 C7 44 24 04 00 00 00 00 69 C0 84 00 00 00 8B 88", 0, nullptr, 5, Kind::Pointer, 0, true },

            // Sets the frame's time step (0x4477C0 on v1.0), called once a frame
            // from the game frame (0x402DFC). It writes the step to the globals
            // the whole game reads; 0x4478A0 is the game's own "no time passes".
            { Id::FrameTimeSet, "FrameTimeSet", "new RE", "static: 1.0",
              { 0x004477C0, 0, 0 },
              "D9 44 24 04 E8 ? ? ? ? D9 44 24 04 D8 35 ? ? ? ? A3 ? ? ? ? A3 ? ? ? ? 8B 44 24 04 8B C8 A3 ? ? ? ? 89 0D ? ? ? ? D9 1D", 0, nullptr, 0, Kind::Code, 0 },
        };
        // clang-format on

        static_assert(sizeof(table) / sizeof(table[0]) == static_cast<size_t>(Id::Count),
            "every Id needs exactly one table entry, in order");

        Resolved results[static_cast<size_t>(Id::Count)];

        uintptr_t resolve(const Entry& e, Version v, const pattern::Section& code)
        {
            const auto bytes = pattern::parse(e.bytes);
            if (bytes.empty())
                return 0;
            const int slot = v == Version::V10 ? 0 : v == Version::V11 ? 1 : 2;
            const uint32_t known = e.at[slot];

            uint8_t* hit = nullptr;
            if (known && pattern::matches(reinterpret_cast<void*>(known), bytes))
                hit = reinterpret_cast<uint8_t*>(known);
            else if (known)
                hit = pattern::find_near(code, bytes, known, 0x1000, 0x1000);
            else if (e.anyCopy)
            {
                const auto all = pattern::find_all(code, bytes);
                hit = all.empty() ? nullptr : all.front();
            }
            else
                hit = pattern::find_unique(code, bytes);
            if (!hit)
                return 0;
            if (known && hit != reinterpret_cast<uint8_t*>(known))
                logfile::line("  %s moved: expected %08X, found %08X", e.name, known, static_cast<unsigned>(reinterpret_cast<uintptr_t>(hit)));

            uint8_t* at = hit + e.delta;
            if (e.verify && !pattern::matches(at, pattern::parse(e.verify)))
                return 0;
            if (e.kind == Kind::Code)
                return reinterpret_cast<uintptr_t>(at);
            if (e.kind == Kind::CallTarget)
            {
                const uint8_t* call = at + e.readOffset;
                if (!pattern::readable(call, 5) || call[0] != 0xE8)
                    return 0;
                int32_t rel = 0;
                std::memcpy(&rel, call + 1, sizeof(rel));
                return reinterpret_cast<uintptr_t>(call + 5 + rel);
            }

            const uint8_t* source = at + e.readOffset;
            if (!pattern::readable(source, sizeof(uint32_t)))
                return 0;
            uint32_t value = 0;
            std::memcpy(&value, source, sizeof(value));
            if (!value)
                return 0;
            return static_cast<uintptr_t>(value) + static_cast<uintptr_t>(e.post);
        }
    }

    Version detect_version()
    {
        // SH2EE's check: the first jump table entries differ per build
        const auto at = reinterpret_cast<const void*>(0x00401005);
        if (!pattern::readable(at, 0x14))
            return Version::Unknown;
        if (std::memcmp(at, "\xE9\x56\x25\x00\x00\xE9\x71\x25\x00\x00\xE9\xFC\x69\x00\x00\xE9\x77\x06\x00\x00", 0x14) == 0)
            return Version::V10;
        if (std::memcmp(at, "\xE9\x56\x25\x00\x00\xE9\x71\x25\x00\x00\xE9\x9C\x6A\x00\x00\xE9\x77\x06\x00\x00", 0x14) == 0)
            return Version::V11;
        if (std::memcmp(at, "\xE9\x66\x25\x00\x00\xE9\x81\x25\x00\x00\xE9\xAC\x6A\x00\x00\xE9\x77\x06\x00\x00", 0x14) == 0)
            return Version::DC;
        return Version::Unknown;
    }

    const char* version_name(Version v)
    {
        switch (v)
        {
        case Version::V10: return "v1.0";
        case Version::V11: return "v1.1";
        case Version::DC: return "Director's Cut";
        default: return "unknown";
        }
    }

    void resolve_all(Version v)
    {
        auto code = pattern::section(nullptr, ".text");
        if (!code.valid())
            code = pattern::image(nullptr);
        int found = 0, missing = 0, pendingCount = 0;
        for (const auto& e : table)
        {
            auto& r = results[static_cast<size_t>(e.id)];
            r.pending = (e.bytes == nullptr);
            r.value = r.pending ? 0 : resolve(e, v, code);
            if (r.pending)
            {
                ++pendingCount;
                logfile::line("  %-20s not found yet (%s)", e.name, e.source);
            }
            else if (r.value)
            {
                ++found;
                logfile::line("  %-20s %08X (%s)", e.name, static_cast<unsigned>(r.value), e.source);
            }
            else
            {
                ++missing;
                logfile::line("  %-20s FAILED: pattern did not match (%s)", e.name, e.source);
            }
        }
        logfile::line("Addresses: %d found, %d failed, %d not found yet", found, missing, pendingCount);
    }

    uintptr_t get(Id id)
    {
        return results[static_cast<size_t>(id)].value;
    }

    bool has(Id id)
    {
        return get(id) != 0;
    }

    bool pending(Id id)
    {
        return results[static_cast<size_t>(id)].pending;
    }

    const char* name(Id id)
    {
        return table[static_cast<size_t>(id)].name;
    }
}
