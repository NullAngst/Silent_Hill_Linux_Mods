// Ported from ThirteenAG's SilentHill3.FusionFix (WidescreenFixesPack,
// source/SilentHill3.FusionFix/System.ixx, GPL-3.0): the registry redirect,
// safe mode, window edge, frame pacing, intro skip, SH2 references and the
// sound fixes. The mirror room cap is ours; Steam006's PC Fix has the same
// cap (LimitFPSInStoreroom), closed source, so this is written from our own
// reading of the game.

#include "fixes.hpp"

#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

#include <algorithm>
#include <cstring>
#include <string>

#include "hook.hpp"
#include "log.hpp"
#include "restored_audio.hpp"
#include "display.hpp"
#include "logic.hpp"
#include "pattern.hpp"

namespace sh3
{
    namespace
    {
        Settings settings;
        Addresses addr;

        // ---- Registry: the install paths come from the game folder ----
        //
        // The game reads its folders from HKLM\SOFTWARE\KONAMI\SILENT HILL 3,
        // which a copied install (every Bottles setup) does not have.

        uint8_t installKeyTag;
        HKEY install_key() { return reinterpret_cast<HKEY>(&installKeyTag); }

        decltype(&RegOpenKeyExA) realOpenEx = nullptr;
        decltype(&RegQueryValueExA) realQuery = nullptr;
        decltype(&RegOpenKeyA) realOpen = nullptr;
        decltype(&RegCloseKey) realClose = nullptr;

        bool is_install_key(HKEY root, LPCSTR name)
        {
            return root == HKEY_LOCAL_MACHINE && name && _stricmp(name, "SOFTWARE\\KONAMI\\SILENT HILL 3") == 0;
        }

        LSTATUS WINAPI reg_open(HKEY root, LPCSTR name, PHKEY key)
        {
            if (!is_install_key(root, name))
                return realOpen(root, name, key);
            if (!key)
                return ERROR_INVALID_PARAMETER;
            *key = install_key();
            return ERROR_SUCCESS;
        }

        LSTATUS WINAPI reg_open_ex(HKEY root, LPCSTR name, DWORD options, REGSAM access, PHKEY key)
        {
            if (!is_install_key(root, name))
                return realOpenEx(root, name, options, access, key);
            return reg_open(root, name, key);
        }

