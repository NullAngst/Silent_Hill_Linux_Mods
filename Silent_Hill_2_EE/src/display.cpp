#include "display.hpp"

#include "addresses.hpp"
#include "hook.hpp"
#include "log.hpp"
#include "pattern.hpp"

namespace sh2::display
{
    namespace
    {
        using ResetFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*, D3DPRESENT_PARAMETERS*);
        using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*, const RECT*, const RECT*, HWND, const RGNDATA*);
        using EndSceneFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*);

        State state;
        ResetFn realReset = nullptr;
        PresentFn realPresent = nullptr;
        EndSceneFn realEndScene = nullptr;
        bool hooked = false;
        bool failed = false;

        void read_size(IDirect3DDevice8* device)
        {
            IDirect3DSurface8* back = nullptr;
            if (SUCCEEDED(device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &back)) && back)
            {
                D3DSURFACE_DESC desc{};
                if (SUCCEEDED(back->GetDesc(&desc)))
                    state.width = desc.Width, state.height = desc.Height;
                back->Release();
            }
            D3DDEVICE_CREATION_PARAMETERS created{};
            if (SUCCEEDED(device->GetCreationParameters(&created)) && created.hFocusWindow)
                state.window = created.hFocusWindow;
        }

        void device_ready(IDirect3DDevice8* device)
        {
            read_size(device);
            for (auto handler : on_device_ready())
                handler(device);
            logfile::debug_line("Display: back buffer %ux%u", state.width, state.height);
        }

        HRESULT STDMETHODCALLTYPE reset(IDirect3DDevice8* device, D3DPRESENT_PARAMETERS* pp)
        {
            const HRESULT result = realReset(device, pp);
            if (SUCCEEDED(result))
                device_ready(device);
            else
                logfile::debug_line("Display: Reset failed (0x%08lX)", static_cast<unsigned long>(result));
            return result;
        }

        HRESULT STDMETHODCALLTYPE present(IDirect3DDevice8* device, const RECT* source, const RECT* dest, HWND window, const RGNDATA* dirty)
        {
            state.device = device;
            if (!on_overlay().empty() && SUCCEEDED(device->BeginScene()))
            {
                for (auto handler : on_overlay())
                    handler(device);
                realEndScene(device);
            }
            for (auto handler : on_present())
                handler();
            return realPresent(device, source, dest, window, dirty);
        }

        void patch(void** vtable, int index, void* mine, void** original)
        {
            *original = vtable[index];
            hook::write(&vtable[index], &mine, sizeof(mine));
        }
    }

    const State& get() { return state; }

    std::vector<void (*)(IDirect3DDevice8*)>& on_device_ready()
    {
        static std::vector<void (*)(IDirect3DDevice8*)> handlers;
        return handlers;
    }

    std::vector<void (*)(IDirect3DDevice8*)>& on_overlay()
    {
        static std::vector<void (*)(IDirect3DDevice8*)> handlers;
        return handlers;
    }

    std::vector<void (*)()>& on_present()
    {
        static std::vector<void (*)()> handlers;
        return handlers;
    }

    void poll()
    {
        if (hooked || failed)
            return;
        if (on_overlay().empty() && on_present().empty())
            return;
        if (!sh2::has(Id::Device))
        {
            failed = true;
            logfile::line("Display: the device pointer was not found, so no minimap or photo mode");
            return;
        }
        auto device = *sh2::ptr<IDirect3DDevice8*>(Id::Device);
        if (!device || !pattern::readable(device, sizeof(void*)))
            return;     // not made yet
        void** vtable = *reinterpret_cast<void***>(device);
        if (!pattern::readable(vtable, 36 * sizeof(void*)))
        {
            failed = true;
            logfile::line("Display: the device does not look like one, so no minimap or photo mode");
            return;
        }
        state.device = device;
        realEndScene = reinterpret_cast<EndSceneFn>(vtable[35]);
        patch(vtable, 14, reinterpret_cast<void*>(&reset), reinterpret_cast<void**>(&realReset));
        patch(vtable, 15, reinterpret_cast<void*>(&present), reinterpret_cast<void**>(&realPresent));
        hooked = true;
        device_ready(device);
        logfile::line("Display: device %ux%u found, drawing over it", state.width, state.height);
    }
}
