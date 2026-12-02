// Restored audio, our own implementation. What to play and when comes from
// looking at how Steam006's PC Fix behaves (see RE_NOTES.md); none of its code
// is used, and the audio files are never shipped: players copy their own into
// sh3_linux_sounds beside sh3.exe.
//
// The PC release cut the dialogue from two movies: Lisa's scene (huxx.000) and
// the TV scene (muxx.000). Lisa.mp3 and TV.mp3 hold the full audio of those
// scenes. While one of those movies is open, the game's own sound buffers are
// muted and the mp3 plays through a DirectSound buffer of ours. When the movie
// closes (it ended or was skipped) ours stops and the game's volume comes back.
// Steam006 muted the whole process and played the mp3 from a helper program,
// which is why a crash there left the game silent; muting only the game's
// buffers avoids that.
//
// SH3_20016.mp3 is a sound cut from the ending: it plays 95 seconds into the
// ending movie (ed_n.000), over the movie's own audio.
//
// MP3 decoding is minimp3 (https://github.com/lieff/minimp3, CC0).

#include "restored_audio.hpp"

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD
#include "minimp3.h"
#include "minimp3_ex.h"

#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "display.hpp"
#include "hook.hpp"
#include "log.hpp"

namespace sh3::restored
{
    namespace
    {
        struct Clip
        {
            explicit Clip(const wchar_t* f) : file(f) {}
            const wchar_t* file;
            std::vector<int16_t> samples;   // interleaved
            int channels = 0;
            int rate = 0;
            bool loaded = false;
        };

        enum ClipId { Lisa, Tv, Ending, ClipCount };
        Clip clips[ClipCount] = { Clip(L"Lisa.mp3"), Clip(L"TV.mp3"), Clip(L"SH3_20016.mp3") };

        bool dialogue = false, endingSound = false;
        IDirectSound8* device = nullptr;
        CRITICAL_SECTION lock;

        // The game's secondary buffers, tracked so they can be muted
        using SetVolumeFn = HRESULT(STDMETHODCALLTYPE*)(IDirectSoundBuffer*, LONG);
        using ReleaseFn = ULONG(STDMETHODCALLTYPE*)(IDirectSoundBuffer*);
        SetVolumeFn realSetVolume = nullptr;
        ReleaseFn realRelease = nullptr;
        struct Tracked { IDirectSoundBuffer* buffer; LONG volume; };
        std::vector<Tracked> tracked;
        bool muted = false;
        IDirectSoundBuffer* ours = nullptr;

        // Movie files we watch
        HANDLE movie = INVALID_HANDLE_VALUE;
        int movieClip = -1;
        DWORD movieStart = 0;
        HANDLE endingMovie = INVALID_HANDLE_VALUE;
        DWORD endingStart = 0;
        bool endingPlayed = false;
        constexpr DWORD EndingDelay = 95000;    // ms into ed_n.000

        decltype(&CreateFileA) realCreateFileA = nullptr;
        decltype(&CreateFileW) realCreateFileW = nullptr;
        decltype(&CloseHandle) realCloseHandle = nullptr;

        Tracked* find_tracked(IDirectSoundBuffer* b)
        {
            for (Tracked& t : tracked)
                if (t.buffer == b)
                    return &t;
            return nullptr;
        }

        HRESULT STDMETHODCALLTYPE set_volume(IDirectSoundBuffer* b, LONG volume)
        {
            EnterCriticalSection(&lock);
            Tracked* t = b == ours ? nullptr : find_tracked(b);
            if (t)
                t->volume = volume;
            const bool hold = t && muted;
            LeaveCriticalSection(&lock);
            return realSetVolume(b, hold ? DSBVOLUME_MIN : volume);
        }

        ULONG STDMETHODCALLTYPE release(IDirectSoundBuffer* b)
        {
            const ULONG left = realRelease(b);
            if (left == 0)
            {
                EnterCriticalSection(&lock);
                for (size_t i = 0; i < tracked.size(); ++i)
                    if (tracked[i].buffer == b)
                    {
                        tracked.erase(tracked.begin() + static_cast<std::ptrdiff_t>(i));
                        break;
                    }
                if (b == ours)
                    ours = nullptr;
                LeaveCriticalSection(&lock);
            }
            return left;
        }

        void set_muted(bool on)
        {
            EnterCriticalSection(&lock);
            muted = on;
            for (const Tracked& t : tracked)
                realSetVolume(t.buffer, on ? DSBVOLUME_MIN : t.volume);
            LeaveCriticalSection(&lock);
        }

