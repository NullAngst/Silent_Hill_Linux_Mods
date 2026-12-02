// Steam006's PC Fix has these, closed source; everything here comes from our
// own reading of sh3.exe (see RE_NOTES.md), none of its code.

#include "extras.hpp"

#include <windows.h>

#include <cstring>

#include "display.hpp"
#include "hook.hpp"
#include "log.hpp"
#include "pattern.hpp"
#include "text.hpp"

namespace sh3
{
    namespace
    {
        Settings settings;
        Addresses addr;

        // ---- Audio wake-ups ----
        //
        // The sound worker sleeps on a manual-reset event (WaitForSingleObject,
        // no timeout) and the game wakes it with PulseEvent. PulseEvent only
        // wakes threads that are waiting at that instant: a pulse that comes
        // while the worker is busy is lost, and it sleeps until the next one.
        // Microsoft documents PulseEvent as unreliable for this reason. Here a
        // pulse sets the event instead, and the worker's wait clears it once
        // it wakes, so no wake-up is ever lost.

        HANDLE* audioEvent = nullptr;
        decltype(&PulseEvent) realPulseEvent = nullptr;
        decltype(&WaitForSingleObject) realWaitForSingleObject = nullptr;

        BOOL WINAPI pulse_event(HANDLE event)
        {
            if (audioEvent && event == *audioEvent && event)
                return SetEvent(event);
            return realPulseEvent(event);
        }

        DWORD WINAPI wait_for_single_object(HANDLE handle, DWORD milliseconds)
        {
            const DWORD result = realWaitForSingleObject(handle, milliseconds);
            if (result == WAIT_OBJECT_0 && audioEvent && handle == *audioEvent && handle)
                ResetEvent(handle);
            return result;
        }

        // ---- Message text ----
        //
        // The game keeps the current message files in two fixed buffers
        // (system and area text). Every frame each buffer is checked against
        // the original English files (size and hash, see text.cpp); a match is
        // rebuilt in place with the fixes. A fixed file no longer matches, so
        // it is left alone until the game loads a file into that buffer again.
        //
        // Wish House: the English text calls the cult's orphanage "Hope
        // House"; Silent Hill 4 and the rest of the series call it Wish House,
        // and so did Steam006's fix. Typos: our own corrections, plus the sewer
        // line the English release left out.

        uint8_t* messageBuffers[2] = {};
        constexpr size_t MessageBufferSize = 0xA000;
        unsigned textGroups = 0;
        bool loggedFile[300] = {};

        void fix_text()
        {
            for (uint8_t* buffer : messageBuffers)
            {
                int hits = 0;
                const text::Known* k = text::fix_buffer(buffer, MessageBufferSize, textGroups, hits);
                if (k && k->index < sizeof(loggedFile) && !loggedFile[k->index])
                {
                    loggedFile[k->index] = true;
                    logfile::line("Text: %d fix%s in %s", hits, hits == 1 ? "" : "es", k->name);
                }
            }
        }

        // ---- God mode: Heather's health never goes down ----

        float* lastPlayer = nullptr;
        float lastHealth = 0.0f;

        // ---- Action and riddle levels ----

        uint8_t* actionLevel = nullptr;
        uint8_t* riddleLevel = nullptr;
        int loggedAction = -1, loggedRiddle = -1;

        const char* action_name(int level)
        {
            static const char* const names[] = { "?", "Easy", "Normal", "Hard", "Extreme 1", "Extreme 2", "Extreme 3", "Extreme 4",
                                                  "Extreme 5", "Extreme 6", "Extreme 7", "Extreme 8", "Extreme 9", "Extreme X" };
            return level >= 1 && level <= 13 ? names[level] : "?";
        }

        const char* riddle_name(int level)
        {
            static const char* const names[] = { "Easy", "Normal", "Hard" };
            return level >= 0 && level <= 2 ? names[level] : "?";
        }

        void every_frame()
        {
            if (textGroups)
                fix_text();

            float* p = addr.player && *addr.player ? reinterpret_cast<float*>(*addr.player) : nullptr;

            if (settings.godMode && p)
            {
                float& health = p[0x180 / 4];
                if (p != lastPlayer)
                {
                    lastPlayer = p;
                    lastHealth = health;
                }
                else if (health < lastHealth && lastHealth > 0.0f)
                    health = lastHealth;
                else
                    lastHealth = health;
            }

            if (p && actionLevel && riddleLevel)
            {
                if (settings.actionLevel >= 1 && settings.actionLevel <= 13)
                    *actionLevel = static_cast<uint8_t>(settings.actionLevel);
                if (settings.riddleLevel >= 0 && settings.riddleLevel <= 2)
                    *riddleLevel = static_cast<uint8_t>(settings.riddleLevel);
                if (*actionLevel != loggedAction || *riddleLevel != loggedRiddle)
                {
                    loggedAction = *actionLevel;
                    loggedRiddle = *riddleLevel;
                    logfile::line("Difficulty: action level %d (%s), riddle level %d (%s)%s", loggedAction, action_name(loggedAction),
                        loggedRiddle, riddle_name(loggedRiddle),
                        settings.actionLevel || settings.riddleLevel != 3 ? ", set by sh3_linux.ini" : ", the save's own");
                }
            }
        }

        // ---- Cheats ----
        //
        // Items: the game's consume function (0x496A20) takes an item number;
        // numbers 9 to 21 are counted items (loaded rounds, spare ammo, health
        // drinks and the like), kept as 16-bit counts at 0x712CA8E. It
        // decrements the count and reports whether any are left. Infinite
        // skips the decrement, so firing, reloading and healing never use
        // anything up. Key items, which are not counted, are used up as usual.
        //
        // Costumes: the Extra Costume screen's check (0x5D7F90) encodes the
        // typed password and compares it with a table of 12, returning the
        // costume's number or -1. With the bypass, any password gives the next
        // costume in turn (0 to 11, then round again); one you already have
        // just says so, and the next try gives the one after.

