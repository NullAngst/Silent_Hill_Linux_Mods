// Ported from ThirteenAG's Shared/SilentHill/Display.hpp (WidescreenFixesPack,
// GPL-3.0). Changes from the original: plain functions instead of a header
// namespace, our own import patching, a simpler cursor confinement, and the
// message-pump pause folded in from SilentHill3.FusionFix's dllmain.cpp.

#include "display.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "hook.hpp"
#include "log.hpp"
#include "pattern.hpp"

namespace sh3::display
{
    namespace
    {
        using CreateDeviceFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3D8*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice8**);
        using ResetFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*, D3DPRESENT_PARAMETERS*);
        using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*, const RECT*, const RECT*, HWND, const RGNDATA*);
        using EndSceneFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*);
        using SetGammaRampFn = void(STDMETHODCALLTYPE*)(IDirect3DDevice8*, DWORD, const D3DGAMMARAMP*);
        using DrawPrimitiveFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*, D3DPRIMITIVETYPE, UINT, UINT);
        using DrawIndexedPrimitiveFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*, D3DPRIMITIVETYPE, UINT, UINT, UINT, UINT);
        using Create8Fn = IDirect3D8*(WINAPI*)(UINT);

        State state;
        bool confine = true;
        bool pauseInBackground = true;
        bool vsync = false;
        bool managingWindow = false;
        bool changingMode = false;
        RECT windowRect{};
        bool haveWindowRect = false;
        std::atomic<double> frameLimit{ 0.0 };
        int anisotropy = 0, requestedAnisotropy = 0, maxAnisotropy = -1;
        std::function<HRESULT(Mode)> nativeReset;
        LONG toggleRequested = 0;

        Create8Fn realCreate8 = nullptr;
        CreateDeviceFn realCreateDevice = nullptr;
        ResetFn realReset = nullptr;
        PresentFn realPresent = nullptr;
        EndSceneFn realEndScene = nullptr;
        SetGammaRampFn realSetGammaRamp = nullptr;
        DrawPrimitiveFn realDrawPrimitive = nullptr;
        DrawIndexedPrimitiveFn realDrawIndexedPrimitive = nullptr;
        WNDPROC realWndProc = nullptr;

        decltype(&SetWindowLongA) realSetWindowLongA = &SetWindowLongA;
        decltype(&SetWindowPos) realSetWindowPos = &SetWindowPos;
        decltype(&MoveWindow) realMoveWindow = &MoveWindow;
        decltype(&ChangeDisplaySettingsA) realChangeDisplaySettingsA = &ChangeDisplaySettingsA;
        decltype(&ClipCursor) realClipCursor = &ClipCursor;
        decltype(&ShowWindow) realShowWindow = &ShowWindow;

        RECT monitor_rect(HWND window)
        {
            MONITORINFO info = { sizeof(info), {}, {}, 0 };
            GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &info);
            return info.rcMonitor;
        }

        constexpr LONG WindowedStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE | WS_CLIPSIBLINGS;
        constexpr LONG BorderlessStyle = WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS;

        // Sizes and places the game window for the current mode
        void apply_window()
        {
            if (!state.window)
                return;
            if (state.mode == Mode::Fullscreen)
            {
                const RECT monitor = monitor_rect(state.window);
                managingWindow = false;
                SetWindowLongW(state.window, GWL_STYLE, BorderlessStyle);
                SetWindowLongW(state.window, GWL_EXSTYLE, WS_EX_APPWINDOW);
                realSetWindowPos(state.window, HWND_TOP, monitor.left, monitor.top, state.backBufferWidth, state.backBufferHeight,
                    SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOSENDCHANGING);
                return;
            }

            const RECT monitor = monitor_rect(state.window);
            const LONG style = state.mode == Mode::Borderless ? BorderlessStyle : WindowedStyle;
            const LONG exStyle = WS_EX_APPWINDOW;
            RECT rect = monitor;
            if (state.mode == Mode::Windowed)
            {
                RECT client{ 0, 0, LONG(state.backBufferWidth), LONG(state.backBufferHeight) };
                AdjustWindowRectEx(&client, style, FALSE, exStyle);
                const LONG x = monitor.left + (monitor.right - monitor.left - LONG(state.backBufferWidth)) / 2;
                const LONG y = monitor.top + (monitor.bottom - monitor.top - LONG(state.backBufferHeight)) / 2;
                rect = { x + client.left, y + client.top, x + client.right, y + client.bottom };
                if (haveWindowRect && windowRect.right - windowRect.left == rect.right - rect.left &&
                    windowRect.bottom - windowRect.top == rect.bottom - rect.top)
                    rect = windowRect;
            }
            managingWindow = false;
            SetWindowLongW(state.window, GWL_STYLE, style);
            SetWindowLongW(state.window, GWL_EXSTYLE, exStyle);
            UINT flags = SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE;
            if (state.backBufferWidth >= UINT(monitor.right - monitor.left) || state.backBufferHeight >= UINT(monitor.bottom - monitor.top))
                flags |= SWP_NOSENDCHANGING;
            realSetWindowPos(state.window, HWND_NOTOPMOST, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, flags);
            managingWindow = true;
        }

        // ---- The game's own window calls, ignored while we manage the window ----

        LONG WINAPI set_window_long(HWND window, int index, LONG value)
        {
            if (managingWindow && window == state.window && (index == GWL_STYLE || index == GWL_EXSTYLE))
                return GetWindowLongA(window, index);
            return realSetWindowLongA(window, index, value);
        }

        BOOL WINAPI set_window_pos(HWND window, HWND after, int x, int y, int cx, int cy, UINT flags)
        {
            if (managingWindow && window == state.window)
                flags |= SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER;
            return realSetWindowPos(window, after, x, y, cx, cy, flags);
        }

        BOOL WINAPI move_window(HWND window, int x, int y, int cx, int cy, BOOL repaint)
        {
            if (managingWindow && window == state.window)
                return TRUE;
            return realMoveWindow(window, x, y, cx, cy, repaint);
        }

        // The desktop's display mode is never changed in a window
        LONG WINAPI change_display_settings(DEVMODEA* mode, DWORD flags)
        {
            if (state.mode != Mode::Fullscreen && !(flags & CDS_TEST))
                return DISP_CHANGE_SUCCESSFUL;
            return realChangeDisplaySettingsA(mode, flags);
        }

        // The game minimises itself when it loses the foreground, which only
        // makes sense in exclusive full screen
        BOOL WINAPI show_window(HWND window, int command)
        {
            if (state.mode != Mode::Fullscreen && window == state.window &&
                (command == SW_MINIMIZE || command == SW_SHOWMINIMIZED || command == SW_SHOWMINNOACTIVE || command == SW_FORCEMINIMIZE))
                return TRUE;
            return realShowWindow(window, command);
        }

        // ---- Cursor confinement: the client area while the game is in front ----

        bool clipped = false;
        RECT clipRect{};

        void update_cursor_clip()
        {
            const bool want = confine && state.window && GetForegroundWindow() == state.window && !IsIconic(state.window) &&
                !changingMode;
            if (!want)
            {
                if (clipped)
                {
                    realClipCursor(nullptr);
                    clipped = false;
                }
                return;
            }
            RECT client{};
            GetClientRect(state.window, &client);
            POINT topLeft{ client.left, client.top }, bottomRight{ client.right, client.bottom };
            ClientToScreen(state.window, &topLeft);
            ClientToScreen(state.window, &bottomRight);
            const RECT rect{ topLeft.x, topLeft.y, bottomRight.x, bottomRight.y };
            RECT current{};
            GetClipCursor(&current);
            if (!clipped || !EqualRect(&rect, &clipRect) || !EqualRect(&rect, &current))
            {
                realClipCursor(&rect);
                clipRect = rect;
                clipped = true;
            }
        }

        BOOL WINAPI clip_cursor(const RECT* rect)
        {
            if (!state.window)
                return realClipCursor(rect);
            return TRUE;    // ours to manage
        }

        // ---- Anisotropic filtering for 3D geometry only ----

        struct Anisotropic
        {
            IDirect3DDevice8* device;
            bool changed[4] = {};

            explicit Anisotropic(IDirect3DDevice8* d) : device(d)
            {
                if (anisotropy <= 1)
                    return;
                DWORD shader = 0;
                device->GetVertexShader(&shader);
                const bool fvf = shader <= 0xFFFF;
                if (fvf && (shader & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW)
                    return;     // pre-transformed: 2D and post effects
                for (DWORD stage = 0; stage < 4; ++stage)
                {
                    IDirect3DBaseTexture8* texture = nullptr;
                    if (FAILED(device->GetTexture(stage, &texture)) || !texture)
                        continue;
                    texture->Release();
                    DWORD filter = 0;
                    device->GetTextureStageState(stage, D3DTSS_MINFILTER, &filter);
                    if (filter != D3DTEXF_LINEAR)
                        continue;
                    device->SetTextureStageState(stage, D3DTSS_MINFILTER, D3DTEXF_ANISOTROPIC);
                    device->SetTextureStageState(stage, D3DTSS_MAXANISOTROPY, anisotropy);
                    changed[stage] = true;
                }
            }

            ~Anisotropic()
            {
                for (DWORD stage = 0; stage < 4; ++stage)
                {
                    if (changed[stage])
                        device->SetTextureStageState(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
                }
            }
        };

        HRESULT STDMETHODCALLTYPE draw_primitive(IDirect3DDevice8* device, D3DPRIMITIVETYPE type, UINT start, UINT count)
        {
            Anisotropic filtering(device);
            return realDrawPrimitive(device, type, start, count);
        }

        HRESULT STDMETHODCALLTYPE draw_indexed_primitive(IDirect3DDevice8* device, D3DPRIMITIVETYPE type, UINT minIndex, UINT vertices, UINT start, UINT count)
        {
            Anisotropic filtering(device);
            return realDrawIndexedPrimitive(device, type, minIndex, vertices, start, count);
        }

        // ---- Gamma in a window ----
        //
        // Direct3D ignores gamma ramps unless the game owns the screen, so in a
        // window the game's ramp is applied to the finished frame: the frame is
        // copied to a texture and drawn back through a ps.1.4 shader that looks
        // each channel up in a 256x1 table made from the ramp.

        struct Gamma
        {
            D3DGAMMARAMP ramp = {};
            bool active = false;
            bool tableDirty = true;
            bool unsupported = false;
            IDirect3DTexture8* frame = nullptr;
            IDirect3DTexture8* table = nullptr;
            DWORD shader = 0;
            DWORD states = 0;
            UINT width = 0, height = 0;
        } gamma;

        void release_gamma(IDirect3DDevice8* device)
        {
            if (gamma.frame) { gamma.frame->Release(); gamma.frame = nullptr; }
            if (gamma.table) { gamma.table->Release(); gamma.table = nullptr; }
            if (gamma.shader && device) { device->DeletePixelShader(gamma.shader); gamma.shader = 0; }
            if (gamma.states && device) { device->DeleteStateBlock(gamma.states); gamma.states = 0; }
            gamma.width = gamma.height = 0;
            gamma.tableDirty = true;
        }

        void STDMETHODCALLTYPE set_gamma_ramp(IDirect3DDevice8* device, DWORD flags, const D3DGAMMARAMP* ramp)
        {
            if (ramp)
            {
                gamma.ramp = *ramp;
                gamma.active = false;
                for (int i = 0; i < 256 && !gamma.active; ++i)
                {
                    const int identity = i * 257;
                    gamma.active = std::abs(ramp->red[i] - identity) > 256 || std::abs(ramp->green[i] - identity) > 256 ||
                        std::abs(ramp->blue[i] - identity) > 256;
                }
                gamma.tableDirty = true;
            }
            realSetGammaRamp(device, flags, ramp);
        }

        bool prepare_gamma(IDirect3DDevice8* device, const D3DSURFACE_DESC& desc)
        {
            if (!gamma.shader)
            {
                D3DCAPS8 caps = {};
                if (FAILED(device->GetDeviceCaps(&caps)) || caps.PixelShaderVersion < D3DPS_VERSION(1, 4))
                    return false;
                // ps.1.4: texld r0, t0; mov r2, r0.g; mov r3, r0.b; phase;
                // texld r1, r0; texld r2, r2; texld r3, r3; mov r0.r, r1; mov r0.g, r2; mov r0.ba, r3
                static const DWORD code[] =
                {
                    0xFFFF0104,
                    0x00000042, 0x800F0000, 0xB0E40000,
                    0x00000001, 0x800F0002, 0x80550000,
                    0x00000001, 0x800F0003, 0x80AA0000,
                    0x0000FFFD,
                    0x00000042, 0x800F0001, 0x80E40000,
                    0x00000042, 0x800F0002, 0x80E40002,
                    0x00000042, 0x800F0003, 0x80E40003,
                    0x00000001, 0x80010000, 0x80E40001,
                    0x00000001, 0x80020000, 0x80E40002,
                    0x00000001, 0x800C0000, 0x80E40003,
                    0x0000FFFF,
                };
                if (FAILED(device->CreatePixelShader(code, &gamma.shader)))
                {
                    gamma.shader = 0;
                    return false;
                }
            }
            if (!gamma.states && FAILED(device->CreateStateBlock(D3DSBT_ALL, &gamma.states)))
            {
                gamma.states = 0;
                return false;
            }
            if (!gamma.frame || gamma.width != desc.Width || gamma.height != desc.Height)
            {
                if (gamma.frame) { gamma.frame->Release(); gamma.frame = nullptr; }
                if (FAILED(device->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET, desc.Format, D3DPOOL_DEFAULT, &gamma.frame)))
                    return false;
                gamma.width = desc.Width;
                gamma.height = desc.Height;
            }
            if (!gamma.table && FAILED(device->CreateTexture(256, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &gamma.table)))
            {
                gamma.table = nullptr;
                return false;
            }
            if (gamma.tableDirty)
            {
                D3DLOCKED_RECT locked = {};
                if (FAILED(gamma.table->LockRect(0, &locked, nullptr, 0)))
                    return false;
                auto texels = static_cast<DWORD*>(locked.pBits);
                for (int i = 0; i < 256; ++i)
                    texels[i] = 0xFF000000 | (DWORD(gamma.ramp.red[i] >> 8) << 16) | (DWORD(gamma.ramp.green[i] >> 8) << 8) | DWORD(gamma.ramp.blue[i] >> 8);
                gamma.table->UnlockRect(0);
                gamma.tableDirty = false;
            }
            return true;
        }

        void apply_gamma(IDirect3DDevice8* device)
        {
            if (!gamma.active || gamma.unsupported || state.mode == Mode::Fullscreen)
                return;
            IDirect3DSurface8* backBuffer = nullptr;
            if (FAILED(device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)))
                return;
            D3DSURFACE_DESC desc = {};
            backBuffer->GetDesc(&desc);
            IDirect3DSurface8* copy = nullptr;
            const bool ready = prepare_gamma(device, desc) && SUCCEEDED(gamma.frame->GetSurfaceLevel(0, &copy)) &&
                SUCCEEDED(device->CopyRects(backBuffer, nullptr, 0, copy, nullptr));
            if (copy)
                copy->Release();
            if (!ready)
            {
                backBuffer->Release();
                gamma.unsupported = true;
                release_gamma(device);
                logfile::line("Display: gamma in a window is unavailable on this device (no ps.1.4 or no frame copy)");
                return;
            }

            device->CaptureStateBlock(gamma.states);
            IDirect3DSurface8* target = nullptr;
            IDirect3DSurface8* depth = nullptr;
            device->GetRenderTarget(&target);
            device->GetDepthStencilSurface(&depth);
            device->SetRenderTarget(backBuffer, nullptr);

            D3DVIEWPORT8 viewport = { 0, 0, desc.Width, desc.Height, 0.0f, 1.0f };
            device->SetViewport(&viewport);
            device->SetRenderState(D3DRS_ZENABLE, FALSE);
            device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
            device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            device->SetRenderState(D3DRS_FOGENABLE, FALSE);
            device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
            device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
            for (DWORD stage = 0; stage < 4; ++stage)
            {
                device->SetTexture(stage, stage == 0 ? static_cast<IDirect3DBaseTexture8*>(gamma.frame) : gamma.table);
                device->SetTextureStageState(stage, D3DTSS_MINFILTER, D3DTEXF_POINT);
                device->SetTextureStageState(stage, D3DTSS_MAGFILTER, D3DTEXF_POINT);
                device->SetTextureStageState(stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
                device->SetTextureStageState(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
                device->SetTextureStageState(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
                device->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, 0);
                device->SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            }
            device->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_TEX1);
            device->SetPixelShader(gamma.shader);

            struct Vertex { float x, y, z, w, u, v; };
            const float w = float(desc.Width) - 0.5f, h = float(desc.Height) - 0.5f;
            const Vertex quad[4] =
            {
                { -0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
                { w,     -0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
                { -0.5f, h,     0.0f, 1.0f, 0.0f, 1.0f },
                { w,     h,     0.0f, 1.0f, 1.0f, 1.0f },
            };
            if (SUCCEEDED(device->BeginScene()))
            {
                device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
                realEndScene(device);
            }

            device->SetPixelShader(0);
            for (DWORD stage = 0; stage < 4; ++stage)
                device->SetTexture(stage, nullptr);
            device->SetRenderTarget(target, depth);
            if (target) target->Release();
            if (depth) depth->Release();
            device->ApplyStateBlock(gamma.states);
            backBuffer->Release();
        }

        // ---- Window procedure: Alt+Enter, no beep, keep our own size ----

        LRESULT CALLBACK wnd_proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
        {
            switch (message)
            {
                case WM_SYSKEYDOWN:
                    if (wParam == VK_RETURN && (HIWORD(lParam) & KF_ALTDOWN))
                    {
                        if (!(HIWORD(lParam) & KF_REPEAT) && nativeReset)
                            InterlockedExchange(&toggleRequested, 1);
                        return 0;
                    }
                    break;
                case WM_SYSCHAR:
                    if (wParam == VK_RETURN)
                        return 0;
                    break;
                case 0x02E0:    // WM_DPICHANGED
                    if (managingWindow)
                        return 0;
                    break;
                case WM_ACTIVATE:
                    if (changingMode)
                        return DefWindowProcW(window, message, wParam, lParam);
                    break;
                case WM_NCDESTROY:
                {
                    WNDPROC original = realWndProc;
                    SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(original));
                    state.window = nullptr;
                    managingWindow = false;
                    InterlockedExchange(&toggleRequested, 0);
                    return CallWindowProcW(original, window, message, wParam, lParam);
                }
            }
            return CallWindowProcW(realWndProc, window, message, wParam, lParam);
        }

        void prepare_parameters(IDirect3D8* d3d, UINT adapter, D3DDEVTYPE type, D3DPRESENT_PARAMETERS* pp)
        {
            if (!pp)
                return;
            if (state.mode != Mode::Fullscreen)
            {
                pp->Windowed = TRUE;
                pp->FullScreen_RefreshRateInHz = 0;
                pp->FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_DEFAULT;
                // Direct3D 8 has no presentation interval in a window; the
                // copy-with-vsync swap effect is its way to wait for the refresh
                if (vsync)
                    pp->SwapEffect = D3DSWAPEFFECT_COPY_VSYNC;
                else if (pp->SwapEffect == D3DSWAPEFFECT_FLIP || pp->SwapEffect == D3DSWAPEFFECT_COPY_VSYNC)
                    pp->SwapEffect = D3DSWAPEFFECT_DISCARD;
                D3DDISPLAYMODE desktop = {};
                if (d3d && SUCCEEDED(d3d->GetAdapterDisplayMode(adapter, &desktop)) &&
                    FAILED(d3d->CheckDeviceType(adapter, type, desktop.Format, pp->BackBufferFormat, TRUE)))
                    pp->BackBufferFormat = desktop.Format;
            }
            else
            {
                pp->Windowed = FALSE;
                pp->FullScreen_RefreshRateInHz = 0;
                if (vsync)
                    pp->FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_ONE;
                if (pp->SwapEffect == D3DSWAPEFFECT_COPY_VSYNC)
                    pp->SwapEffect = D3DSWAPEFFECT_DISCARD;
            }
            state.backBufferWidth = pp->BackBufferWidth;
            state.backBufferHeight = pp->BackBufferHeight;
        }

        void device_ready(IDirect3DDevice8* device)
        {
            D3DCAPS8 caps = {};
            if (SUCCEEDED(device->GetDeviceCaps(&caps)))
                maxAnisotropy = (caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC) ? int(std::max<DWORD>(1, caps.MaxAnisotropy)) : 0;
            anisotropy = maxAnisotropy < 0 ? requestedAnisotropy : std::min(requestedAnisotropy, maxAnisotropy);
            for (auto& handler : on_device_ready())
                handler(device);
        }

        HRESULT STDMETHODCALLTYPE reset(IDirect3DDevice8* device, D3DPRESENT_PARAMETERS* pp)
        {
            release_gamma(device);
            gamma.unsupported = false;
            IDirect3D8* d3d = nullptr;
            D3DDEVICE_CREATION_PARAMETERS creation = {};
            if (SUCCEEDED(device->GetDirect3D(&d3d)))
            {
                device->GetCreationParameters(&creation);
                prepare_parameters(d3d, creation.AdapterOrdinal, creation.DeviceType, pp);
                d3d->Release();
            }
            const HRESULT result = realReset(device, pp);
            if (SUCCEEDED(result))
            {
                apply_window();
                device_ready(device);
            }
            return result;
        }

        double monitor_refresh_rate(HWND window)
        {
            static HMONITOR previous = nullptr;
            static ULONGLONG lastQuery = 0;
            static double refresh = 60.0;
            const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY);
            const ULONGLONG now = GetTickCount64();
            if (monitor != previous || now - lastQuery >= 1000)
            {
                previous = monitor;
                lastQuery = now;
                MONITORINFOEXW info{};
                info.cbSize = sizeof(info);
                DEVMODEW mode{};
                mode.dmSize = sizeof(mode);
                refresh = GetMonitorInfoW(monitor, &info) && EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) &&
                    mode.dmDisplayFrequency > 1 ? static_cast<double>(mode.dmDisplayFrequency) : 60.0;
            }
            return refresh;
        }

        // A waitable timer for the bulk of the wait, then a short spin
        void limit_frame_rate(HWND window)
        {
            using Clock = std::chrono::steady_clock;
            static Clock::time_point next{};
            static double previousLimit = 0.0;
            const double requested = frameLimit.load(std::memory_order_relaxed);
            const double limit = requested < 0.0 ? monitor_refresh_rate(window) : requested;
            if (limit != previousLimit)
            {
                next = {};
                previousLimit = limit;
            }
            if (limit <= 0.0)
            {
                next = {};
                return;
            }
            const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / limit));
            const auto now = Clock::now();
            if (next == Clock::time_point{} || now - next > period * 4)
                next = now;
            else
            {
                static HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
                static HANDLE plainTimer = timer ? timer : CreateWaitableTimerW(nullptr, FALSE, nullptr);
                const auto remaining = next - now;
                if (plainTimer && remaining > std::chrono::milliseconds(2))
                {
                    LARGE_INTEGER due;
                    due.QuadPart = -LONGLONG(std::chrono::duration_cast<std::chrono::nanoseconds>(remaining - std::chrono::milliseconds(1)).count() / 100);
                    if (SetWaitableTimer(plainTimer, &due, 0, nullptr, nullptr, FALSE))
                        WaitForSingleObject(plainTimer, INFINITE);
                }
                while (Clock::now() < next)
                    YieldProcessor();
            }
            next += period;
        }

        void change_window_mode(IDirect3DDevice8* device)
        {
            if (!InterlockedExchange(&toggleRequested, 0) || !nativeReset || changingMode || !state.window ||
                GetForegroundWindow() != state.window || device->TestCooperativeLevel() != D3D_OK)
                return;
            const Mode previous = state.mode;
            const Mode next = previous == Mode::Fullscreen ? state.lastWindowMode : Mode::Fullscreen;
            RECT previousRect{};
            GetWindowRect(state.window, &previousRect);
            if (previous == Mode::Windowed)
            {
                windowRect = previousRect;
                haveWindowRect = true;
            }
            changingMode = true;
            state.mode = next;
            apply_window();
            if (SUCCEEDED(nativeReset(next)))
            {
                apply_window();
                if (previous != Mode::Fullscreen)
                    state.lastWindowMode = previous;
                logfile::line("Display: Alt+Enter, now %s", next == Mode::Fullscreen ? "full screen" : next == Mode::Windowed ? "a window" : "borderless");
            }
            else
            {
                logfile::line("Display: Alt+Enter mode change failed, going back");
                state.mode = previous;
                apply_window();
                nativeReset(previous);
            }
            changingMode = false;
        }

        HRESULT STDMETHODCALLTYPE present(IDirect3DDevice8* device, const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty)
        {
            change_window_mode(device);
            update_cursor_clip();
            if (!on_overlay().empty() && SUCCEEDED(device->BeginScene()))
            {
                for (auto& handler : on_overlay())
                    handler(device);
                realEndScene(device);
            }
            apply_gamma(device);
            for (auto& handler : on_present())
                handler();
            limit_frame_rate(window ? window : state.window);
            return realPresent(device, source, dest, window, dirty);
        }

        void patch_vtable(void** vtable, int index, void* mine, void** original)
        {
            *original = vtable[index];
            hook::write(&vtable[index], &mine, sizeof(mine));
        }

        void hook_device(IDirect3DDevice8* device)
        {
            auto vtable = *reinterpret_cast<void***>(device);
            if (vtable[14] == reinterpret_cast<void*>(&reset))
                return;
            patch_vtable(vtable, 14, reinterpret_cast<void*>(&reset), reinterpret_cast<void**>(&realReset));
            patch_vtable(vtable, 15, reinterpret_cast<void*>(&present), reinterpret_cast<void**>(&realPresent));
            realEndScene = reinterpret_cast<EndSceneFn>(vtable[35]);
            patch_vtable(vtable, 18, reinterpret_cast<void*>(&set_gamma_ramp), reinterpret_cast<void**>(&realSetGammaRamp));
            patch_vtable(vtable, 70, reinterpret_cast<void*>(&draw_primitive), reinterpret_cast<void**>(&realDrawPrimitive));
            patch_vtable(vtable, 71, reinterpret_cast<void*>(&draw_indexed_primitive), reinterpret_cast<void**>(&realDrawIndexedPrimitive));
        }

        HRESULT STDMETHODCALLTYPE create_device(IDirect3D8* d3d, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags,
            D3DPRESENT_PARAMETERS* pp, IDirect3DDevice8** out)
        {
            HWND target = (pp && pp->hDeviceWindow) ? pp->hDeviceWindow : window;
            if (target != state.window)
            {
                state.window = target;
                realWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(target, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&wnd_proc)));
            }
            prepare_parameters(d3d, adapter, type, pp);
            apply_window();
            const HRESULT result = realCreateDevice(d3d, adapter, type, window, flags, pp, out);
            if (SUCCEEDED(result) && out && *out)
            {
                state.device = *out;
                hook_device(*out);
                logfile::line("Display: device %ux%u, %s", state.backBufferWidth, state.backBufferHeight,
                    state.mode == Mode::Fullscreen ? "full screen" : state.mode == Mode::Windowed ? "window" : "borderless");
                device_ready(*out);
            }
            else
                logfile::line("Display: CreateDevice FAILED (0x%08lX)", static_cast<unsigned long>(result));
            return result;
        }

        IDirect3D8* WINAPI create8(UINT sdk)
        {
            IDirect3D8* d3d = realCreate8(sdk);
            if (d3d)
            {
                auto vtable = *reinterpret_cast<void***>(d3d);
                if (vtable[15] != reinterpret_cast<void*>(&create_device))
                    patch_vtable(vtable, 15, reinterpret_cast<void*>(&create_device), reinterpret_cast<void**>(&realCreateDevice));
            }
            return d3d;
        }

        // ---- Pause in the background ----
        //
        // The game's loop peeks for messages and runs a frame when there are
        // none. While another window is in front, wait for messages instead.

        decltype(&PeekMessageA) realPeekMessage = nullptr;

        BOOL WINAPI peek_game_message(LPMSG message, HWND filter, UINT first, UINT last, UINT flags)
        {
            static bool waiting = false;
            for (;;)
            {
                if (realPeekMessage(message, filter, first, last, flags))
                    return TRUE;
                if (!pauseInBackground || !state.window || !IsWindow(state.window) || GetForegroundWindow() == state.window)
                {
                    waiting = false;
                    return FALSE;
                }
                if (!waiting)
                {
                    waiting = true;
                    for (auto& handler : on_background_pause())
                        handler();
                }
                MsgWaitForMultipleObjectsEx(0, nullptr, 50, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            }
        }
        decltype(&PeekMessageA) peekReplacement = &peek_game_message;

        // A function sh3.exe does not import needs no hook: it never calls it
        // (MoveWindow, for one). Only a slot that exists and cannot be
        // patched counts as a failure.
        template<class T>
        bool replace_import(const char* name, T replacement, T& original)
        {
            void** slot = hook::iat_slot(nullptr, "user32.dll", name);
            if (!slot)
                return true;
            void* old = nullptr;
            if (!hook::patch_slot(slot, reinterpret_cast<void*>(replacement), &old))
                return false;
            original = reinterpret_cast<T>(old);
            return true;
        }
    }

    State& get()
    {
        return state;
    }

    std::vector<std::function<void(IDirect3DDevice8*)>>& on_device_ready()
    {
        static std::vector<std::function<void(IDirect3DDevice8*)>> handlers;
        return handlers;
    }

    std::vector<std::function<void()>>& on_present()
    {
        static std::vector<std::function<void()>> handlers;
        return handlers;
    }

    std::vector<std::function<void()>>& on_background_pause()
    {
        static std::vector<std::function<void()>> handlers;
        return handlers;
    }

    std::vector<std::function<void(IDirect3DDevice8*)>>& on_overlay()
    {
        static std::vector<std::function<void(IDirect3DDevice8*)>> handlers;
        return handlers;
    }

    void set_native_reset(std::function<HRESULT(Mode)> reset)
    {
        nativeReset = std::move(reset);
    }

    void set_frame_limit(double fps)
    {
        frameLimit.store(fps, std::memory_order_relaxed);
    }

    void set_anisotropy(int level)
    {
        requestedAnisotropy = level;
        anisotropy = maxAnisotropy < 0 ? level : std::min(level, maxAnisotropy);
    }

    void desktop_size(int& width, int& height)
    {
        width = GetSystemMetrics(SM_CXSCREEN);
        height = GetSystemMetrics(SM_CYSCREEN);
    }

    void install(Mode mode, bool confineCursor, bool pauseOnFocusLoss, bool vsyncOn)
    {
        vsync = vsyncOn;
        state.mode = mode;
        state.lastWindowMode = mode == Mode::Fullscreen ? Mode::Windowed : mode;
        confine = confineCursor;
        pauseInBackground = pauseOnFocusLoss;

        // DPI aware, so sizes are real pixels (does nothing where unsupported)
        using SetContext = BOOL(WINAPI*)(HANDLE);
        if (auto set = reinterpret_cast<SetContext>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext")))
            set(reinterpret_cast<HANDLE>(-4));     // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        // 1 ms timer resolution for the limiter; winmm is already loaded by the game
        using Period = UINT(WINAPI*)(UINT);
        if (HMODULE winmm = GetModuleHandleW(L"winmm.dll"))
            if (auto begin = reinterpret_cast<Period>(GetProcAddress(winmm, "timeBeginPeriod")))
                begin(1);

        void* old = nullptr;
        const bool d3d = hook::patch_slot(hook::iat_slot(nullptr, "d3d8.dll", "Direct3DCreate8"), reinterpret_cast<void*>(&create8), &old);
        realCreate8 = reinterpret_cast<Create8Fn>(old);

        const bool window =
            replace_import("SetWindowLongA", &set_window_long, realSetWindowLongA) &
            replace_import("SetWindowPos", &set_window_pos, realSetWindowPos) &
            replace_import("MoveWindow", &move_window, realMoveWindow) &
            replace_import("ChangeDisplaySettingsA", &change_display_settings, realChangeDisplaySettingsA) &
            replace_import("ClipCursor", &clip_cursor, realClipCursor) &
            replace_import("ShowWindow", &show_window, realShowWindow);

        // The game's loop reads PeekMessageA's import into a register first
        bool pump = false;
        const auto text = pattern::section(nullptr, ".text");
        if (uint8_t* load = pattern::find_unique(text, pattern::parse("8B 35 ? ? ? ? 8B 1D ? ? ? ? C6 05 ? ? ? ? 00 6A 01 33 FF 57 57 57 8D 45 E4 50 FF D6")))
        {
            uint32_t slot = 0;
            std::memcpy(&slot, load + 2, sizeof(slot));
            realPeekMessage = *reinterpret_cast<decltype(&PeekMessageA)*>(static_cast<uintptr_t>(slot));
            auto replacement = &peekReplacement;
            pump = hook::write(load + 2, &replacement, sizeof(replacement));
        }

        logfile::line("Display: %s, vsync %s, Direct3D hook %s, window calls %s, background pause %s (%s), cursor confinement %s",
            mode == Mode::Fullscreen ? "full screen" : mode == Mode::Windowed ? "window" : "borderless", vsync ? "on" : "off",
            d3d ? "on" : "NOT SET", window ? "on" : "NOT ALL SET", pump ? "on" : "NOT SET",
            pauseOnFocusLoss ? "pause" : "keep running", confineCursor ? "on" : "off");
    }
}