        bool load(Clip& c)
        {
            if (c.loaded)
                return !c.samples.empty();
            c.loaded = true;
            const std::wstring path = logfile::game_folder() + L"sh3_linux_sounds\\" + c.file;
            HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (f == INVALID_HANDLE_VALUE)
                return false;
            std::vector<uint8_t> data(GetFileSize(f, nullptr));
            DWORD got = 0;
            const BOOL ok = ReadFile(f, data.data(), static_cast<DWORD>(data.size()), &got, nullptr);
            realCloseHandle ? realCloseHandle(f) : CloseHandle(f);
            if (!ok || got != data.size())
                return false;
            mp3dec_t dec;
            mp3dec_file_info_t info{};
            if (mp3dec_load_buf(&dec, data.data(), data.size(), &info, nullptr, nullptr) || !info.buffer || !info.samples)
                return false;
            c.samples.assign(info.buffer, info.buffer + info.samples);
            c.channels = info.channels;
            c.rate = info.hz;
            free(info.buffer);
            return true;
        }

        void stop_ours()
        {
            EnterCriticalSection(&lock);
            IDirectSoundBuffer* b = ours;
            ours = nullptr;
            LeaveCriticalSection(&lock);
            if (b)
            {
                b->Stop();
                b->Release();
            }
        }

        HANDLE loaded = nullptr;   // set once the preload thread has decoded every file

        DWORD WINAPI preload(void*)
        {
            for (Clip& c : clips)
                load(c);
            SetEvent(loaded);
            return 0;
        }

        bool play(int id)
        {
            Clip& c = clips[id];
            if (!device || !loaded || WaitForSingleObject(loaded, 5000) != WAIT_OBJECT_0 || c.samples.empty())
                return false;
            stop_ours();
            WAVEFORMATEX format{};
            format.wFormatTag = WAVE_FORMAT_PCM;
            format.nChannels = static_cast<WORD>(c.channels);
            format.nSamplesPerSec = static_cast<DWORD>(c.rate);
            format.wBitsPerSample = 16;
            format.nBlockAlign = static_cast<WORD>(format.nChannels * 2);
            format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
            DSBUFFERDESC desc{};
            desc.dwSize = sizeof(desc);
            desc.dwFlags = DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLVOLUME;
            desc.dwBufferBytes = static_cast<DWORD>(c.samples.size() * sizeof(int16_t));
            desc.lpwfxFormat = &format;
            IDirectSoundBuffer* b = nullptr;
            EnterCriticalSection(&lock);
            ours = reinterpret_cast<IDirectSoundBuffer*>(1);    // not a game buffer while creating
            LeaveCriticalSection(&lock);
            if (FAILED(device->CreateSoundBuffer(&desc, &b, nullptr)) || !b)
            {
                EnterCriticalSection(&lock);
                ours = nullptr;
                LeaveCriticalSection(&lock);
                return false;
            }
            void* p1 = nullptr;
            void* p2 = nullptr;
            DWORD n1 = 0, n2 = 0;
            if (SUCCEEDED(b->Lock(0, desc.dwBufferBytes, &p1, &n1, &p2, &n2, 0)))
            {
                std::memcpy(p1, c.samples.data(), n1);
                if (p2)
                    std::memcpy(p2, reinterpret_cast<const uint8_t*>(c.samples.data()) + n1, n2);
                b->Unlock(p1, n1, p2, n2);
            }
            EnterCriticalSection(&lock);
            ours = b;
            LeaveCriticalSection(&lock);
            realSetVolume ? realSetVolume(b, DSBVOLUME_MAX) : b->SetVolume(DSBVOLUME_MAX);
            b->Play(0, 0, 0);
            return true;
        }

        const char* base_name(const char* path)
        {
            const char* name = path;
            for (const char* p = path; *p; ++p)
                if (*p == '\\' || *p == '/')
                    name = p + 1;
            return name;
        }

        void opened(HANDLE h, const char* name);

        HANDLE WINAPI create_file(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE templ)
        {
            HANDLE h = realCreateFileA(name, access, share, sa, disposition, flags, templ);
            if (h != INVALID_HANDLE_VALUE && name)
                opened(h, name);
            return h;
        }

        // The movie player opens its files with CreateFileW on some paths
        HANDLE WINAPI create_file_w(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE templ)
        {
            HANDLE h = realCreateFileW(name, access, share, sa, disposition, flags, templ);
            if (h != INVALID_HANDLE_VALUE && name)
            {
                char narrow[MAX_PATH * 2];
                if (WideCharToMultiByte(CP_ACP, 0, name, -1, narrow, sizeof(narrow), nullptr, nullptr))
                    opened(h, narrow);
            }
            return h;
        }

        void opened(HANDLE h, const char* name)
        {
            const char* file = base_name(name);
            if (dialogue && (lstrcmpiA(file, "huxx.000") == 0 || lstrcmpiA(file, "muxx.000") == 0))
            {
                const int id = lstrcmpiA(file, "huxx.000") == 0 ? Lisa : Tv;
                if (play(id))
                {
                    movie = h;
                    movieClip = id;
                    movieStart = GetTickCount();
                    set_muted(true);
                    logfile::line("Restored audio: %s scene, playing %ls", id == Lisa ? "Lisa's" : "the TV", clips[id].file);
                }
                else
                    logfile::line("Restored audio: %ls not found or not readable in sh3_linux_sounds", clips[id].file);
            }
            else if (endingSound && lstrcmpiA(file, "ed_n.000") == 0)
            {
                endingMovie = h;
                endingStart = GetTickCount();
                endingPlayed = false;
            }
        }

