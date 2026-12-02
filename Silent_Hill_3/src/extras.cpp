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
        logfile::line("Extras: audio wake-up fix %s, text fixes %s, Wish House %s, god mode %s, action level %s, riddle level %s",
            s.audioPulseFix ? (pulse ? "on" : "NOT SET") : "off", s.textFixes ? (buffers ? "on" : "NOT SET") : "off",
            s.wishHouse ? (buffers ? "on" : "NOT SET") : "off", s.godMode ? "on" : "off",
            s.actionLevel ? action_name(s.actionLevel) : "the save's", s.riddleLevel <= 2 ? riddle_name(s.riddleLevel) : "the save's");
    }
}
