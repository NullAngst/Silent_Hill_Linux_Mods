// Image quality beyond the PS2's, and the pad's sticks.
//
// Ported from ThirteenAG's SilentHill3.FusionFix (WidescreenFixesPack,
// source/SilentHill3.FusionFix/Quality.ixx and Input.ixx, GPL-3.0). Its notes:
// the soft shadows, the depth of field and blur effects and the blurred pause
// background get render targets sized for modern resolutions, the fog layer
// gets finer, and world textures get anisotropic filtering. 0 keeps the
// game's own. A flaw in a character texture is also cleaned up. The game
// stacks two square stick dead zones (25 % and 37.5 %) and does not rescale,
// so a stick does nothing and then jumps to 43 %; one radial dead zone with
// rescaling replaces them.

#include "quality.hpp"

#include <windows.h>
#include <d3d8.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "display.hpp"
#include "hook.hpp"
#include "log.hpp"
#include "pattern.hpp"

namespace sh3
{
    namespace
    {
        pattern::Section text;
        int notSet = 0;

        uint8_t* find(const char* name, const char* bytes)
        {
            uint8_t* hit = pattern::find_unique(text, pattern::parse(bytes));
            if (!hit)
            {
                logfile::line("  %-15s NOT FOUND", name);
                ++notSet;
            }
            return hit;
        }

        template<class T>
        T* pointer_at(const uint8_t* at)
        {
            uint32_t value = 0;
            std::memcpy(&value, at, sizeof(value));
            return reinterpret_cast<T*>(static_cast<uintptr_t>(value));
        }

        template<class T>
        bool write_value(void* at, T value)
        {
            return hook::write(at, &value, sizeof(value));
        }

        void check(bool ok, const char* what)
        {
            if (!ok)
            {
                logfile::line("  %-15s NOT SET", what);
                ++notSet;
            }
        }

        // Every match of bytes inside [start, start + size)
        std::vector<uint8_t*> find_in(uint8_t* start, size_t size, const char* bytes)
        {
            pattern::Section range{ start, start + size };
            return pattern::find_all(range, pattern::parse(bytes));
        }

        // ---- Father Vincent's glasses ----
        //
        // The lens patch of his hair texture (data/pcchr/ch/chvaa.mdl, texture 3,
        // the 32x32 texels at 224,54) has outlines drawn in at a higher alpha
        // than the lens, which show as little green and purple squares on his
        // glasses. They are painted over with the lens colour of their row once
        // the game filled the texture (its copy turns the file's RGBA into BGRA
        // and doubles the PS2 alpha: the lens is 0x62).

