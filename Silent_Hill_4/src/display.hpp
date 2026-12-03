// The Direct3D 8 device, for drawing over the finished frame and reading it
// back. GOG's d3d8.dll (Direct3D 8 on 9) stays in charge of the display; this
// only takes Present and Reset from the device it makes, the same way
// sh3_linux does.
#pragma once

#include <windows.h>
#include <d3d8.h>

#include <vector>

namespace sh4::display
{
    struct State
    {
        IDirect3DDevice8* device = nullptr;
        HWND window = nullptr;
        UINT width = 0, height = 0;     // back buffer
    };

    const State& get();

    // Called after the device is made, and after each Reset
    std::vector<void (*)(IDirect3DDevice8*)>& on_device_ready();
    // Called at Present, inside a scene of our own, over the finished frame
    std::vector<void (*)(IDirect3DDevice8*)>& on_overlay();
    // Called at Present, after the overlay, before the frame is shown
    std::vector<void (*)()>& on_present();

    // Takes Direct3DCreate8 from the exe's imports. Logs whether it could.
    void install();
}