        LSTATUS WINAPI reg_query(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
        {
            if (key != install_key())
                return realQuery(key, name, reserved, type, data, size);
            if (reserved || !name || !size)
                return ERROR_INVALID_PARAMETER;
            const bool save = _stricmp(name, "save") == 0;
            if (!save && _stricmp(name, "movie") != 0 && _stricmp(name, "sound") != 0 &&
                _stricmp(name, "data") != 0 && _stricmp(name, "installdir") != 0)
                return ERROR_FILE_NOT_FOUND;

            char exe[MAX_PATH * 2] = {};
            GetModuleFileNameA(nullptr, exe, sizeof(exe));
            std::string path = exe;
            path.erase(path.find_last_of("\\/") + 1);
            if (save)
                path += "savedata\\";
            const auto bytes = static_cast<DWORD>(path.size() + 1);
            const DWORD capacity = data ? *size : 0;
            *size = bytes;
            if (type)
                *type = REG_SZ;
            if (data && capacity < bytes)
                return ERROR_MORE_DATA;
            if (data)
                std::memcpy(data, path.c_str(), bytes);
            return ERROR_SUCCESS;
        }

        LSTATUS WINAPI reg_close(HKEY key)
        {
            return key == install_key() ? ERROR_SUCCESS : realClose(key);
        }

        void redirect_registry()
        {
            const bool ok =
                hook::patch_slot(hook::iat_slot(nullptr, "advapi32.dll", "RegOpenKeyExA"), reinterpret_cast<void*>(&reg_open_ex), reinterpret_cast<void**>(&realOpenEx)) &&
                hook::patch_slot(hook::iat_slot(nullptr, "advapi32.dll", "RegQueryValueExA"), reinterpret_cast<void*>(&reg_query), reinterpret_cast<void**>(&realQuery)) &&
                hook::patch_slot(hook::iat_slot(nullptr, "advapi32.dll", "RegOpenKeyA"), reinterpret_cast<void*>(&reg_open), reinterpret_cast<void**>(&realOpen)) &&
                hook::patch_slot(hook::iat_slot(nullptr, "advapi32.dll", "RegCloseKey"), reinterpret_cast<void*>(&reg_close), reinterpret_cast<void**>(&realClose));
            logfile::line("Registry: install paths %s", ok ? "come from the game folder" : "NOT redirected (imports not found)");
        }

        // ---- Frame pacing and the mirror room ----

        void(__cdecl* realFrameWait)() = nullptr;
        bool wasInMirrorRoom = false;
        int currentLimit = 60;
        bool currentNative = true;

        bool in_cutscene()
        {
            return addr.renderMode && *addr.renderMode == 2;
        }

        void __cdecl frame_wait()
        {
            const bool inMirror = addr.room && addr.mirrorRoom && *addr.room == static_cast<int32_t>(addr.mirrorRoom);
            if (inMirror != wasInMirrorRoom)
            {
                wasInMirrorRoom = inMirror;
                if (settings.mirrorRoomCap && effective_limit(settings.fpsLimit, true, true) != settings.fpsLimit)
                    logfile::line(inMirror ? "Mirror room: holding 30 FPS" : "Left the mirror room: back to the normal frame limit");
            }
            currentLimit = effective_limit(settings.fpsLimit, settings.mirrorRoomCap, inMirror);
            currentNative = native_pacing(currentLimit, in_cutscene());
            *addr.frameTicks = frame_ticks(*addr.frameTicks, currentLimit, currentNative);
            realFrameWait();
        }

        // The tick setter: integer ticks of the frame in; the frame's tick
        // count, tick float, seconds and rate out. Outside native pacing each
        // frame advances the game by the time that really passed, in
        // fractions of a tick, which nearly all of the game reads as a float.
        void(__cdecl* realTicks)(int) = nullptr;
        int32_t* nTicks = nullptr;
        int32_t* nTicksCopy = nullptr;
        float* fTicks = nullptr;
        float* fTicksCopy = nullptr;
        float* fSeconds = nullptr;
        float* fRate = nullptr;

        bool frozen = false;
        bool ticksHooked = false;

        void freeze_ticks()
        {
            if (!frozen)
                return;
            *nTicks = 0;
            *nTicksCopy = 0;
            *fTicks = 0.0f;
            *fTicksCopy = 0.0f;
            *fSeconds = 0.0f;   // as the game's own debug pause leaves it; the rate keeps its last value
        }

        void __cdecl ticks(int count)
        {
            static LARGE_INTEGER frequency{}, previous{};
            static double remainder = 0.0;
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            const double elapsed = previous.QuadPart ? double(now.QuadPart - previous.QuadPart) / double(frequency.QuadPart) : 0.0;
            previous = now;

            if (currentNative)
            {
                remainder = 0.0;
                realTicks(count);
                freeze_ticks();
                return;
            }
            realTicks(1);       // the debug pause and the 50 Hz mode decide as before
            if (*fTicks <= 0.0f)
                return;         // paused
            if (frozen)
            {
                freeze_ticks();
                return;
            }
            const double tick = *fSeconds;      // one tick in seconds: 1/60, or 1/50 in the 50 Hz mode
            // A frame advances at most three ticks, as the game allows; a long stall does not jump ahead
            const double frameTicks = std::clamp(elapsed / tick, 0.01, 3.0);
            remainder += frameTicks;
            const int whole = int(remainder);
            remainder -= whole;
            *nTicks = whole;
            *nTicksCopy = whole;
            *fTicks = float(frameTicks);
            *fTicksCopy = float(frameTicks);
            *fSeconds = float(frameTicks * tick);
            *fRate = float(1.0 / (frameTicks * tick));
        }

        bool hook_ticks()
        {
            const auto text = pattern::section(nullptr, ".text");
            uint8_t* at = pattern::find_unique(text, pattern::parse("56 8B 74 24 08 83 FE 01 7F 09 BE 01 00 00 00 89 74 24 08 A1"));
            if (!at)
                return false;
            auto field = [&](int offset)
            {
                uint32_t value = 0;
                std::memcpy(&value, at + offset, sizeof(value));
                return reinterpret_cast<void*>(static_cast<uintptr_t>(value));
            };
            nTicks = static_cast<int32_t*>(field(0x7C));
            nTicksCopy = static_cast<int32_t*>(field(0x82));
            fTicks = static_cast<float*>(field(0x88));
            fTicksCopy = static_cast<float*>(field(0x92));
            fSeconds = static_cast<float*>(field(0xAF));
            fRate = static_cast<float*>(field(0xBF));
            return hook::create(at, &ticks, &realTicks);
        }

        // ---- Sound ----

        // Wine's DirectSound has no effects (DSBCAPS_CTRLFX), and the game
        // dropped every sound whose buffer asked for them: silent footsteps,
        // doors and monsters. Those buffers now come without the reverb.
        using CreateBufferFn = HRESULT(STDMETHODCALLTYPE*)(IDirectSound8*, LPCDSBUFFERDESC, LPDIRECTSOUNDBUFFER*, LPUNKNOWN);
        CreateBufferFn realCreateBuffer = nullptr;
        decltype(&DirectSoundCreate8) realSoundCreate = nullptr;
        int dryBuffers = 0;

        HRESULT STDMETHODCALLTYPE create_buffer(IDirectSound8* ds, LPCDSBUFFERDESC desc, LPDIRECTSOUNDBUFFER* buffer, LPUNKNOWN outer)
        {
            if (!desc)
                return realCreateBuffer(ds, desc, buffer, outer);
            DSBUFFERDESC mine = *desc;
            restored::prepare_buffer(mine);
            HRESULT result = realCreateBuffer(ds, &mine, buffer, outer);
            if (FAILED(result) && settings.soundFixes && (mine.dwFlags & DSBCAPS_CTRLFX))
            {
                mine.dwFlags &= ~DSBCAPS_CTRLFX;
                result = realCreateBuffer(ds, &mine, buffer, outer);
                if (SUCCEEDED(result) && dryBuffers++ == 0)
                    logfile::line("Sound: DirectSound effects unavailable, playing sounds without reverb");
            }
            if (SUCCEEDED(result) && buffer && !(mine.dwFlags & DSBCAPS_PRIMARYBUFFER))
                restored::buffer_created(*buffer);
            return result;
        }

        HRESULT WINAPI sound_create(LPCGUID device, LPDIRECTSOUND8* out, LPUNKNOWN outer)
        {
            HRESULT result = realSoundCreate(device, out, outer);
            if (SUCCEEDED(result) && out && *out)
                restored::device_created(*out);
            if (SUCCEEDED(result) && out && *out && !realCreateBuffer)
            {
                auto vtable = *reinterpret_cast<void***>(*out);
                realCreateBuffer = reinterpret_cast<CreateBufferFn>(vtable[3]);
                void* mine = reinterpret_cast<void*>(&create_buffer);
                hook::write(&vtable[3], &mine, sizeof(mine));
            }
            return result;
        }

        unsigned(__cdecl* serviceSound)() = nullptr;

        // The two startup waits spin on the sound worker; let it run
        unsigned __cdecl service_while_waiting()
        {
            Sleep(1);
            return serviceSound();
        }

        void sound_fixes()
        {
            void** slot = hook::iat_slot(nullptr, "dsound.dll", nullptr, 11);   // DirectSoundCreate8 is ordinal 11
            const bool create = hook::patch_slot(slot, reinterpret_cast<void*>(&sound_create), reinterpret_cast<void**>(&realSoundCreate));

            bool reverb = false;
            if (addr.reverbCheck)
            {
                const uint8_t jmp = 0xEB;   // jge -> jmp: a failed reverb setup no longer stops the sound
                reverb = hook::write(addr.reverbCheck + 10, &jmp, 1);
            }

            bool waits = false;
            if (addr.partitionWait && addr.waveCacheWait)
            {
                serviceSound = reinterpret_cast<unsigned(__cdecl*)()>(hook::branch_target(addr.partitionWait + 8));
                waits = serviceSound &&
                    hook::write_call(addr.partitionWait + 8, reinterpret_cast<void*>(&service_while_waiting)) &&
                    hook::write_call(addr.waveCacheWait + 10, reinterpret_cast<void*>(&service_while_waiting));
            }

            bool affinity = false;
            if (addr.audioAffinity)    // only the audio workers stay on one core
                affinity = hook::write_jump(addr.audioAffinity + 0x0F, addr.audioAffinity + 0x2F);

            logfile::line("Sound: effects fallback %s, reverb check %s, startup waits %s, game thread affinity %s",
                create ? "on" : "NOT SET", reverb ? "on" : "NOT SET", waits ? "on" : "NOT SET", affinity ? "free" : "NOT SET");
        }

        int sh2_references()
        {
            return settings.sh2References ? 1 : 0;
        }

        const char* yes(bool ok) { return ok ? "on" : "NOT SET"; }
    }

