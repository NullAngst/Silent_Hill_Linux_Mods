// Rumble: ported from ThirteenAG's SilentHill3.FusionFix (Input.ixx,
// GPL-3.0, https://github.com/ThirteenAG/WidescreenFixesPack). The game keeps
// two motor slots for pad 0 and drives them through DirectInput effects, but
// hard-codes the small motor at 16 of 255, which nobody feels. After every
// input poll we read both slots and ask Xidi (ThirteenAG's fork exports
// XidiSendVibration) to run each motor at the stronger of the game's effect
// and our request.

//
// Button icons: ported from the same project's ButtonIcons.ixx (GPL-3.0); the
// icon art is ours (art/make_button_icons.py). The game's English text names
// the PS2's L1 and R1 for paging the Options screen. After pad input those
// become shoulder button icons drawn over the text; after keyboard or mouse
// input they read Page Up and Page Down, the keys that page it on PC.

#include "pad_extras.hpp"

#include <windows.h>
#include <d3d8.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "display.hpp"
#include "hook.hpp"
#include "log.hpp"
#include "pad.hpp"
#include "pattern.hpp"
#include "photo.hpp"
#include "widescreen.hpp"

// 512 x 512 alpha bytes of icons, built into the plugin
asm(".section .rdata,\"dr\"\n"
    ".balign 4\n"
    ".globl _sh3ButtonIcons\n"
    "_sh3ButtonIcons:\n"
    ".incbin \"" BUTTON_ICONS_FILE "\"\n"
    ".globl _sh3ButtonIconsEnd\n"
    "_sh3ButtonIconsEnd:\n"
    ".text\n");
extern "C" const uint8_t sh3ButtonIcons[];
extern "C" const uint8_t sh3ButtonIconsEnd[];

namespace sh3
{
    namespace
    {
        uint8_t** pads = nullptr;   // the game's pointer to its pad array
        float smallMotor = 0.45f;
        char(__cdecl* realPoll)() = nullptr;

        using SendVibration = bool(__cdecl*)(short, unsigned short, unsigned short);

        SendVibration xidi_send()
        {
            static SendVibration send = nullptr;
            static bool looked = false;
            if (!looked)
            {
                looked = true;
                if (HMODULE xidi = GetModuleHandleW(L"Xidi.32.dll"))
                    send = reinterpret_cast<SendVibration>(reinterpret_cast<void*>(GetProcAddress(xidi, "XidiSendVibration")));
                logfile::line("Rumble: %s", send ? "small motor through Xidi" : "Xidi has no XidiSendVibration, the game's own rumble only");
            }
            return send;
        }

        float lastWeak = -1.0f, lastStrong = -1.0f;     // what the pad was last told; -1 = tell it again

        void send_rumble(float weak, float strong)
        {
            if (SendVibration send = xidi_send())
                send(-1, static_cast<unsigned short>(std::clamp(strong, 0.0f, 1.0f) * 65535.0f),
                    static_cast<unsigned short>(std::clamp(weak, 0.0f, 1.0f) * 65535.0f));
        }

        // Nothing polls the pad while the game waits in the background, so
        // whatever ran would go on. The first poll after it sets it again.
        void rest_rumble()
        {
            if (lastWeak <= 0.0f && lastStrong <= 0.0f)
                return;
            send_rumble(0.0f, 0.0f);
            lastWeak = lastStrong = -1.0f;
        }

        void update_rumble()
        {
            if (!pads || !*pads)
                return;
            const uint8_t* pad = *pads;
            auto slot = [&](int motor) { return pad + 0x124 + 16 * motor; };
            // Photo mode stops the game with its motor slots as they were: quiet until it closes
            const bool quiet = photo_open();
            const bool weakOn = !quiet && slot(0)[14] && slot(0)[12];
            const float strong = !quiet && slot(1)[14] ? slot(1)[12] / 255.0f : 0.0f;
            const float weak = weakOn ? smallMotor : 0.0f;
            if (weak == lastWeak && strong == lastStrong)
                return;
            lastWeak = weak;
            lastStrong = strong;
            send_rumble(weak, strong);
        }