        using LockRectFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DTexture8*, UINT, D3DLOCKED_RECT*, const RECT*, DWORD);
        using UnlockRectFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DTexture8*, UINT);
        LockRectFn realLockRect = nullptr;
        UnlockRectFn realUnlockRect = nullptr;
        std::map<IDirect3DTexture8*, D3DLOCKED_RECT> locked;
        CRITICAL_SECTION lockedGuard;

        uint32_t crc32(uint32_t crc, const uint8_t* data, size_t size)
        {
            static uint32_t table[256] = {};
            if (!table[1])
            {
                for (uint32_t i = 0; i < 256; ++i)
                {
                    uint32_t c = i;
                    for (int k = 0; k < 8; ++k)
                        c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : c >> 1;
                    table[i] = c;
                }
            }
            crc = ~crc;
            for (size_t i = 0; i < size; ++i)
                crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
            return ~crc;
        }

        void fix_vincent_lens(uint8_t* bits, int pitch)
        {
            uint32_t crc = 0;
            for (int y = 0; y < 256; ++y)
                crc = crc32(crc, bits + y * pitch, 256 * 4);
            if (crc != 0x320ABBA0)
                return;
            for (int y = 54; y <= 85; ++y)
            {
                auto row = reinterpret_cast<uint32_t*>(bits + y * pitch);
                std::map<uint32_t, int> counts;     // the row's lens colour: its most common colour at the lens alpha
                for (int x = 224; x < 256; ++x)
                {
                    if ((row[x] >> 24) == 0x62)
                        ++counts[row[x]];
                }
                uint32_t lens = 0;
                int best = 0;
                for (const auto& [c, n] : counts)
                {
                    if (n > best)
                    {
                        best = n;
                        lens = c;
                    }
                }
                if (!lens)
                    continue;
                for (int x = 224; x < 256; ++x)
                {
                    const uint32_t a = row[x] >> 24;
                    if (a > 0x62 && a < 0xFF)
                        row[x] = lens;
                }
            }
        }

        // ---- The First Aid Kit label ----
        //
        // Every area's item texture page (512 x 1024) carries the First Aid Kit
        // box label at 212,544, and its English print reads "Fitst Aid Kit" and
        // "Emergency bandge". Once the game filled the page, the label is
        // recognised by a CRC of each texel's colour sum (the same whatever
        // the channel order), then fixed from the page's own texels: the t
        // becomes our own r, drawn in the label's ink, and the "ge" moves over
        // to make room for a copy of the word's own a.
        bool fixLabels = true;
        constexpr int LabelX = 212, LabelY = 544, LabelW = 93, LabelH = 46;
        constexpr uint32_t LabelCrc = 0x54D27DC7;

        void fix_first_aid_label(uint8_t* bits, int pitch)
        {
            auto at = [&](int x, int y) -> uint32_t& { return reinterpret_cast<uint32_t*>(bits + y * pitch)[x]; };
            auto sum = [](uint32_t c) { return (c & 0xFF) + ((c >> 8) & 0xFF) + ((c >> 16) & 0xFF); };
            uint32_t crc = 0;
            for (int y = LabelY; y < LabelY + LabelH; ++y)
            {
                uint8_t row[LabelW * 2];
                for (int x = 0; x < LabelW; ++x)
                {
                    const uint32_t v = sum(at(LabelX + x, y));
                    row[2 * x] = static_cast<uint8_t>(v & 0xFF);
                    row[2 * x + 1] = static_cast<uint8_t>(v >> 8);
                }
                crc = crc32(crc, row, sizeof(row));
            }
            if (crc != LabelCrc)
                return;

            // Fitst -> First: the old t sits at 230..238 x 546..557
            uint32_t ink = at(230, 546);
            for (int y = 546; y <= 557; ++y)
                for (int x = 230; x <= 238; ++x)
                    if (sum(at(x, y)) < sum(ink))
                        ink = at(x, y);
            for (int y = 546; y <= 557; ++y)
                for (int x = 230; x <= 238; ++x)
                    at(x, y) = at(259 + (x - 230) % 3, y);  // paper from the gap before "Aid"
            static const char* const r[] = {
                "..####.###",
                "..########",
                ".########.",
                ".#####....",
                ".####.....",
                ".####.....",
                ".####.....",
                "####......",
                "####......",
            };
            for (int row = 0; row < 9; ++row)
                for (int col = 0; r[row][col]; ++col)
                    if (r[row][col] == '#')
                    {
                        uint32_t& t = at(229 + col, 549 + row);
                        t = (t & 0xFF000000) | (ink & 0x00FFFFFF);
                    }

            // bandge -> bandage: "ge" (291..299) moves 5 right, then the a (276..280) goes in
            for (int y = 583; y <= 588; ++y)
            {
                for (int x = 299; x >= 291; --x)
                    at(x + 5, y) = at(x, y);
                for (int x = 0; x < 5; ++x)
                    at(291 + x, y) = at(276 + x, y);
            }
            static bool logged = false;
            if (!logged)
                logfile::line("Quality: First Aid Kit label fixed (First, bandage)");
            logged = true;
        }

        HRESULT STDMETHODCALLTYPE lock_rect(IDirect3DTexture8* texture, UINT level, D3DLOCKED_RECT* out, const RECT* rect, DWORD flags)
        {
            const HRESULT result = realLockRect(texture, level, out, rect, flags);
            if (SUCCEEDED(result) && level == 0 && !rect && out && !(flags & D3DLOCK_READONLY))
            {
                D3DSURFACE_DESC desc = {};
                if (SUCCEEDED(texture->GetLevelDesc(0, &desc)) && desc.Format == D3DFMT_A8R8G8B8 &&
                    ((desc.Width == 256 && desc.Height == 256) || (fixLabels && desc.Width == 512 && desc.Height == 1024)))
                {
                    EnterCriticalSection(&lockedGuard);
                    locked[texture] = *out;
                    LeaveCriticalSection(&lockedGuard);
                }
            }
            return result;
        }

        HRESULT STDMETHODCALLTYPE unlock_rect(IDirect3DTexture8* texture, UINT level)
        {
            if (level == 0)
            {
                D3DLOCKED_RECT rect = {};
                EnterCriticalSection(&lockedGuard);
                if (auto it = locked.find(texture); it != locked.end())
                {
                    rect = it->second;
                    locked.erase(it);
                }
                LeaveCriticalSection(&lockedGuard);
                D3DSURFACE_DESC desc = {};
                if (rect.pBits && SUCCEEDED(texture->GetLevelDesc(0, &desc)))
                {
                    if (desc.Width == 256)
                        fix_vincent_lens(static_cast<uint8_t*>(rect.pBits), rect.Pitch);
                    else
                        fix_first_aid_label(static_cast<uint8_t*>(rect.pBits), rect.Pitch);
                }
            }
            return realUnlockRect(texture, level);
        }

        void hook_texture_uploads(IDirect3DDevice8* device)
        {
            if (realLockRect)
                return;
            IDirect3DTexture8* probe = nullptr;
            if (FAILED(device->CreateTexture(1, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &probe)) || !probe)
                return;
            auto vtable = *reinterpret_cast<void***>(probe);
            realLockRect = reinterpret_cast<LockRectFn>(vtable[16]);
            realUnlockRect = reinterpret_cast<UnlockRectFn>(vtable[17]);
            void* lockMine = reinterpret_cast<void*>(&lock_rect);
            void* unlockMine = reinterpret_cast<void*>(&unlock_rect);
            hook::write(&vtable[16], &lockMine, sizeof(lockMine));
            hook::write(&vtable[17], &unlockMine, sizeof(unlockMine));
            probe->Release();
        }

        float fog = 25.0f;
        float smallThreshold = 0.02f;
        float stickDeadzone = 0.18f;

        // ---- Sticks ----

        // Radial dead zone with rescaling for one stick given as 0..1 per axis (0.5 = centre)
        void fix_stick(float& x01, float& y01, float deadzone)
        {
            float x = x01 * 2.0f - 1.0f, y = y01 * 2.0f - 1.0f;
            const float length = std::sqrt(x * x + y * y);
            if (length <= deadzone)
            {
                x01 = y01 = 0.5f;
                return;
            }
            // From the edge of the dead zone up, the stick starts just above the game's own threshold
            constexpr float Start = 0.04f;
            const float scaled = Start + (1.0f - Start) * std::min(1.0f, (length - deadzone) / (1.0f - deadzone));
            x = x / length * scaled;
            y = y / length * scaled;
            x01 = std::clamp((x + 1.0f) * 0.5f, 0.0f, 1.0f);
            y01 = std::clamp((y + 1.0f) * 0.5f, 0.0f, 1.0f);
        }

        float* sticks[4] = {};
        void (*afterSticks)() = nullptr;

        void __cdecl fix_sticks(hook::Regs*)
        {
            fix_stick(*sticks[0], *sticks[1], stickDeadzone);
            fix_stick(*sticks[2], *sticks[3], stickDeadzone);
            if (afterSticks)
                afterSticks();
        }

        // ---- Pad button names in the button configuration screen ----
        //
        // The screen prints joystick buttons with sprintf("btn%.2d", index + 1).
        // Our Xidi.ini puts the pad's buttons in this order.

        int __cdecl format_element(char* buffer, const char* format, ...)
        {
            va_list args;
            va_start(args, format);
            int result = 0;
            if (format && std::strcmp(format, "pov%d") == 0)
                result = std::sprintf(buffer, "D-Pad");
            else if (format && std::strcmp(format, "btn%.2d") == 0)
            {
                static const char* const names[] = { "Y", "A", "B", "X", "RS", "LT", "LB", "RB", "Back", "Start", "LS", "X (map)" };
                const int number = va_arg(args, int);
                const int index = number - 1;
                if (index >= 0 && index < int(sizeof(names) / sizeof(names[0])))
                    result = std::sprintf(buffer, "%s", names[index]);
                else
                    result = std::sprintf(buffer, "Button %d", number);
            }
            else
                result = std::vsprintf(buffer, format, args);
            va_end(args);
            return result;
        }
    }

    void set_after_sticks(void (*callback)())
    {
        afterSticks = callback;
    }

    void install_quality(const Settings& s)
    {
        text = pattern::section(nullptr, ".text");
        notSet = 0;
        InitializeCriticalSection(&lockedGuard);
        logfile::line("Quality:");

        display::set_anisotropy(s.anisotropy);
        fixLabels = s.textFixes;
        display::on_device_ready().push_back(&hook_texture_uploads);

        // Post effect render target sizes: slot 0 = pause background, slots 2 and 3 = blur and depth of field
        if (uint8_t* slots = find("EffectSizes", "8B 3C 85 ? ? ? ? 8B 04 85 ? ? ? ? 56 6A 00 6A 15 6A 01 6A 01"))
        {
            int32_t* heights = pointer_at<int32_t>(slots + 3);
            int32_t* widths = pointer_at<int32_t>(slots + 10);
            if (s.pauseScreenResolution > 0)
                check(write_value(&widths[0], s.pauseScreenResolution) && write_value(&heights[0], s.pauseScreenResolution), "PauseSize");
            if (s.blurResolution > 0)
            {
                for (int slot : { 2, 3 })
                    check(write_value(&widths[slot], s.blurResolution) && write_value(&heights[slot], s.blurResolution), "BlurSize");
            }
        }

        // The pause background capture: its render target, copy loop and quad
        if (s.pauseScreenResolution > 0)
        {
            uint8_t* capture = find("PauseCapture", "BE ? ? ? ? 56 56 89 5C 24 24 89 5C 24 28 89 5C 24 20 8B 08 50");
            uint8_t* copy = find("PauseCopy", "BE ? ? ? ? 8D A4 24 00 00 00 00 8B 2C 01 89 28 83 C0 04 4E");
            if (capture && copy)
            {
                const auto quad = find_in(capture, 0x400, "68 ? ? ? ? 6A 02 6A 05 50 FF 91 20 01 00 00");
                bool ok = !quad.empty() && write_value<int32_t>(capture + 1, s.pauseScreenResolution) &&
                    write_value<int32_t>(copy + 1, s.pauseScreenResolution);
                if (ok)
                {
                    uint8_t* vertices = pointer_at<uint8_t>(quad[0] + 1);
                    for (int offset : { 0x00, 0x30, 0x34, 0x4C })
                        ok = write_value(vertices + offset, float(s.pauseScreenResolution)) && ok;
                }
                check(ok, "PauseCapture");
            }
        }

        // Soft shadows: the render target, its depth buffer and the quads of the shadow pass
        if (s.shadowResolution > 0)
        {
            uint8_t* target = find("ShadowTarget", "68 00 01 00 00 68 00 01 00 00 50 FF 51 50 85 C0 7D 04 33 C0 5E C3");
            uint8_t* depth = find("ShadowDepth", "6A 00 6A 4B 68 00 01 00 00 68 00 01 00 00 50 FF 51 68 C3");
            uint8_t* depthReset = find("ShadowDepthRst", "6A 00 6A 4B 68 00 01 00 00 68 00 01 00 00 50 FF 52 68 6A 00 68 ? ? ? ? E8");
            uint8_t* pass = find("ShadowPass", "64 A1 ? ? ? ? 6A FF 68 ? ? ? ? 50 8B 44 24 10");
            if (target && depth && depthReset && pass)
            {
                const int32_t size = s.shadowResolution;
                bool ok = write_value(target + 1, size) && write_value(target + 6, size);
                for (uint8_t* site : { depth, depthReset })
                    ok = write_value(site + 5, size) && write_value(site + 10, size) && ok;
                for (uint8_t* at : find_in(pass, 0x1200, "C7 44 24 ? 00 00 80 43"))
                    ok = write_value(at + 4, float(size)) && ok;
                for (uint8_t* at : find_in(pass, 0x1200, "C7 05 ? ? ? ? 00 00 80 43"))
                    ok = write_value(at + 6, float(size)) && ok;
                check(ok, "Shadows");
            }
        }

        // Finer fog layer: the game divides by its own constant (25), we by the setting
        if (uint8_t* fogScale = find("FogScale", "D8 3D ? ? ? ? D9 1D ? ? ? ? 83 C4 08 C3"))
        {
            const float native = *pointer_at<float>(fogScale + 2);
            fog = s.fogDetail > 0 ? float(s.fogDetail) : native;
            float* mine = &fog;
            check(write_value(fogScale + 2, mine), "FogScale");
        }

        // Sticks: the input library's own 25 % square dead zone goes, the
        // game's 37.5 % per-axis thresholds become small ones, and one radial
        // dead zone applies to both sticks
        stickDeadzone = s.stickDeadzone;
        if (uint8_t* axis = find("AxisNormalise", "8B 44 24 04 2D 00 80 00 00 89 44 24 04 99 33 C2 2B C2 3D 00 20 00 00 7D 07"))
            check(write_value<uint32_t>(axis + 0x13, 0x100), "AxisNormalise");
        if (uint8_t* thresholds = find("StickThreshold", "D9 05 ? ? ? ? D9 E1 84 C0 ? ? ? ? ? ? DF E0 75 1F F6 C4 05 7A 0A C7 05 ? ? ? ? 00 00 00 00 D9 05 ? ? ? ? D9 E1 ? ? ? ? ? ? EB 53"))
        {
            bool ok = true;
            float* mine = &smallThreshold;
            for (int offset : { 0x0C, 0x2D, 0x42, 0x63, 0x82, 0xA1, 0xC0 })
                ok = write_value(thresholds + offset, mine) && ok;
            check(ok, "StickThreshold");
        }
        if (uint8_t* stickSite = find("StickValues", "6A 12 6A 00 E8 ? ? ? ? D9 1D ? ? ? ? 6A 13 6A 00 E8 ? ? ? ? D9 1D ? ? ? ? 6A 10 6A 00 E8"))
        {
            for (int i = 0; i < 4; ++i)
                sticks[i] = pointer_at<float>(stickSite + 0x0B + 0x0F * i);
            check(hook::Stub(stickSite + 0x3C, 6).call(&fix_sticks).original().finish(), "StickDeadzone");
        }

        // Pad button names, and the analog axis names, in the button configuration screen
        if (uint8_t* names = find("ButtonNames", "2B 0C C5 ? ? ? ? 8B 14 C5 ? ? ? ? 41 51 52 56 E8"))
            check(hook::write_call(names + 0x12, reinterpret_cast<void*>(&format_element)), "ButtonNames");
        if (uint8_t* analog = find("AxisNames", "83 F9 06 7C 14 83 C1 FB 51 68 ? ? ? ? 56 E8 ? ? ? ? 83 C4 0C EB 11 8B 04 8D"))
        {
            static const char* const labels[6] = { "LS X", "LS Y", "RS X", "RX", "RY", "RS Y" };
            const char** table = pointer_at<const char*>(analog + 0x1C);
            bool ok = true;
            for (int i = 0; i < 6; ++i)
                ok = write_value(&table[i], labels[i]) && ok;
            check(ok, "AxisNames");
        }

        logfile::line("Quality: shadows %s, blur %s, pause screen %s, fog %d, anisotropic %dx, stick dead zone %.2f, %d problem(s)",
            s.shadowResolution > 0 ? std::to_string(s.shadowResolution).c_str() : "game's",
            s.blurResolution > 0 ? std::to_string(s.blurResolution).c_str() : "game's",
            s.pauseScreenResolution > 0 ? std::to_string(s.pauseScreenResolution).c_str() : "game's",
            s.fogDetail, s.anisotropy, s.stickDeadzone, notSet);
    }
}