        BOOL WINAPI close_handle(HANDLE h)
        {
            if (h == movie && h != INVALID_HANDLE_VALUE)
            {
                movie = INVALID_HANDLE_VALUE;
                stop_ours();
                set_muted(false);
                logfile::line("Restored audio: scene ended after %.1f s, game sound back", (GetTickCount() - movieStart) / 1000.0);
            }
            else if (h == endingMovie && h != INVALID_HANDLE_VALUE)
                endingMovie = INVALID_HANDLE_VALUE;
            return realCloseHandle(h);
        }

        void every_frame()
        {
            if (endingMovie != INVALID_HANDLE_VALUE && !endingPlayed && GetTickCount() - endingStart >= EndingDelay)
            {
                endingPlayed = true;
                logfile::line("Restored audio: ending sound %s", play(Ending) ? "playing" : "not found in sh3_linux_sounds");
            }
        }
    }

    bool wants_sound_hooks()
    {
        return dialogue || endingSound;
    }

    void device_created(IDirectSound8* d)
    {
        if (!device && d)
        {
            device = d;
            device->AddRef();
        }
    }

    void prepare_buffer(DSBUFFERDESC& desc)
    {
        if (wants_sound_hooks() && !(desc.dwFlags & DSBCAPS_PRIMARYBUFFER))
            desc.dwFlags |= DSBCAPS_CTRLVOLUME;
    }

    void buffer_created(IDirectSoundBuffer* b)
    {
        if (!wants_sound_hooks() || !b)
            return;
        EnterCriticalSection(&lock);
        if (b != ours && ours != reinterpret_cast<IDirectSoundBuffer*>(1))
        {
            if (!realSetVolume)
            {
                void** vtable = *reinterpret_cast<void***>(b);
                realSetVolume = reinterpret_cast<SetVolumeFn>(vtable[15]);
                realRelease = reinterpret_cast<ReleaseFn>(vtable[2]);
                void* mine = reinterpret_cast<void*>(&set_volume);
                hook::write(&vtable[15], &mine, sizeof(mine));
                mine = reinterpret_cast<void*>(&release);
                hook::write(&vtable[2], &mine, sizeof(mine));
            }
            LONG volume = DSBVOLUME_MAX;
            b->GetVolume(&volume);
            tracked.push_back({ b, volume });
            if (muted)
                realSetVolume(b, DSBVOLUME_MIN);
        }
        LeaveCriticalSection(&lock);
    }

    void install(const Settings& s)
    {
        InitializeCriticalSection(&lock);
        dialogue = s.restoredDialogue;
        endingSound = s.endingBetaSound;

        // A crash during Steam006's muted scenes could leave the game's volume
        // at zero; put it back to full at start
        if (s.unmuteAtStart)
        {
            using GetVol = UINT(WINAPI*)(HWAVEOUT, LPDWORD);
            using SetVol = UINT(WINAPI*)(HWAVEOUT, DWORD);
            if (HMODULE winmm = LoadLibraryW(L"winmm.dll"))
            {
                auto get = reinterpret_cast<GetVol>(reinterpret_cast<void*>(GetProcAddress(winmm, "waveOutGetVolume")));
                auto set = reinterpret_cast<SetVol>(reinterpret_cast<void*>(GetProcAddress(winmm, "waveOutSetVolume")));
                DWORD volume = 0xFFFFFFFF;
                if (get && set && get(nullptr, &volume) == 0 && volume == 0)
                    logfile::line("Sound: the game's volume was 0 (left over from a crash?), set back to full: %s",
                        set(nullptr, 0xFFFFFFFF) == 0 ? "done" : "FAILED");
            }
        }

        if (!wants_sound_hooks())
        {
            logfile::line("Restored audio: off");
            return;
        }
        int found = 0;
        const std::wstring folder = logfile::game_folder() + L"sh3_linux_sounds\\";
        for (const Clip& c : clips)
            if (GetFileAttributesW((folder + c.file).c_str()) != INVALID_FILE_ATTRIBUTES)
                ++found;
        const bool files = hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "CreateFileA"), reinterpret_cast<void*>(&create_file),
                               reinterpret_cast<void**>(&realCreateFileA)) &&
            hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "CloseHandle"), reinterpret_cast<void*>(&close_handle),
                reinterpret_cast<void**>(&realCloseHandle));
        hook::patch_slot(hook::iat_slot(nullptr, "kernel32.dll", "CreateFileW"), reinterpret_cast<void*>(&create_file_w),
            reinterpret_cast<void**>(&realCreateFileW));
        display::on_present().push_back(&every_frame);
        loaded = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (HANDLE thread = CreateThread(nullptr, 0, &preload, nullptr, 0, nullptr))
            CloseHandle(thread);
        logfile::line("Restored audio: dialogue %s, ending sound %s, %d of 3 files in sh3_linux_sounds, file hooks %s",
            dialogue ? "on" : "off", endingSound ? "on" : "off", found, files ? "set" : "NOT SET");
    }
}