        char __cdecl poll()
        {
            const char result = realPoll();
            update_rumble();
            return result;
        }

        // ---- Button icons ----

        constexpr int IconWidth = 28;       // text units the icon takes in a line
        constexpr int AtlasSize = 512;
        constexpr int IconLB = 4, IconRB = 5;
        int family = 0;                     // 0 Xbox style, 1 PlayStation style
        bool lastWasPad = false;
        IDirect3DTexture8* texture = nullptr;
        struct Icon { float x, y; int image; };
        std::vector<Icon> pending;
        std::vector<int>* messageIcons = nullptr;
        size_t messageIcon = 0;
        int(__cdecl* realGlyphs)(const uint16_t*, int, int) = nullptr;
        int(__cdecl* realMeasure)(int*, const uint16_t*) = nullptr;
        int(__cdecl* realLine)(int, int, int) = nullptr;
        POINT lastCursor{};

        // The game's text codes: ASCII minus 32, so a space is 0
        constexpr uint16_t letter(char c) { return uint16_t(c - 32); }
        bool separator(uint16_t code) { return code == 0 || code >= 0xFF00 || code == letter('.') || code == letter(','); }

        // 0 for L1, 1 for R1, -1 for anything else
        int shoulder_at(const uint16_t* source, size_t i)
        {
            if ((source[i] != letter('L') && source[i] != letter('R')) || source[i + 1] != letter('1') ||
                (i > 0 && !separator(source[i - 1])) || !separator(source[i + 2]))
                return -1;
            return source[i] == letter('L') ? 0 : 1;
        }

        struct Text
        {
            std::vector<uint16_t> value;
            std::vector<int> icons;
            bool changed = false;

            explicit Text(const uint16_t* source)
            {
                if (!source)
                    return;
                constexpr size_t limit = 2048;
                size_t first = limit;
                size_t end = 0;
                while (end < limit && source[end] != 0xFFFF)
                {
                    if (first == limit && end + 2 < limit && source[end + 1] != 0xFFFF && shoulder_at(source, end) >= 0)
                        first = end;
                    ++end;
                }
                if (first == limit || end == limit)
                    return;
                value.reserve(end + 16);
                for (size_t i = 0; i < end; ++i)
                {
                    const uint16_t code = source[i];
                    if (i >= first && i + 2 <= end)
                    {
                        if (int which = shoulder_at(source, i); which >= 0)
                        {
                            if (lastWasPad && texture)
                            {
                                icons.push_back(which == 0 ? IconLB : IconRB);
                                value.push_back(0xFE00 + IconWidth);    // a gap the width of the icon
                            }
                            else
                            {
                                const char* name = lastWasPad ? (which == 0 ? (family ? "L1" : "LB") : (family ? "R1" : "RB"))
                                                              : (which == 0 ? "Page Up" : "Page Down");
                                for (const char* c = name; *c; ++c)
                                    value.push_back(*c == ' ' ? 0 : letter(*c));
                            }
                            ++i;
                            continue;
                        }
                    }
                    if ((code & 0xFF00) == 0xFE00)
                        icons.push_back(-1);    // the game's own gaps keep their place in the list
                    value.push_back(code);
                }
                value.push_back(0xFFFF);
                changed = true;
            }
        };

        int __cdecl measure(int* widths, const uint16_t* source)
        {
            Text text(source);
            return realMeasure(widths, text.changed ? text.value.data() : source);
        }

        int __cdecl line(int x, int width, int y)
        {
            if (messageIcons && messageIcon < messageIcons->size())
            {
                const int image = (*messageIcons)[messageIcon++];
                if (image >= 0)
                {
                    // Glyph positions use the PS2's origin at (2048, 2048)
                    const float left = float(int16_t(x)) - 2048.0f, top = float(int16_t(y)) - 2048.0f;
                    for (Icon& icon : pending)
                    {
                        if (icon.image == image && std::fabs(icon.x - left) <= 4 && std::fabs(icon.y - top) <= 4)
                        {
                            icon.x = left;
                            icon.y = top;
                            return 0;
                        }
                    }
                    if (pending.size() < 128)
                        pending.push_back({ left, top, image });
                    return 0;
                }
            }
            return realLine(x, width, y);
        }

