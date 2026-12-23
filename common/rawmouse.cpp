#include "rawmouse.hpp"

#include <atomic>
#include <vector>

namespace rawmouse
{
    namespace
    {
        constexpr wchar_t ReaderClass[] = L"Silent_Hill_Linux_Mods.RawMouse";
        constexpr DWORD RecheckMs = 250;

        std::atomic<long> moveX{ 0 }, moveY{ 0 };
        std::atomic<bool> collecting{ false };
        std::atomic<HWND> gameWindow{ nullptr };

        HWND reader = nullptr;
        Mode current = Mode::Off;
        DWORD nextCheck = 0;

        // Windows we subclassed to watch their WM_INPUT. Filled from the game
        // thread, read from whichever thread owns the window, so each slot is
        // written proc first, window second.
        struct Watched
        {
            std::atomic<WNDPROC> proc{ nullptr };
            std::atomic<HWND> window{ nullptr };
            std::atomic<bool> unicode{ true };
        };
        Watched watched[8];

        void collect(HRAWINPUT handle)
        {
            if (!collecting.load())
                return;
            const HWND game = gameWindow.load();
            if (!game || GetForegroundWindow() != game)
                return;
            RAWINPUT data{};
            UINT size = sizeof(data);
            if (GetRawInputData(handle, RID_INPUT, &data, &size, sizeof(RAWINPUTHEADER)) == UINT(-1))
                return;
            if (data.header.dwType != RIM_TYPEMOUSE)
                return;
            if (data.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)
                return;   // tablets and remote desktop; not relative movement
            moveX += data.data.mouse.lLastX;
            moveY += data.data.mouse.lLastY;
        }

        LRESULT CALLBACK ReaderProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
        {
            if (message == WM_INPUT)
                collect(reinterpret_cast<HRAWINPUT>(lParam));
            return DefWindowProcW(window, message, wParam, lParam);
        }

        LRESULT CALLBACK WatchProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
        {
            WNDPROC original = nullptr;
            bool unicode = true;
            for (auto& slot : watched)
            {
                if (slot.window.load() == window)
                {
                    original = slot.proc.load();
                    unicode = slot.unicode.load();
                    if (message == WM_NCDESTROY)
                    {
                        // The window's last message: free the slot. The window
                        // goes last, since watch() takes a slot once it is null
                        slot.proc = nullptr;
                        slot.window = nullptr;
                    }
                    break;
                }
            }
            if (message == WM_INPUT)
                collect(reinterpret_cast<HRAWINPUT>(lParam));   // reading does not consume it
            if (!original)
                return unicode ? DefWindowProcW(window, message, wParam, lParam) : DefWindowProcA(window, message, wParam, lParam);
            return unicode ? CallWindowProcW(original, window, message, wParam, lParam)
                           : CallWindowProcA(original, window, message, wParam, lParam);
        }

        bool is_watched(HWND window)
        {
            for (auto& slot : watched)
            {
                if (slot.window.load() == window)
                    return true;
            }
            return false;
        }

        bool watch(HWND window)
        {
            if (is_watched(window))
                return true;
            for (auto& slot : watched)
            {
                if (slot.window.load())
                    continue;
                const bool unicode = IsWindowUnicode(window) != FALSE;
                const LONG_PTR previous = unicode
                    ? GetWindowLongPtrW(window, GWLP_WNDPROC)
                    : GetWindowLongPtrA(window, GWLP_WNDPROC);
                if (!previous)
                    return false;
                slot.unicode = unicode;
                slot.proc = reinterpret_cast<WNDPROC>(previous);
                slot.window = window;
                const LONG_PTR set = unicode
                    ? SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WatchProc))
                    : SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WatchProc));
                if (!set)
                {
                    slot.window = nullptr;
                    slot.proc = nullptr;
                    return false;
                }
                return true;
            }
            return false;   // out of slots; the window keeps working, we just do not see it
        }

        HWND create_reader()
        {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = ReaderProc;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.lpszClassName = ReaderClass;
            if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
                return nullptr;
            return CreateWindowExW(0, ReaderClass, ReaderClass, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
        }

        // The current mouse registration of this process, if any.
        bool registered_mouse(RAWINPUTDEVICE& out, bool& error)
        {
            error = false;
            UINT count = 0;
            if (GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE)) == UINT(-1) &&
                GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            {
                error = true;
                return false;
            }
            if (!count)
                return false;
            std::vector<RAWINPUTDEVICE> devices(count);
            const UINT written = GetRegisteredRawInputDevices(devices.data(), &count, sizeof(RAWINPUTDEVICE));
            if (written == UINT(-1))
            {
                error = true;
                return false;
            }
            for (UINT i = 0; i < written; ++i)
            {
                if (devices[i].usUsagePage == 0x01 && devices[i].usUsage == 0x02)
                {
                    out = devices[i];
                    return true;
                }
            }
            return false;
        }

        void release_own()
        {
            RAWINPUTDEVICE mouse{};
            bool error = false;
            if (reader && registered_mouse(mouse, error) && mouse.hwndTarget == reader)
            {
                RAWINPUTDEVICE remove{ 0x01, 0x02, RIDEV_REMOVE, nullptr };
                RegisterRawInputDevices(&remove, 1, sizeof(remove));
            }
        }

        void check_registration()
        {
            RAWINPUTDEVICE mouse{};
            bool error = false;
            const bool any = registered_mouse(mouse, error);
            if (error)
            {
                current = Mode::Unavailable;
                return;
            }
            if (!any)
            {
                if (!reader)
                    reader = create_reader();
                RAWINPUTDEVICE own{ 0x01, 0x02, 0, reader };
                current = (reader && RegisterRawInputDevices(&own, 1, sizeof(own))) ? Mode::Own : Mode::Unavailable;
                return;
            }
            if (reader && mouse.hwndTarget == reader)
            {
                current = Mode::Own;
                return;
            }
            DWORD pid = 0;
            if (mouse.hwndTarget && GetWindowThreadProcessId(mouse.hwndTarget, &pid) && pid == GetCurrentProcessId())
            {
                current = watch(mouse.hwndTarget) ? Mode::Observe : Mode::Unavailable;
                return;
            }
            current = Mode::Unavailable;
        }
    }

    void update(HWND game, bool enabled)
    {
        gameWindow = game;
        if (!enabled || !game)
        {
            if (collecting.exchange(false))
            {
                moveX = 0;
                moveY = 0;
                release_own();
            }
            current = Mode::Off;
            nextCheck = 0;
            return;
        }
        if (!collecting.exchange(true))
        {
            moveX = 0;
            moveY = 0;
        }
        const DWORD now = GetTickCount();
        if (nextCheck && static_cast<LONG>(now - nextCheck) < 0)
            return;
        nextCheck = now + RecheckMs;
        check_registration();
    }

    void take(int& x, int& y)
    {
        x = static_cast<int>(moveX.exchange(0));
        y = static_cast<int>(moveY.exchange(0));
        if (current == Mode::Off || current == Mode::Unavailable)
            x = y = 0;
    }

    Mode mode()
    {
        return current;
    }

    const char* mode_name(Mode m)
    {
        switch (m)
        {
        case Mode::Off: return "off";
        case Mode::Own: return "own window";
        case Mode::Observe: return "watching the game's DirectInput window";
        case Mode::Unavailable: return "unavailable";
        }
        return "?";
    }
}
