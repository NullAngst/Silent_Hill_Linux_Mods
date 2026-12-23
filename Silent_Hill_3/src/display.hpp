// The game's window and Direct3D 8 device: full screen, borderless or a
// window, Alt+Enter, gamma in a window, anisotropic filtering, the frame
// limiter, cursor confinement and pausing in the background. Other parts of
// the patch hang their per-frame work on the events here.
//
// Ported from ThirteenAG's Shared/SilentHill/Display.hpp (WidescreenFixesPack,
// GPL-3.0), which the SH3 and SH4 fixes share.
#pragma once

#include <windows.h>
#include <d3d8.h>

#include <functional>
#include <vector>

namespace sh3::display
{
    enum class Mode : int
    {
        Fullscreen = 0,
        Windowed = 1,
        Borderless = 2,
    };

    struct State
    {
        Mode mode = Mode::Borderless;
        Mode lastWindowMode = Mode::Windowed;
        HWND window = nullptr;
        IDirect3DDevice8* device = nullptr;
        UINT backBufferWidth = 0;
        UINT backBufferHeight = 0;
    };

    State& get();

    // Events. Device ready: created or reset.
    std::vector<std::function<void(IDirect3DDevice8*)>>& on_device_ready();
    std::vector<std::function<void()>>& on_present();

    // Called once when the game starts waiting in the background
    std::vector<std::function<void()>>& on_background_pause();

    // Drawn over the finished frame, inside a scene, before the gamma pass
    std::vector<std::function<void(IDirect3DDevice8*)>>& on_overlay();

    // Hooks Direct3DCreate8 and the window calls in sh3.exe's imports. Call
    // before the game creates its window.
    void install(Mode mode, bool confineCursor, bool pauseOnFocusLoss, bool vsync);

    // For Alt+Enter: the game's own reset routine, run with the new mode
    void set_native_reset(std::function<HRESULT(Mode)> reset);

    // Frames per second for the limiter at Present: 0 off, -1 the monitor's rate
    void set_frame_limit(double fps);

    // Anisotropic filtering of 3D geometry, 0 or 1 = off
    void set_anisotropy(int level);

    // The desktop's size, for "use the desktop resolution"
    void desktop_size(int& width, int& height);
}