        int __cdecl glyphs(const uint16_t* source, int x, int y)
        {
            Text text(source);
            if (!text.changed)
                return realGlyphs(source, x, y);
            std::vector<int>* previous = messageIcons;
            const size_t previousIcon = messageIcon;
            messageIcons = &text.icons;
            messageIcon = 0;
            const int result = realGlyphs(text.value.data(), x, y);
            messageIcons = previous;
            messageIcon = previousIcon;
            return result;
        }

        void load_icons(IDirect3DDevice8* device)
        {
            if (texture)
            {
                texture->Release();
                texture = nullptr;
            }
            if (sh3ButtonIconsEnd - sh3ButtonIcons != AtlasSize * AtlasSize)
                return;
            if (FAILED(device->CreateTexture(AtlasSize, AtlasSize, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture)))
                return;
            D3DLOCKED_RECT locked{};
            if (FAILED(texture->LockRect(0, &locked, nullptr, 0)))
            {
                texture->Release();
                texture = nullptr;
                return;
            }
            for (int row = 0; row < AtlasSize; ++row)
            {
                auto* out = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(locked.pBits) + row * locked.Pitch);
                const uint8_t* in = sh3ButtonIcons + row * AtlasSize;
                for (int x = 0; x < AtlasSize; ++x)
                    out[x] = (uint32_t(in[x]) << 24) | 0x00FFFFFF;
            }
            texture->UnlockRect(0);
        }