    void install_fixes(const Settings& s, const Addresses& a)
    {
        settings = s;
        addr = a;

        // The game finds its data relative to the working directory
        wchar_t exe[MAX_PATH * 2] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
        std::wstring folder = exe;
        folder.erase(folder.find_last_of(L"\\/") + 1);
        SetCurrentDirectoryW(folder.c_str());

        redirect_registry();

        // Safe mode: the game empties savedata\disp.ini at start and only
        // writes it again on a clean exit, so a crash reset the display
        // settings and showed a warning. The file is no longer emptied.
        bool safe = false;
        if (addr.safeMode)
        {
            const uint32_t zero = 0;
            safe = hook::write(addr.safeMode + 1, &zero, sizeof(zero)) && hook::write_jump(addr.safeMode + 5, addr.safeMode + 0x2F);
        }

        bool edge = false;
        if (addr.windowStyle)
        {
            const uint32_t zero = 0;
            edge = hook::write(addr.windowStyle + 1, &zero, sizeof(zero));
        }

        // Steady 60 FPS: the pacing counted a frame late and kept falling
        // back to 30 (dec edx -> inc edx)
        bool pacing = false;
        if (addr.pacing)
        {
            const uint8_t inc = 0x42;
            pacing = hook::write(addr.pacing, &inc, 1);
        }

        const bool wait = hook::create(addr.frameWait, &frame_wait, &realFrameWait);
        const bool tickHook = hook_ticks();
        ticksHooked = tickHook;
        // 30 also caps the presentation rate in case the native timer has a late frame to catch up
        display::on_present().push_back([]()
        {
            display::set_frame_limit(present_limit(currentLimit, currentNative));
        });

        bool intro = !settings.skipIntro;
        if (settings.skipIntro && addr.firstBoot)
        {
            const uint8_t zero = 0;
            intro = hook::write(addr.firstBoot + 0x12, &zero, 1);
        }

        bool reference = false;
        if (addr.sh2Reference)
            reference = hook::write_jump(addr.sh2Reference, reinterpret_cast<void*>(&sh2_references));

        char limitText[32];
        if (settings.fpsLimit == 0)
            std::strcpy(limitText, "unlimited");
        else if (settings.fpsLimit < 0)
            std::strcpy(limitText, "the monitor's rate");
        else
            wsprintfA(limitText, "%d FPS", settings.fpsLimit);
        logfile::line("Fixes: safe mode %s, window edge %s, steady pacing %s, frame limit %s and %s (%s, mirror room cap %s), "
                      "intro %s, SH2 references %s (%s)",
            yes(safe), yes(edge), yes(pacing), yes(wait), tickHook ? "variable ticks on" : "variable ticks NOT SET", limitText,
            settings.mirrorRoomCap ? "on" : "off",
            settings.skipIntro ? (intro ? "skipped" : "NOT SKIPPED") : "shown", yes(reference),
            settings.sh2References ? "kept" : "off");

        if (settings.soundFixes)
            sound_fixes();
        else
        {
            logfile::line("Sound: fixes off (SoundFixes = 0)");
            // the restored audio still needs the DirectSound hooks
            if (restored::wants_sound_hooks())
                hook::patch_slot(hook::iat_slot(nullptr, "dsound.dll", nullptr, 11), reinterpret_cast<void*>(&sound_create),
                    reinterpret_cast<void**>(&realSoundCreate));
        }
    }

    bool set_frozen(bool on)
    {
        if (!ticksHooked)
            return false;
        frozen = on;
        return true;
    }
}
