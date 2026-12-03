#include "display.hpp"

#include "hook.hpp"
#include "log.hpp"

namespace sh4::display
{
    namespace
    {
        using Create8Fn = IDirect3D8*(WINAPI*)(UINT);
        using CreateDeviceFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3D8*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice8**);
        using ResetFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*, D3DPRESENT_PARAMETERS*);
        using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*, const RECT*, const RECT*, HWND, const RGNDATA*);
        using EndSceneFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice8*);

        State state;
        Create8Fn realCreate8 = nullptr;
        CreateDeviceFn realCreateDevice = nullptr;
        ResetFn realReset = nullptr;
        PresentFn realPresent = nullptr;
        EndSceneFn realEndScene = nullptr;

        void patch_vtable(void** vtable, int index, void* mine, void** original)
        {
            *original = vtable[index];
            hook::write(&vtable[index], &mine, sizeof(mine));
        }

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
        }

        void device_ready(IDirect3DDevice8* device)
        {
            read_size(device);
            for (auto handler : on_device_ready())
                handler(device);
        }

        HRESULT STDMETHODCALLTYPE reset(IDirect3DDevice8* device, D3DPRESENT_PARAMETERS* pp)
        {
            const HRESULT result = realReset(device, pp);
            if (SUCCEEDED(result))
                device_ready(device);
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

        void hook_device(IDirect3DDevice8* device)
        {
            auto vtable = *reinterpret_cast<void***>(device);
            if (vtable[15] == reinterpret_cast<void*>(&present))
                return;
            patch_vtable(vtable, 14, reinterpret_cast<void*>(&reset), reinterpret_cast<void**>(&realReset));
            patch_vtable(vtable, 15, reinterpret_cast<void*>(&present), reinterpret_cast<void**>(&realPresent));
            realEndScene = reinterpret_cast<EndSceneFn>(vtable[35]);
        }

        HRESULT STDMETHODCALLTYPE create_device(IDirect3D8* d3d, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags,
            D3DPRESENT_PARAMETERS* pp, IDirect3DDevice8** out)
        {
            const HRESULT result = realCreateDevice(d3d, adapter, type, window, flags, pp, out);
            if (SUCCEEDED(result) && out && *out)
            {
                state.device = *out;
                state.window = (pp && pp->hDeviceWindow) ? pp->hDeviceWindow : window;
                hook_device(*out);
                device_ready(*out);
                logfile::line("Display: device %ux%u, drawing over it for photo mode", state.width, state.height);
            }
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

    void install()
    {
        void* old = nullptr;
        if (hook::patch_slot(hook::iat_slot(nullptr, "d3d8.dll", "Direct3DCreate8"), reinterpret_cast<void*>(&create8), &old))
            realCreate8 = reinterpret_cast<Create8Fn>(old);
        else
            logfile::line("Display: Direct3DCreate8 NOT HOOKED; no photo mode panel or photos");
    }
}