        void draw_icons(IDirect3DDevice8* device)
        {
            if (pending.empty() || !texture)
                return;
            std::vector<Icon> icons;
            icons.swap(pending);
            if (interface_hidden())
                return;     // photo mode hid the text they belong to
            IDirect3DSurface8* target = nullptr;
            if (FAILED(device->GetRenderTarget(&target)) || !target)
                return;
            D3DSURFACE_DESC surface{};
            const HRESULT described = target->GetDesc(&surface);
            target->Release();
            if (FAILED(described) || !surface.Width || !surface.Height)
                return;
            DWORD saved = 0;
            if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &saved)))
                return;
            IDirect3DVertexBuffer8* stream = nullptr;
            IDirect3DIndexBuffer8* indices = nullptr;
            UINT stride = 0, base = 0;
            device->GetStreamSource(0, &stream, &stride);
            device->GetIndices(&indices, &base);
            device->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
            device->SetPixelShader(0);
            device->SetRenderState(D3DRS_ZENABLE, FALSE);
            device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            device->SetRenderState(D3DRS_LIGHTING, FALSE);
            device->SetRenderState(D3DRS_FOGENABLE, FALSE);
            device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
            device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
            device->SetTexture(0, texture);
            device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            device->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
            device->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
            device->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
            device->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            device->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
            // The text lives in the centred 4:3 area, 512 x 448 PS2 units
            const float width = float(surface.Width), height = float(surface.Height);
            const float box = std::min(width, height * (4.0f / 3.0f));
            const float sx = box / 512.0f, sy = box * 0.75f / 448.0f;
            struct Vertex { float x, y, z, w; DWORD colour; float u, v; };
            constexpr float cell = 64.0f / AtlasSize;
            for (const Icon& icon : icons)
            {
                const float side = IconWidth * sy;
                const float left = width * 0.5f + icon.x * sx + (IconWidth * sx - side) * 0.5f - 0.5f;
                const float top = height * 0.5f + icon.y * sy - 0.5f;
                const float u = float(icon.image % 8) * cell, v = float(family * 4 + icon.image / 8) * cell;
                const Vertex quad[] = {
                    { left, top, 0, 1, 0xFFFFFFFF, u, v },
                    { left + side, top, 0, 1, 0xFFFFFFFF, u + cell, v },
                    { left, top + side, 0, 1, 0xFFFFFFFF, u, v + cell },
                    { left + side, top + side, 0, 1, 0xFFFFFFFF, u + cell, v + cell },
                };
                device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
            }
            device->ApplyStateBlock(saved);
            device->SetStreamSource(0, stream, stride);
            device->SetIndices(indices, base);
            if (stream)
                stream->Release();
            if (indices)
                indices->Release();
            device->DeleteStateBlock(saved);
        }

        // Which kind of input came last: any pad button or stick, or any key,
        // mouse button or mouse movement
        void track_input()
        {
            if (pad::activity(0.4f))
            {
                lastWasPad = true;
                return;
            }
            BYTE keys[256];
            if (GetKeyboardState(keys))
            {
                for (int k = 1; k < 256; ++k)
                    if (keys[k] & 0x80)
                    {
                        lastWasPad = false;
                        return;
                    }
            }
            POINT cursor{};
            if (GetCursorPos(&cursor) && (cursor.x != lastCursor.x || cursor.y != lastCursor.y))
            {
                if (lastCursor.x || lastCursor.y)
                    lastWasPad = false;
                lastCursor = cursor;
            }
        }
    }

    void install_icons(const Settings& s)
    {
        if (s.buttonIcons == 0)
        {
            logfile::line("Button icons: off, the text keeps L1 and R1");
            return;
        }
        family = s.buttonIcons == 2 ? 1 : 0;
        const pattern::Section text = pattern::section(nullptr, ".text");
        uint8_t* lineFn = pattern::find_unique(text, pattern::parse("0F BF 05 ? ? ? ? 0F B7 0D ? ? ? ? 3B C1 0F 8D ? ? ? ? 8D 14 80 A1"));
        uint8_t* glyphFn = pattern::find_unique(text, pattern::parse("8B 44 24 04 85 C0 74 41 8B 44 24 08 85 C0 8B 4C 24 0C 66 A3"));
        uint8_t* measureFn = pattern::find_unique(text, pattern::parse("83 EC 0C 55 8B 6C 24 18 33 D2 3B EA 75 07 33 C0"));
        if (!lineFn || !glyphFn || !measureFn)
        {
            logfile::line("Button icons: NOT FOUND (line %s, glyphs %s, measure %s)", lineFn ? "found" : "missing",
                glyphFn ? "found" : "missing", measureFn ? "found" : "missing");
            return;
        }
        const bool ok = hook::create(glyphFn, &glyphs, &realGlyphs) && hook::create(measureFn, &measure, &realMeasure) &&
            hook::create(lineFn, &line, &realLine);
        display::on_device_ready().push_back(&load_icons);
        display::on_overlay().push_back(&draw_icons);
        display::on_present().push_back(&track_input);
        logfile::line("Button icons: %s, %s style", ok ? "on" : "NOT SET", family ? "PlayStation" : "Xbox");
    }

    void install_pad(const Settings& s)
    {
        install_icons(s);
        if (s.smallMotor <= 0.0f)
        {
            logfile::line("Rumble: SmallMotor = 0, the game's own rumble only");
            return;
        }
        smallMotor = s.smallMotor;
        const pattern::Section text = pattern::section(nullptr, ".text");
        uint8_t* padRef = pattern::find_unique(text, pattern::parse(
            "8B 44 24 04 8B 0D ? ? ? ? 69 C0 58 01 00 00 03 C1 8A 0D ? ? ? ? 84 C9 74 0B 85 C0 74 07 8B 80 DC 00 00 00"));
        uint8_t* pollFn = pattern::find_unique(text, pattern::parse("A0 ? ? ? ? 84 C0 C6 05 ? ? ? ? 00 0F 84 ? ? ? ? 56 57 E8"));
        if (!padRef || !pollFn)
        {
            logfile::line("Rumble: NOT FOUND (pads %s, poll %s)", padRef ? "found" : "missing", pollFn ? "found" : "missing");
            return;
        }
        pads = *reinterpret_cast<uint8_t***>(padRef + 6);
        if (!hook::create(pollFn, &poll, &realPoll))
        {
            logfile::line("Rumble: NOT SET");
            return;
        }
        display::on_background_pause().push_back(&rest_rumble);
    }
}