        int __cdecl any_password()
        {
            static int next = 0;
            const int costume = next;
            next = (next + 1) % 12;
            logfile::line("Costume password: any password accepted, costume %d", costume);
            return costume;
        }

        // ---- Main menu background ----
        //
        // The game loads its pictures by number from a table of paths
        // (0x6D0A48) through one function (0x4DC560). The title screen is 0x6E
        // (sys_title.tex) or 0x6F (sys_title_tv.tex); 4 is am11_phh.tex, the
        // photo of Harry and Heather from the apartment, which Steam006 also
        // offered as the menu background.

        int(__cdecl* realLoadPicture)(int, int) = nullptr;

        int __cdecl load_picture(int index, int arg)
        {
            if (index == 0x6E || index == 0x6F)
                index = 4;
            return realLoadPicture(index, arg);
        }

        uint8_t* find(const char* name, const char* bytes)
        {
            uint8_t* hit = pattern::find_unique(pattern::section(nullptr, ".text"), pattern::parse(bytes));
            if (!hit)
                logfile::line("  %-15s NOT FOUND", name);
            return hit;
        }

        template<class T>
        T* pointer_at(const uint8_t* at)
        {
            uint32_t value = 0;
            std::memcpy(&value, at, sizeof(value));
            return reinterpret_cast<T*>(static_cast<uintptr_t>(value));
        }
    }

    void install_extras(const Settings& s, const Addresses& a)
    {
        settings = s;
        addr = a;
        logfile::line("Extras:");

        bool pulse = false;
        if (s.audioPulseFix)
        {
            if (uint8_t* create = find("AudioEvent", "53 BF 01 00 00 00 53 57 53 89 0D ? ? ? ? 89 15 ? ? ? ? 89 1D ? ? ? ? 89 1D ? ? ? ? FF 15 ? ? ? ? A3"))
            {
                audioEvent = pointer_at<HANDLE>(create + 0x28);
                void* old = nullptr;
                pulse = hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "PulseEvent"), reinterpret_cast<void*>(&pulse_event), &old);
                realPulseEvent = reinterpret_cast<decltype(realPulseEvent)>(old);
                pulse = pulse && hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "WaitForSingleObject"),
                    reinterpret_cast<void*>(&wait_for_single_object), &old);
                realWaitForSingleObject = reinterpret_cast<decltype(realWaitForSingleObject)>(old);
            }
        }

        if (uint8_t* newGame = find("Difficulty", "51 B0 01 A2 ? ? ? ? A2 ? ? ? ? A2 ? ? ? ? 0F B6 05 ? ? ? ? 50 C6 05 ? ? ? ? 02"))
        {
            riddleLevel = pointer_at<uint8_t>(newGame + 4);
            actionLevel = pointer_at<uint8_t>(newGame + 0x1C);
        }

        bool infinite = false;
        if (s.infinite)
        {
            if (uint8_t* consume = find("ItemConsume", "8B 4C 24 04 83 F9 09 7C ? 83 F9 15 7F ? 66 FF 0C 4D ? ? ? ? 66 83 3C 4D"))
            {
                const uint8_t nops[8] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
                infinite = hook::write(consume + 0x0E, nops, sizeof(nops));
            }
        }

        bool bypass = false;
        if (s.bypassPassword)
        {
            if (uint8_t* check = find("CostumePassword", "83 EC 10 53 55 0F B6 2D ? ? ? ? 56 57 33 DB"))
                bypass = hook::write_jump(check, reinterpret_cast<void*>(&any_password));
        }

        bool menuPhoto = false;
        if (s.menuPhoto)
        {
            if (uint8_t* loadPicture = find("LoadPicture", "51 8B 44 24 08 8B 0C 85 ? ? ? ? 53 55 56 57 51 E8"))
                menuPhoto = hook::create(loadPicture, &load_picture, &realLoadPicture);
        }

        textGroups = (s.textFixes ? text::Typos : 0u) | (s.wishHouse ? text::WishHouse : 0u);
        if (textGroups)
        {
            uint8_t* a = find("MessagesSystem", "89 35 ? ? ? ? 89 3D ? ? ? ? BB ? ? ? ? EB 25 3B 35");
            uint8_t* b = find("MessagesArea", "89 35 ? ? ? ? 89 3D ? ? ? ? BB ? ? ? ? 8B C7 83 E8 06");
            messageBuffers[0] = a ? pointer_at<uint8_t>(a + 13) : nullptr;
            messageBuffers[1] = b ? pointer_at<uint8_t>(b + 13) : nullptr;
        }

        display::on_present().push_back(&every_frame);

        const bool buffers = messageBuffers[0] && messageBuffers[1];
        logfile::line("Extras: audio wake-up fix %s, text fixes %s, Wish House %s, god mode %s, infinite items %s, any costume password %s, "
            "menu photo %s, action level %s, riddle level %s",
            s.audioPulseFix ? (pulse ? "on" : "NOT SET") : "off", s.textFixes ? (buffers ? "on" : "NOT SET") : "off",
            s.wishHouse ? (buffers ? "on" : "NOT SET") : "off", s.godMode ? "on" : "off",
            s.infinite ? (infinite ? "on" : "NOT SET") : "off", s.bypassPassword ? (bypass ? "on" : "NOT SET") : "off",
            s.menuPhoto ? (menuPhoto ? "on" : "NOT SET") : "off",
            s.actionLevel ? action_name(s.actionLevel) : "the save's", s.riddleLevel <= 2 ? riddle_name(s.riddleLevel) : "the save's");
    }
}
