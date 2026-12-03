// Presentation at any resolution and aspect ratio.
//
// Ported from ThirteenAG's SilentHill3.FusionFix (WidescreenFixesPack,
// source/SilentHill3.FusionFix/Widescreen.ixx, GPL-3.0). Its notes, kept:
//
// The game draws the 3D scene into an off-screen render target, runs its post
// effects on it and composites it to the back buffer; 2D is laid out on the
// PS2's 512x448 screen and converted to render target pixels by two functions.
// Here the render target and the back buffer get the window's resolution, the
// 3D view widens (Hor+), and the 2D conversion places each element according
// to what it is:
//   - interface, text, menus, items, map markers: a centred 4:3 area,
//   - effects positioned from the 3D view (particles, blood, lens flares,
//     light haze, screen noise) and full-screen fades and backdrops: the whole
//     screen,
//   - full-screen notes and pictures: as released, or filling the screen.
// Movies keep their intended 14:9 shape (the PC files are anamorphic 512x384),
// fitted whole into the game's 4:3 area or the whole screen. Cutscenes keep
// their authored framing with borders, or fill the screen Hor+.
//
// Our changes: MinHook and our own stubs instead of safetyhook and injector,
// settings from sh3_linux.ini, and a log line per part.

#include "widescreen.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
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
        struct Size2D
        {
            int32_t w, h;
        };
        struct DisplaySizes
        {
            Size2D mode, target;
        };
        struct PresentVertex
        {
            float x, y, rest[4];
        };
        struct DisplayMode
        {
            int32_t width, height;
            D3DFORMAT format;
        };
        struct DisplayModes
        {
            DisplayMode* modes;
            int32_t count;
            DisplayMode current, pending;
            int32_t selection;
            char label[64];
        };
        static_assert(sizeof(DisplayMode) == 12 && offsetof(DisplayModes, label) == 0x24);

        Settings settings;
        Addresses addr;
        pattern::Section text;
        int notSet = 0;

        struct
        {
            int32_t width = 0, height = 0;
            int32_t renderWidth = 0, renderHeight = 0;
            float aspect = 4.0f / 3.0f;
            float scale = 1.0f;     // aspect / (4:3)
        } screen;

        Size2D renderOverride{};
        bool havePending = false;
        Size2D pendingSize{};
        float hudScale = 1.0f;
        float mouseOffset = 0.0f;
        int32_t mouseBound = 0;
        float logoRight = 0.0f;
        void* logoLeftEdges[4] = {};

        Size2D* renderTargetSize = nullptr;
        Size2D* presentSize = nullptr;
        DisplaySizes* displaySize = nullptr;
        Size2D* videoSize = nullptr;
        float* projectionBase = nullptr;
        float* cursorX = nullptr;
        PresentVertex* presentQuad = nullptr;
        float* presentQuadRight = nullptr;
        float* presentQuadBottom = nullptr;
        float* presentQuadBottom2 = nullptr;
        float* blendQuadX[4] = {};
        float* blendQuadY[4] = {};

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

        std::vector<uint8_t*> find_all(const char* name, const char* bytes)
        {
            auto hits = pattern::find_all(text, pattern::parse(bytes));
            if (hits.empty())
            {
                logfile::line("  %-15s NOT FOUND", name);
                ++notSet;
            }
            return hits;
        }

        template<class T>
        T* pointer_at(const uint8_t* at)
        {
            uint32_t value = 0;
            std::memcpy(&value, at, sizeof(value));
            return reinterpret_cast<T*>(static_cast<uintptr_t>(value));
        }

        void check(bool ok, const char* what)
        {
            if (!ok)
            {
                logfile::line("  %-15s NOT SET", what);
                ++notSet;
            }
        }

        template<class T>
        bool write_value(void* at, T value)
        {
            return hook::write(at, &value, sizeof(value));
        }

        bool make_ret(uint8_t* at)
        {
            return at && write_value<uint8_t>(at, 0xC3);
        }

        void refresh_geometry()
        {
            screen.aspect = float(screen.width) / float(screen.height);
            screen.scale = screen.aspect / (4.0f / 3.0f);
            hudScale = std::min(1.0f, 1.0f / screen.scale);
            mouseOffset = (512.0f / hudScale - 512.0f) * 0.5f;
            mouseBound = int32_t(std::floor(float(screen.width) * hudScale));
            const float left = (float(screen.renderWidth) - float(screen.renderHeight) * 4.0f / 3.0f) * 0.5f;
            logoRight = float(screen.renderWidth) - left;
            for (void* edge : logoLeftEdges)
            {
                if (edge)
                    write_value<float>(edge, left - 0.5f);
            }
        }

        // ---- Cutscenes: the cutscene player asks for its bars every frame ----

        uint32_t frameCounter = 0;
        uint32_t cutsceneFrame = 0x80000000;
        constexpr float VisibleWithBars = 1.0f - 0.20089285f;    // height left between the native bars
        float nativeBorder = 0.5f;
        float currentBorder = 0.5f;
        float zero = 0.0f;

        bool in_cutscene()
        {
            return frameCounter - cutsceneFrame <= 2;
        }

        void __cdecl cutscene_seen(hook::Regs*)
        {
            cutsceneFrame = frameCounter;
        }

        // ---- 3D view: Hor+, the FOV multiplier, cutscene framing ----

        float(__cdecl* realScaleX)() = nullptr;
        float(__cdecl* realScaleY)() = nullptr;

        void view_scale(float& x, float& y)
        {
            x = 1.0f / screen.scale;
            y = 1.0f;
            if (in_cutscene() && settings.cutsceneBorders && screen.scale < 1.0f)
            {
                x = 1.0f;
                y = screen.scale;
            }
        }

        float gameplay_factor(float nativeX)
        {
            if (in_cutscene() || !addr.player || !*addr.player || (addr.aiming && *addr.aiming) ||
                (addr.eventId && *addr.eventId != -1) || (addr.cameraMode && *addr.cameraMode != 0) ||
                (addr.cameraFlags && (*addr.cameraFlags & 3)) || (addr.renderMode && *addr.renderMode == 2) ||
                (addr.pauseActive && *addr.pauseActive))
                return 1.0f;
            const float factor = std::isfinite(settings.fovFactor) ? std::clamp(settings.fovFactor, 0.5f, 2.0f) : 1.0f;
            if (factor == 1.0f || !addr.projectionDistance || !projectionBase)
                return 1.0f;
            // Native projection: width = 512 / base / scaleX, m00 = 2 * distance / width
            const float horizontal = *addr.projectionDistance * *projectionBase * nativeX / (256.0f * screen.scale);
            if (!std::isfinite(horizontal) || horizontal <= 0.0f)
                return 1.0f;
            constexpr float HalfLimit = 1.3089969389957472f;    // 150 degrees wide at most
            const float halfAngle = std::atan(1.0f / horizontal);
            const float scaled = std::min(halfAngle * factor, std::max(halfAngle, HalfLimit));
            return std::tan(scaled) * horizontal;
        }

        float __cdecl scale_x()
        {
            float x, y;
            view_scale(x, y);
            const float native = realScaleX();
            return native * x / gameplay_factor(native);
        }

        float __cdecl scale_y()
        {
            float x, y;
            view_scale(x, y);
            return realScaleY() * y / gameplay_factor(realScaleX());
        }

        // The game's own value, for 2D laid out in the 4:3 area (cursor, picked-up item)
        float __cdecl native_scale_x()
        {
            return realScaleX();
        }

        // ---- 2D: PS2 screen coordinates (1/16 px, centre at 2048) to render target pixels ----

        enum class Layout2D { Interface, Stretch, Fill, FillWidePicture };
        Layout2D currentLayout = Layout2D::Interface;
        bool drawingMemoPicture = false;
        int(__cdecl* renderWidth)() = nullptr;
        int(__cdecl* renderHeight)() = nullptr;
        float(__cdecl* realGsX)(int) = nullptr;
        float(__cdecl* realGsY)(int) = nullptr;
        float*(__cdecl* realSprite)(uint8_t*) = nullptr;
        int(__cdecl* realMemoPicture)(int, int) = nullptr;

        void box(Layout2D layout, float w, float h, float& boxW, float& boxH)
        {
            const bool wider = w * 3.0f >= h * 4.0f;
            switch (layout)
            {
                case Layout2D::Stretch:
                    boxW = w;
                    boxH = h;
                    break;
                case Layout2D::Fill:
                case Layout2D::FillWidePicture:
                    boxW = std::max(w, h * (layout == Layout2D::FillWidePicture ? 14.0f / 9.0f : 4.0f / 3.0f));
                    boxH = boxW * 0.75f;
                    break;
                default:
                    boxW = wider ? h * 4.0f / 3.0f : w;
                    boxH = wider ? h : w * 0.75f;
                    break;
            }
        }

        float map_x(Layout2D layout, int gs)
        {
            const float w = float(renderWidth()), h = float(renderHeight());
            float boxW, boxH;
            box(layout, w, h, boxW, boxH);
            return w * 0.5f + (gs / 16.0f - 2048.0f) * boxW / 512.0f;
        }

        float map_y(Layout2D layout, int gs)
        {
            const float w = float(renderWidth()), h = float(renderHeight());
            float boxW, boxH;
            box(layout, w, h, boxW, boxH);
            return h * 0.5f + (gs / 16.0f - 2048.0f) * boxH / 448.0f;
        }

        // Menus = Fill: while no gameplay is on screen (title and main menu,
        // pause, inventory, save and load), the 4:3 interface is scaled up to
        // cover the screen, cropping its top and bottom
        Layout2D layout_now()
        {
            if (currentLayout != Layout2D::Interface || !settings.fillMenus)
                return currentLayout;
            const bool menu = !addr.player || !*addr.player || (addr.pauseActive && *addr.pauseActive);
            return menu ? Layout2D::Fill : Layout2D::Interface;
        }

        bool gsHooked = false;
        bool interfaceHidden = false;
        constexpr float OffScreen = -100000.0f;

        float __cdecl gs_x(int gs)
        {
            const Layout2D layout = layout_now();
            return interfaceHidden && layout == Layout2D::Interface ? OffScreen : map_x(layout, gs);
        }
        float __cdecl gs_y(int gs)
        {
            const Layout2D layout = layout_now();
            return interfaceHidden && layout == Layout2D::Interface ? OffScreen : map_y(layout, gs);
        }
        float __cdecl gs_stretch_x(int gs) { return map_x(Layout2D::Stretch, gs); }
        float __cdecl gs_stretch_y(int gs) { return map_y(Layout2D::Stretch, gs); }

        // Interface sprites: full-screen ones are fades, backdrops or pictures
        float* __cdecl draw_sprite(uint8_t* sprite)
        {
            auto coord = [&](int offset) { return int(*reinterpret_cast<int16_t*>(sprite + offset)); };
            const uint16_t flags = *reinterpret_cast<uint16_t*>(sprite + 0x42);
            int x0 = coord(12), y0 = coord(14), x1 = coord(16), y1 = coord(18);
            if (flags & 0x80)
            {
                x0 = std::min({ coord(12), coord(16), coord(20), coord(24) });
                x1 = std::max({ coord(12), coord(16), coord(20), coord(24) });
                y0 = std::min({ coord(14), coord(18), coord(22), coord(26) });
                y1 = std::max({ coord(14), coord(18), coord(22), coord(26) });
            }
            if (x0 > x1) std::swap(x0, x1);
            if (y0 > y1) std::swap(y0, y1);
            const bool textured = (flags & 1) != 0 && !(flags & 0x200);
            constexpr int Tolerance = 4 * 16;
            const bool covers = x0 <= -256 * 16 + Tolerance && x1 >= 256 * 16 - Tolerance &&
                y0 <= -224 * 16 + Tolerance && y1 >= 224 * 16 - Tolerance;
            auto centredSpan = [](int low, int high, int halfPixels)
            {
                return std::abs(low + halfPixels * 16) <= Tolerance && std::abs(high - halfPixels * 16) <= Tolerance;
            };
            const bool fullWidth = centredSpan(x0, x1, 256);
            const bool memoPicture = drawingMemoPicture && centredSpan(y0, y1, 256);

            const Layout2D saved = currentLayout;
            if (covers && !textured)
                currentLayout = Layout2D::Stretch;     // fades, flashes, black backdrops
            else if (textured && settings.fullscreenImages && fullWidth && (memoPicture || centredSpan(y0, y1, 224)))
                currentLayout = memoPicture ? Layout2D::FillWidePicture : Layout2D::Fill;
            float* result = realSprite(sprite);
            currentLayout = saved;
            return result;
        }

        // The memo sprite is square, with 384 lines of artwork between its black bands
        int __cdecl draw_memo_picture(int picture, int nextPicture)
        {
            const bool saved = drawingMemoPicture;
            drawingMemoPicture = true;
            const int result = realMemoPicture(picture, nextPicture);
            drawingMemoPicture = saved;
            return result;
        }

        // Redirects calls to the 2D conversion in [start, end) to the full-width versions
        int stretch_calls(uint8_t* start, size_t size, uint8_t* gsx, uint8_t* gsy)
        {
            int changed = 0;
            for (uint8_t* at = start; at + 5 <= start + size; ++at)
            {
                if (*at != 0xE8)
                    continue;
                void* target = hook::branch_target(at);
                if (target == gsx)
                    changed += hook::write_call(at, reinterpret_cast<void*>(&gs_stretch_x));
                else if (target == gsy)
                    changed += hook::write_call(at, reinterpret_cast<void*>(&gs_stretch_y));
            }
            return changed;
        }

        // ---- Movies: their intended shape, in the 4:3 area or the whole screen ----

        void(__cdecl* setMovieRect)(float, float, float, float) = nullptr;

        void __cdecl movie_rect(float, float, float, float)
        {
            const float rtW = float(renderTargetSize->w), rtH = float(renderTargetSize->h);
            const float videoW = float(videoSize->w), videoH = float(videoSize->h);
            // The released movies are 512x384 shown at 14:9; replacements carry their own shape
            float content = 14.0f / 9.0f;
            if (videoW > 0 && videoH > 0 && std::abs(videoW * 3.0f - videoH * 4.0f) > 1.0f)
                content = videoW / videoH;
            const float screenAspect = float(screen.width) / float(screen.height);
            const float area = settings.movies == 0 ? 4.0f / 3.0f : screenAspect;
            const float wn = std::min(1.0f, area / screenAspect) * std::min(1.0f, content / area);
            const float hn = wn * screenAspect / content;
            const float x0 = rtW * (1.0f - wn) * 0.5f, y0 = rtH * (1.0f - hn) * 0.5f;
            setMovieRect(x0, y0, rtW - x0, rtH - y0);
        }

        // ---- Resolution of the window, the render target and the back buffer ----

        void apply_resolution()
        {
            const Size2D size = havePending ? pendingSize : Size2D{ screen.width, screen.height };
            *renderTargetSize = renderOverride.w ? renderOverride : size;
            *presentSize = size;
            displaySize->mode = displaySize->target = size;
        }

        void __cdecl set_resolution(hook::Regs*)
        {
            apply_resolution();
        }

        DisplayModes* nativeModes = nullptr;

        void select_applied_mode()
        {
            if (!nativeModes || !nativeModes->modes)
                return;
            for (int32_t i = 0; i < nativeModes->count; ++i)
            {
                if (nativeModes->modes[i].width == screen.width && nativeModes->modes[i].height == screen.height)
                {
                    nativeModes->selection = i;
                    nativeModes->pending = nativeModes->modes[i];
                    return;
                }
            }
        }

        void __cdecl restore_resolution(hook::Regs*)
        {
            havePending = false;
            auto& state = display::get();
            state.backBufferWidth = screen.width;
            state.backBufferHeight = screen.height;
            apply_resolution();
            select_applied_mode();
        }

        void confirm_resolution(IDirect3DDevice8* device)
        {
            IDirect3DSurface8* buffer = nullptr;
            if (FAILED(device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &buffer)))
                return;
            D3DSURFACE_DESC desc{};
            const HRESULT result = buffer->GetDesc(&desc);
            buffer->Release();
            if (FAILED(result) || !desc.Width || !desc.Height)
                return;
            const bool requested = havePending;
            havePending = false;
            screen.width = static_cast<int32_t>(desc.Width);
            screen.height = static_cast<int32_t>(desc.Height);
            screen.renderWidth = renderOverride.w ? renderOverride.w : screen.width;
            screen.renderHeight = renderOverride.h ? renderOverride.h : screen.height;
            apply_resolution();
            refresh_geometry();
            if (requested)
                select_applied_mode();
            logfile::line("Widescreen: %dx%d, 3D at %dx%d, %.3f:1", screen.width, screen.height, screen.renderWidth,
                screen.renderHeight, screen.aspect);
        }

        // The options screen's list of sizes: every mode the monitor offers
        IDirect3D8*(__cdecl* getDirect3D)() = nullptr;
        void*(__cdecl* gameAllocate)(size_t) = nullptr;
        void(__cdecl* gameFree)(void*) = nullptr;
        int(__cdecl* nativeSetSize)(int, int) = nullptr;
        uint8_t* modesReady = nullptr;

        void __cdecl fill_display_modes(DisplayModes* list, int)
        {
            nativeModes = list;
            std::vector<DisplayMode> modes{ list->current };
            auto add = [&](DWORD width, DWORD height)
            {
                if (width >= 640 && width <= 16384 && height >= 480 && height <= 16384)
                    modes.push_back({ static_cast<int32_t>(width), static_cast<int32_t>(height), list->current.format });
            };
            const auto& state = display::get();
            if (state.mode == display::Mode::Windowed)
            {
                MONITORINFOEXW monitor{};
                monitor.cbSize = sizeof(monitor);
                const wchar_t* device = GetMonitorInfoW(MonitorFromWindow(state.window, MONITOR_DEFAULTTOPRIMARY), &monitor) ? monitor.szDevice : nullptr;
                for (DWORD index = 0;; ++index)
                {
                    DEVMODEW mode{};
                    mode.dmSize = sizeof(mode);
                    if (!EnumDisplaySettingsW(device, index, &mode))
                        break;
                    if (mode.dmBitsPerPel >= 16)
                        add(mode.dmPelsWidth, mode.dmPelsHeight);
                }
            }
            else if (state.mode == display::Mode::Fullscreen)
            {
                IDirect3D8* d3d = getDirect3D();
                const UINT count = d3d->GetAdapterModeCount(D3DADAPTER_DEFAULT);
                for (UINT index = 0; index < count; ++index)
                {
                    D3DDISPLAYMODE mode{};
                    if (SUCCEEDED(d3d->EnumAdapterModes(D3DADAPTER_DEFAULT, index, &mode)) &&
                        SUCCEEDED(d3d->CheckDeviceType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, mode.Format, list->current.format, FALSE)))
                        add(mode.Width, mode.Height);
                }
            }
            std::sort(modes.begin(), modes.end(), [](const DisplayMode& a, const DisplayMode& b)
            {
                return a.width != b.width ? a.width < b.width : a.height < b.height;
            });
            modes.erase(std::unique(modes.begin(), modes.end(), [](const DisplayMode& a, const DisplayMode& b)
            {
                return a.width == b.width && a.height == b.height;
            }), modes.end());
            auto replacement = static_cast<DisplayMode*>(gameAllocate(modes.size() * sizeof(DisplayMode)));
            if (!replacement)
                return;
            std::copy(modes.begin(), modes.end(), replacement);
            gameFree(list->modes);
            list->modes = replacement;
            list->count = static_cast<int32_t>(modes.size());
            auto match = [&](const DisplayMode& want)
            {
                for (size_t i = 0; i < modes.size(); ++i)
                {
                    if (modes[i].width == want.width && modes[i].height == want.height)
                        return static_cast<int32_t>(i);
                }
                return -1;
            };
            int32_t selected = match(list->pending);
            if (selected < 0)
                selected = std::max(0, match(list->current));
            list->selection = selected;
            list->pending = modes[static_cast<size_t>(selected)];
            list->label[0] = '\0';
            *modesReady = 1;
        }

        int __cdecl select_display_size(int width, int height)
        {
            if (display::get().mode != display::Mode::Borderless && (width != screen.width || height != screen.height))
            {
                pendingSize = { width, height };
                havePending = true;
            }
            return nativeSetSize(width, height);
        }

        // ---- Cursor and mouse in the 4:3 interface area ----

        int32_t(__cdecl* realMouseX)() = nullptr;
        int32_t(__cdecl* realMouseY)() = nullptr;

        int32_t __cdecl mouse_x()
        {
            return int32_t(float(realMouseX()) - mouseOffset);
        }

        int32_t __cdecl mouse_y()
        {
            const int32_t y = realMouseY();
            return screen.scale < 1.0f ? int32_t((y - 224.0f) / screen.scale + 224.0f) : y;
        }

        int32_t __cdecl mouse_bound()
        {
            return mouseBound;
        }

        void __cdecl cursor_store(hook::Regs* r)
        {
            *cursorX = float(static_cast<int32_t>(r->eax)) * hudScale;
        }

        // ---- The low-health cross in the lower right corner ----

        float healthX = 0.0f;   // the value the replaced fstp stored, written here by the stub

        float hud_aspect()
        {
            if (settings.hudAspect <= 0.0f)
                return screen.aspect;
            return std::clamp(settings.hudAspect, 4.0f / 3.0f, std::max(4.0f / 3.0f, screen.aspect));
        }

        void __cdecl health_cross(hook::Regs* r)
        {
            const float width = float(screen.height) * hud_aspect();
            const float offset = (float(screen.width) + width) * 0.5f - float(screen.width) * hudScale;
            *reinterpret_cast<float*>(r->ecx - 0x18) = healthX * hudScale + offset;
        }

        // ---- Half-pixel alignment of the final picture and the frame blend ----

        void __cdecl present_quad(hook::Regs*)
        {
            const float w = float(renderTargetSize->w) - 0.5f, h = float(renderTargetSize->h) - 0.5f;
            presentQuad[0].x = w;     presentQuad[0].y = -0.5f;
            presentQuad[1].x = -0.5f; presentQuad[1].y = -0.5f;
            *presentQuadRight = w;    *presentQuadBottom2 = h;
            presentQuad[3].x = -0.5f; *presentQuadBottom = h;
        }

        void __cdecl blend_x(hook::Regs*)
        {
            for (float* x : blendQuadX)
                *x = float(renderTargetSize->w) - 0.5f;
        }

        void __cdecl blend_y(hook::Regs*)
        {
            for (float* y : blendQuadY)
                *y = float(renderTargetSize->h) - 0.5f;
        }

        // ---- Cutscene borders, drawn at Present ----

        void draw_borders()
        {
            ++frameCounter;
            IDirect3DDevice8* device = display::get().device;
            const int mode = std::clamp(settings.cutsceneBorders, 0, 3);
            if (!device || !in_cutscene() || !mode)
                return;
            const auto& state = display::get();
            const LONG width = static_cast<LONG>(state.backBufferWidth);
            const LONG height = static_cast<LONG>(state.backBufferHeight);
            const float boxWidth = std::min(float(width), float(height) * (4.0f / 3.0f));
            const float visible = (mode & 1) ? VisibleWithBars : 1.0f;
            const LONG side = (mode & 2) ? std::max(0L, LONG((width - boxWidth) * 0.5f)) : 0;
            const LONG top = std::max(0L, LONG((height - boxWidth * 0.75f * visible) * 0.5f));
            const D3DRECT borders[4] = { { 0, 0, side, height }, { width - side, 0, width, height },
                { 0, 0, width, top }, { 0, height - top, width, height } };
            D3DVIEWPORT8 previous = {};
            D3DVIEWPORT8 full = { 0, 0, DWORD(width), DWORD(height), 0.0f, 1.0f };
            if (SUCCEEDED(device->GetViewport(&previous)))
            {
                device->SetViewport(&full);
                for (const auto& border : borders)
                {
                    if (border.x2 > border.x1 && border.y2 > border.y1)
                        device->Clear(1, &border, D3DCLEAR_TARGET, 0xFF000000, 1.0f, 0);
                }
                device->SetViewport(&previous);
            }
        }

        // ---- Alt+Enter through the game's own reset ----

        uint8_t* fullscreenFlag = nullptr;
        uint8_t* forceReset = nullptr;
        int(__cdecl* nativeResetFn)() = nullptr;
        void(__cdecl* nativeEndScene)() = nullptr;
    }

    void install_widescreen(const Settings& s, const Addresses& a)
    {
        settings = s;
        addr = a;
        text = pattern::section(nullptr, ".text");
        notSet = 0;
        logfile::line("Widescreen:");

        // Starting size
        screen.width = s.screenWidth;
        screen.height = s.screenHeight;
        if (s.windowMode == 2 || screen.width <= 0 || screen.height <= 0 || screen.width > 16384 || screen.height > 16384)
            display::desktop_size(screen.width, screen.height);
        if (screen.width <= 0 || screen.height <= 0)
        {
            screen.width = 640;
            screen.height = 480;
        }
        if (s.renderWidth > 0 && s.renderHeight > 0 && s.renderWidth <= 16384 && s.renderHeight <= 16384)
        {
            renderOverride = { s.renderWidth, s.renderHeight };
            screen.renderWidth = s.renderWidth;
            screen.renderHeight = s.renderHeight;
        }
        else
        {
            screen.renderWidth = screen.width;
            screen.renderHeight = screen.height;
        }
        refresh_geometry();
        display::on_present().push_back(&draw_borders);

        // Alt+Enter: the game's resource-aware reset
        uint8_t* reset = find("NativeReset", "A0 ? ? ? ? 83 EC 10 53 33 DB 3A C3 56 57 74 ? 38 1D ? ? ? ? 74 ? E8 ? ? ? ? 38 1D");
        uint8_t* force = find("ForceReset", "38 1D ? ? ? ? 0F 84 ? ? ? ? 3A C3 8B 35 ? ? ? ? 8B 3D");
        uint8_t* endScene = find("EndScene", "A1 ? ? ? ? 85 C0 75 18 E8 ? ? ? ? 8B 08 50 FF 91 8C 00 00 00 C7 05 ? ? ? ? 6C 08 76 88 33 C0 C3");
        if (reset && force && endScene)
        {
            nativeResetFn = reinterpret_cast<int(__cdecl*)()>(reset);
            nativeEndScene = reinterpret_cast<void(__cdecl*)()>(endScene);
            fullscreenFlag = pointer_at<uint8_t>(reset + 19);
            forceReset = pointer_at<uint8_t>(force + 2);
            display::set_native_reset([](display::Mode mode) -> HRESULT
            {
                write_value<uint8_t>(fullscreenFlag, mode == display::Mode::Fullscreen ? 1 : 0);
                write_value<uint8_t>(forceReset, 1);
                const int result = nativeResetFn();
                nativeEndScene();   // the native mode change reopens the scene; Present needs it closed
                return result ? D3D_OK : D3DERR_INVALIDCALL;
            });
        }

        // Resolution
        uint8_t* renderTarget = find("RenderTarget", "A1 ? ? ? ? 53 8B 5C 24 0C 3B C3 55 8B 6C 24 14");
        uint8_t* present = find("PresentSize", "BF ? ? ? ? F3 AB 52");
        auto displays = find_all("DisplaySize", "8B 0D ? ? ? ? 8B 44 24 04 3B C8 8B 4C 24 08 75 08 39 0D");
        if (!renderTarget || !present || displays.empty())
        {
            logfile::line("Widescreen: the resolution variables were not found, so nothing is installed");
            return;
        }
        renderTargetSize = pointer_at<Size2D>(renderTarget + 1);
        presentSize = pointer_at<Size2D>(present + 1);
        displaySize = pointer_at<DisplaySizes>(displays[0] + 2);

        // The render target size is ours: the game's setters and its list of sizes are off
        check(make_ret(find("SetRenderTarget", "51 A1 ? ? ? ? 53 8B 5C 24 0C 3B C3")), "SetRenderTarget");
        {
            char store[96];
            const auto v = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(renderTargetSize));
            wsprintfA(store, "8B 44 24 04 8B 4C 24 08 A3 %02X %02X %02X %02X", v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF, v >> 24);
            check(make_ret(find("StoreRenderTgt", store)), "StoreRenderTgt");
        }
        check(make_ret(find("RenderTgtList", "8B 07 83 EC 0C 53 33 DB 3B C3 56")), "RenderTgtList");

        struct Site { const char* name; const char* bytes; size_t length; };
        const Site sizeSites[] =
        {
            { "CreateSize", "89 15 ? ? ? ? 8B 10 50 FF 52 3C 85 C0", 6 },
            { "ResetSize", "89 0D ? ? ? ? 89 15 ? ? ? ? E8 ? ? ? ? B8 ? ? ? ? E8 ? ? ? ? 84 C0 75", 12 },
            { "DefaultSize", "A3 ? ? ? ? 89 0D ? ? ? ? A3 ? ? ? ? C7 05 ? ? ? ? 3C 00", 16 },
        };
        for (const auto& site : sizeSites)
        {
            if (uint8_t* at = find(site.name, site.bytes))
                check(hook::Stub(at, site.length).call(&set_resolution).finish(), site.name);
        }
        if (uint8_t* failed = find("FailedReset", "89 35 ? ? ? ? 5E 33 C0 5B 83 C4 10"))
            check(hook::Stub(failed, 6).call(&restore_resolution).finish(), "FailedReset");
        apply_resolution();
        display::on_device_ready().push_back(&confirm_resolution);

        if (uint8_t* enumerate = find("DisplayModes", "81 EC D8 00 00 00 55 8B AC 24 E0 00 00 00 56 57 E8"))
        {
            getDirect3D = reinterpret_cast<decltype(getDirect3D)>(hook::branch_target(enumerate + 0x3C));
            gameFree = reinterpret_cast<decltype(gameFree)>(hook::branch_target(enumerate + 0x27));
            gameAllocate = reinterpret_cast<decltype(gameAllocate)>(hook::branch_target(enumerate + 0x5F));
            modesReady = pointer_at<uint8_t>(enumerate + 0x34);
            check(getDirect3D && gameFree && gameAllocate && hook::write_jump(enumerate, reinterpret_cast<void*>(&fill_display_modes)), "DisplayModes");
        }
        uint8_t* applyMode = find("ApplyMode", "8B 56 04 8B 06 52 50 E8 ? ? ? ? E8 ? ? ? ? 8B 0D");
        uint8_t* retryMode = find("RetryMode", "8B 44 3E 04 8B 0C 3E 50 51 E8 ? ? ? ? E8 ? ? ? ? 8B 15");
        if (applyMode && retryMode)
        {
            nativeSetSize = reinterpret_cast<decltype(nativeSetSize)>(hook::branch_target(applyMode + 7));
            check(hook::write_call(applyMode + 7, reinterpret_cast<void*>(&select_display_size)) &&
                hook::write_call(retryMode + 9, reinterpret_cast<void*>(&select_display_size)), "ApplyMode");
        }

        // 3D view: Hor+, keeping the game's zoom effects; cutscene framing
        auto scale = find_all("ViewScale", "6A 02 E8 ? ? ? ? 83 C4 04 85 C0 74 07 D9 05 ? ? ? ? C3 D9 05 ? ? ? ? D8 0D ? ? ? ? C3");
        if (scale.size() == 2)
        {
            projectionBase = pointer_at<float>(scale[0] + 23);
            check(hook::create(scale[0], &scale_x, &realScaleX) && hook::create(scale[1], &scale_y, &realScaleY), "ViewScale");
            for (const char* signature : { "E8 ? ? ? ? D9 9D 9C FE FF FF E8", "E8 ? ? ? ? D9 9D A0 FE FF FF" })
            {
                if (uint8_t* call = find("NativeScaleX", signature))
                    check(hook::write_call(call, reinterpret_cast<void*>(&native_scale_x)), "NativeScaleX");
            }
        }
        else if (!scale.empty())
            check(false, "ViewScale (expected two)");

        if (uint8_t* cutscene = find("Cutscene", "6A 06 E8 ? ? ? ? 66 8B 44 24 08"))
        {
            void* target = hook::branch_target(cutscene + 2);
            check(hook::Stub(cutscene, 7).call(&cutscene_seen).raw({ 0x6A, 0x06 }).call_to(target).finish(), "Cutscene");
        }

        // The native cinematic bars on or off, and no 2-pixel side bars
        if (uint8_t* bars = find("CinemaBars", "D9 05 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00 D8 C9"))
        {
            nativeBorder = *pointer_at<float>(bars + 2);
            currentBorder = (settings.cutsceneBorders & 1) ? nativeBorder : 0.0f;
            float* mine = &currentBorder;
            check(write_value(bars + 2, mine), "CinemaBars");
        }
        for (const char* signature : { "D8 0D ? ? ? ? A3 ? ? ? ? A1 ? ? ? ? 6A 00 D9 5C 24 14", "D8 0D ? ? ? ? DC C0 D9 54 24 0C D9 5C 24 04 E8" })
        {
            if (uint8_t* side = find("SideBars", signature))
            {
                float* mine = &zero;
                check(write_value(side + 2, mine), "SideBars");
            }
        }

        // 2D conversion: the X function, directly followed by the Y function
        uint8_t* gsx = find("Gs2D", "51 E8 ? ? ? ? 89 44 24 00 DB 44 24 00 DB 44 24 08 D8 0D ? ? ? ? D8 25 ? ? ? ? D8 05 ? ? ? ? DE C9 D8 0D ? ? ? ? 59 C3 90 90 "
            "51 E8 ? ? ? ? 89 44 24 00 DB 44 24 00 DB 44 24 08 D8 0D ? ? ? ? D8 25 ? ? ? ? D8 05 ? ? ? ? DE C9 D8 0D ? ? ? ? 59 C3 90 90 E9");
        if (gsx)
        {
            uint8_t* gsy = gsx + 0x30;
            renderWidth = reinterpret_cast<decltype(renderWidth)>(hook::branch_target(gsx + 1));
            renderHeight = reinterpret_cast<decltype(renderHeight)>(hook::branch_target(gsy + 1));

            // Effects placed from the 3D view use the whole screen: lens flares, light haze, the fog layer,
            // the lens flare occlusion test, and the PS2 packet interpreter (particles, blood, screen effects)
            struct Effect { const char* name; const char* bytes; size_t size; };
            const Effect effects[] =
            {
                { "LensFlare", "83 EC 70 8B 48 0C 8B 50 08 C1 E1 08", 0x1A1 },
                { "LensFlareRot", "83 EC 70 8B 48 0C 53 8B 9C 24 84 00 00 00", 0x185 },
                { "LightHaze", "55 8B EC 83 E4 F0 81 EC D4 00 00 00 A1 ? ? ? ?", 0xA71 },
                { "FogLayer", "55 8B EC 83 E4 F0 83 EC 34 D9 05 ? ? ? ? A1 ? ? ? ? D8 25 ? ? ? ? 89 44 24 30", 0x394 },
                { "FlareOcclusion", "55 8B EC 83 E4 F0 83 EC 74 53 56 57 68 ? ? ? ?", 0x90D },
            };
            for (const auto& effect : effects)
            {
                if (uint8_t* start = find(effect.name, effect.bytes))
                    check(stretch_calls(start, effect.size, gsx, gsy) > 0, effect.name);
            }
            for (const char* signature : { "E8 ? ? ? ? 8B 0D ? ? ? ? 6B C9 1C D9 99", "E8 ? ? ? ? D9 5E FC D9 07 D8 0D ? ? ? ? E8 ? ? ? ? 50" })
            {
                if (uint8_t* call = find("PacketEffects", signature))
                    check(hook::write_call(call, reinterpret_cast<void*>(&gs_stretch_x)), "PacketEffects");
            }

            gsHooked = hook::create(gsx, &gs_x, &realGsX) && hook::create(gsy, &gs_y, &realGsY);
            check(gsHooked, "Gs2D");
            if (uint8_t* sprite = find("Sprite", "83 EC 20 53 55 56 8B 74 24 30 66 8B 4E 42"))
                check(hook::create(sprite, &draw_sprite, &realSprite), "Sprite");
            if (uint8_t* memo = find("MemoPicture", "51 56 E8 ? ? ? ? 33 F6 E8 ? ? ? ? 83 F8 0B 0F 87 ? ? ? ? FF 24 85 ? ? ? ? 8B 44 24 0C 50 E8"))
                check(hook::create(memo, &draw_memo_picture, &realMemoPicture), "MemoPicture");
        }

        // Mouse in the 4:3 interface area
        uint8_t* cursorWidth = find("CursorWidth", "D8 05 ? ? ? ? D9 5C 24 04 E8 ? ? ? ? D8 0D ? ? ? ? 8B 4C 24 04 68 80 00 00 00 6A 01");
        uint8_t* cursorStore = find("CursorStore", "DB 44 24 00 D9 1D ? ? ? ? E8 ? ? ? ? 89 44 24 00 DB 44 24 00 D9 1D ? ? ? ? 83 C4 14 C3");
        if (cursorWidth && cursorStore)
        {
            cursorX = pointer_at<float>(cursorWidth + 2);
            // fadd [cursorX], then fmul [hudScale]
            check(hook::Stub(cursorWidth, 6).original().raw_address({ 0xD8, 0x0D }, &hudScale).finish(), "CursorWidth");
            check(hook::Stub(cursorStore, 10).call(&cursor_store).finish(), "CursorStore");
        }
        if (uint8_t* mouse = find("MouseX", "E8 ? ? ? ? 8B F0 E8 ? ? ? ? 8B 0D ? ? ? ? 85 C9"))
        {
            realMouseX = reinterpret_cast<decltype(realMouseX)>(hook::branch_target(mouse));
            void* mouseYFunction = hook::branch_target(mouse + 7);
            check(hook::write_call(mouse, reinterpret_cast<void*>(&mouse_x)) && hook::create(mouseYFunction, &mouse_y, &realMouseY), "Mouse");
        }
        if (uint8_t* bounds = find("MouseBounds", "E8 ? ? ? ? 8B C8 8B C6 C1 E0 09 99"))
            check(hook::write_call(bounds, reinterpret_cast<void*>(&mouse_bound)), "MouseBounds");

        // The low-health cross: fstp [ecx-18h]; fld st(0) becomes fstp [healthX]; place it; fld st(0)
        if (uint8_t* health = find("HealthCross", "D9 59 E8 D9 C0 D8 48 F8 D9 59 EC 7C DE 6A 01"))
            check(hook::Stub(health, 5).raw_address({ 0xD9, 0x1D }, &healthX).call(&health_cross).raw({ 0xD9, 0xC0 }).finish(), "HealthCross");

        // A black inventory backdrop wide enough for any screen
        if (uint8_t* backdrop = find("Backdrop", "B8 00 01 00 00 BA 00 FF FF FF 8B E8"))
            check(write_value<int32_t>(backdrop + 1, 1024) && write_value<int32_t>(backdrop + 6, -1024), "Backdrop");

        // Logos and credits pictures in the 4:3 area
        {
            uint8_t* logoLeft = find("LogoLeft", "A1 ? ? ? ? 6A 05 C7 44 24 18");
            uint8_t* logoLeft2 = find("LogoLeft2", "C7 44 24 50 ? ? ? ? C7 44 24 58 ? ? ? ? C7 44 24 5C ? ? ? ? C7 44 24 64");
            uint8_t* logoRightAt = find("LogoRight", "D8 25 ? ? ? ? 8D 54 24 0C 52 6A 02");
            uint8_t* creditsLeft = find("CreditsLeft", "6A 05 C7 44 24 1C");
            uint8_t* creditsLeft2 = find("CreditsLeft2", "C7 44 24 54 ? ? ? ? C7 44 24 5C ? ? ? ? C7 44 24 60 ? ? ? ? C7 44 24 68");
            uint8_t* creditsRight = find("CreditsRight", "D8 25 ? ? ? ? 8D 4C 24 10 51 6A 02 D9 54 24 34");
            float* mine = &logoRight;
            if (logoRightAt)
                check(write_value<uint16_t>(logoRightAt, 0x05D9) && write_value(logoRightAt + 2, mine), "LogoRight");     // fsub -> fld
            if (creditsRight)
                check(write_value<uint16_t>(creditsRight, 0x05D9) && write_value(creditsRight + 2, mine), "CreditsRight");
            logoLeftEdges[0] = logoLeft ? logoLeft + 11 : nullptr;
            logoLeftEdges[1] = logoLeft2 ? logoLeft2 + 4 : nullptr;
            logoLeftEdges[2] = creditsLeft ? creditsLeft + 6 : nullptr;
            logoLeftEdges[3] = creditsLeft2 ? creditsLeft2 + 4 : nullptr;
            refresh_geometry();
        }

        // Movies
        uint8_t* movie = find("MovieRect", "E8 ? ? ? ? A1 ? ? ? ? 83 C4 10 83 E8 00");
        uint8_t* video = find("VideoSize", "8B 0D ? ? ? ? 8B 15 ? ? ? ? 68 ? ? ? ? 50 A1 ? ? ? ? 50 6A 00 6A 01 51 52");
        if (movie && video)
        {
            videoSize = pointer_at<Size2D>(video + 8);
            setMovieRect = reinterpret_cast<decltype(setMovieRect)>(hook::branch_target(movie));
            check(hook::write_call(movie, reinterpret_cast<void*>(&movie_rect)), "MovieRect");
        }

        // Every edge of the present quad at -0.5, not only the far ones
        if (uint8_t* quad = find("PresentQuad", "89 15 ? ? ? ? A3 ? ? ? ? D9 15 ? ? ? ? D9 1D ? ? ? ?"))
        {
            presentQuadRight = pointer_at<float>(quad + 2);
            presentQuad = pointer_at<PresentVertex>(quad + 7);
            presentQuadBottom = pointer_at<float>(quad + 13);
            presentQuadBottom2 = pointer_at<float>(quad + 19);
            // The replaced fst and fstp used one value; drop it, then write the quad
            check(hook::Stub(quad, 23).raw({ 0xDD, 0xD8 }).call(&present_quad).finish(), "PresentQuad");
        }
        uint8_t* blendX = find("BlendQuadX", "D9 15 ? ? ? ? D9 1D ? ? ? ? D9 15 ? ? ? ? D9 1D ? ? ? ? DB");
        uint8_t* blendY = find("BlendQuadY", "D9 15 ? ? ? ? D9 1D ? ? ? ? D9 15 ? ? ? ? D9 1D ? ? ? ? 8B 10");
        if (blendX && blendY)
        {
            for (int i = 0; i < 4; ++i)
            {
                blendQuadX[i] = pointer_at<float>(blendX + 2 + 6 * i);
                blendQuadY[i] = pointer_at<float>(blendY + 2 + 6 * i);
            }
            check(hook::Stub(blendX, 24).raw({ 0xDD, 0xD8, 0xDD, 0xD8 }).call(&blend_x).finish(), "BlendQuadX");
            check(hook::Stub(blendY, 24).raw({ 0xDD, 0xD8, 0xDD, 0xD8 }).call(&blend_y).finish(), "BlendQuadY");
        }

        logfile::line("Widescreen: starting at %dx%d, 3D at %dx%d, FOV x%.2f, cutscene borders %d, movies %s, menus %s, "
                      "full-screen images %s, %d problem(s)",
            screen.width, screen.height, screen.renderWidth, screen.renderHeight, settings.fovFactor, settings.cutsceneBorders,
            settings.movies ? "fill the screen" : "in the 4:3 area", settings.fillMenus ? "fill" : "normal",
            settings.fullscreenImages ? "fill" : "normal", notSet);
    }

    bool hide_interface(bool hide)
    {
        if (!gsHooked)
            return false;
        interfaceHidden = hide;
        return true;
    }

    bool interface_hidden()
    {
        return interfaceHidden;
    }
}
