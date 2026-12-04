// The Direct3D 8 device, for drawing over the finished frame and reading it
// back. SH2EE's d3d8.dll (d3d8to9) makes the device before this plugin could
// see Direct3DCreate8 being called, so the device is taken from the game's
// own pointer to it the first time a game frame runs, and its Present and
// Reset are hooked then.
#pragma once

#include <windows.h>
#include <d3d8.h>

#include <vector>

namespace sh2::display
{
    struct State
    {
        IDirect3DDevice8* device = nullptr;
        HWND window = nullptr;
        UINT width = 0, height = 0;     // back buffer
    };

    const State& get();

    // Called once the device is found, and after each Reset
    std::vector<void (*)(IDirect3DDevice8*)>& on_device_ready();
    // Called at Present, inside a scene of our own, over the finished frame
    std::vector<void (*)(IDirect3DDevice8*)>& on_overlay();
    // Called at Present, after the overlay, before the frame is shown
    std::vector<void (*)()>& on_present();

    // Call every game frame: hooks the device the first time it is there
    void poll();
}
