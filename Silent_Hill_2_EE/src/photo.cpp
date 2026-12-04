// Photo mode. See photo.hpp.
//
// Each frame, at Present: a photo asked for last frame is saved (that frame
// was drawn without the panel), then input moves the camera and works the
// panel. In the next game frame, where the shoulder camera would write its
// view, the photo camera's matrix and zoom are put in place.
//
// The panel and the font are drawn by us over the finished frame. The font
// atlas is sh3_linux's (Silent_Hill_3/art/make_photo_font.py, DejaVu Sans
// Mono), built into the plugin. Most of this file is sh4_linux's photo.cpp;
// what differs is how it reaches the game:
//
//   - The view: the camera matrix goes where the shoulder camera writes its
//     own (ViewMatrix), from the same frame hook, and the zoom is the game's
//     FOV value with its projection rebuilt (ProjectionUpdate).
//   - Stopping time: the game's frame time step is set to zero after the game
//     sets it each frame (FrameTimeSet), the same thing the game's own
//     0x4478A0 does. The game keeps running and drawing, but nothing moves.

#include "photo.hpp"

#include <windows.h>
#include <d3d8.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "addresses.hpp"
#include "automap.hpp"
#include "display.hpp"
#include "freecam.hpp"
#include "gameinput.hpp"
#include "hook.hpp"
#include "log.hpp"
#include "ots.hpp"
#include "pad.hpp"
#include "pattern.hpp"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "stb_image_write.h"
#pragma GCC diagnostic pop

// 512 x 512 alpha bytes: the panel's font, built into the plugin
asm(".section .rdata,\"dr\"\n"
    ".balign 4\n"
    ".globl _sh2PhotoFont\n"
    "_sh2PhotoFont:\n"
    ".incbin \"" PHOTO_FONT_FILE "\"\n"
    ".globl _sh2PhotoFontEnd\n"
    "_sh2PhotoFontEnd:\n"
    ".text\n");
extern "C" const uint8_t sh2PhotoFont[];
extern "C" const uint8_t sh2PhotoFontEnd[];

namespace sh2
{
    namespace
    {
        using ots::FreeCam;
        using ots::FreeInput;
        using ots::FreeLimits;
        using ots::Vec3;

        constexpr int AtlasSize = 512;
        constexpr float CellW = 32.0f, CellH = 48.0f, Advance = 21.67f;   // font cell and pen advance, atlas pixels
        constexpr float Pi = 3.14159265f;
        constexpr float ProjectionHalfHeight = 224.0f;  // used only if the value beside the FOV looks wrong
        constexpr float MouseRadiansPerCount = 0.0024f;
        constexpr float StickRadiansPerSecond = 2.0f;
        constexpr float RollRadiansPerSecond = 0.6f;
        constexpr float Deadzone = 0.2f;

        ots::Settings settings;
        namespace input = gameinput;

        // ---- State ----

        enum Row { RowSpeed, RowFov, RowRoll, RowWalls, RowTime, RowGrid, RowReset, RowPhoto, RowExit, RowCount };

        bool active = false;
        bool panelShown = true;
        bool passThrough = false;       // false: walls stop the camera
        bool frozen = false;
        bool grid = false;
        bool releaseWait = false;       // after leaving: the game sees nothing until every key and button is up
        int captureStage = 0;           // 1: this frame is drawn clean for a photo; 2: and the next, read from the screen
        int selected = RowPhoto;
        float speed = 2.0f;             // metres per second
        float fov = 53.13f;             // vertical degrees
        float entryFovValue = 0.0f;     // the game's FOV value when photo mode opened
        Vec3 anchor;                    // James when photo mode opened: the range is counted from here
        Vec3 startEye;
        float startYaw = 0.0f, startPitch = 0.0f;
        FreeCam camera;
        LARGE_INTEGER lastTime{};

        std::string message;
        double messageUntil = 0.0;

        std::atomic<int> saving{ 0 };   // 0 idle, 1 writing, 2 saved, 3 failed
        std::string savingName;

        // ---- Time and messages ----

        double now()
        {
            static LARGE_INTEGER frequency{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            return double(t.QuadPart) / double(frequency.QuadPart);
        }

        void say(const std::string& text)
        {
            message = text;
            messageUntil = now() + 4.0;
        }

        // ---- Input ----

        bool keyWas[256] = {};
        WORD padWas = 0;
        bool leftWas = false;

        bool in_front()
        {
            HWND front = GetForegroundWindow();
            DWORD pid = 0;
            if (front)
                GetWindowThreadProcessId(front, &pid);
            return pid == GetCurrentProcessId();
        }

        bool down(int vk)
        {
            return vk > 0 && vk < 256 && (GetAsyncKeyState(vk) & 0x8000) != 0;
        }

        // Edges, read once per frame for every key we use
        struct Keys
        {
            bool now[256] = {};
            bool hit(int vk) const { return vk > 0 && vk < 256 && now[vk] && !keyWas[vk]; }
        };

        void read_keys(Keys& k)
        {
            for (int vk = 1; vk < 256; ++vk)
                k.now[vk] = false;
            const int used[] = { VK_ESCAPE, VK_RETURN, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_BACK, 'H', 'V', 'T', 'G', 'R', 'P',
                'W', 'A', 'S', 'D', 'Q', 'E', 'Z', 'C', 'X', VK_SHIFT, VK_CONTROL, VK_LBUTTON, VK_RBUTTON, settings.photoKey };
            for (int vk : used)
            {
                if (vk > 0 && vk < 256)
                    k.now[vk] = down(vk);
            }
        }

        void remember_keys(const Keys& k)
        {
            std::memcpy(keyWas, k.now, sizeof(keyWas));
        }

        bool anything_held()
        {
            for (int vk = 1; vk < 256; ++vk)
            {
                if (down(vk))
                    return true;
            }
            const pad::Gamepad p = pad::read(0.3f);
            return p.buttons != 0 || p.lt > 0.3f || p.rt > 0.3f || std::hypot(p.lx, p.ly) > 0.3f || std::hypot(p.rx, p.ry) > 0.3f;
        }

        // Held arrows and D-pad: once, then repeating
        struct Repeat
        {
            double next = 0.0;
            bool was = false;
            bool fire(bool isDown)
            {
                const double t = now();
                bool out = false;
                if (isDown && !was)
                {
                    out = true;
                    next = t + 0.35;
                }
                else if (isDown && t >= next)
                {
                    out = true;
                    next = t + 0.06;
                }
                was = isDown;
                return out;
            }
        };
        Repeat repeatUp, repeatDown, repeatLeft, repeatRight, repeatMouse;

        // ---- Layout: back buffer pixels ----

        struct Box
        {
            float x = 0, y = 0, w = 0, h = 0;
            bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
        };

        struct Layout
        {
            float unit = 1.0f, text = 30.0f;
            Box panel, title;
            Box rows[RowCount];
            Box less[RowCount], more[RowCount];     // the arrows of value rows
            Box hints, status;
        };

        bool has_value(int row)
        {
            return row == RowSpeed || row == RowFov || row == RowRoll || row == RowWalls ||
                row == RowTime || row == RowGrid;
        }

        bool adjustable(int row)
        {
            return row == RowSpeed || row == RowFov || row == RowRoll;
        }

        Layout layout(float width, float height)
        {
            Layout l;
            l.unit = std::max(0.5f, height / 1080.0f);
            const float u = l.unit;
            l.text = 28.0f * u;
            const float rowH = 42.0f * u;
            const float x = 36.0f * u, y = 36.0f * u, w = std::min(560.0f * u, width - 72.0f * u);
            l.title = { x, y, w, 56.0f * u };
            float cy = y + 64.0f * u;
            for (int r = 0; r < RowCount; ++r)
            {
                l.rows[r] = { x, cy, w, rowH };
                l.less[r] = { x + w * 0.52f, cy, 44.0f * u, rowH };
                l.more[r] = { x + w - 52.0f * u, cy, 44.0f * u, rowH };
                cy += rowH + (r == RowGrid ? 14.0f * u : 2.0f * u);
            }
            l.hints = { x, cy + 10.0f * u, w, 4 * 32.0f * u };
            l.status = { x, l.hints.y + l.hints.h + 4.0f * u, w, 36.0f * u };
            l.panel = { x - 12.0f * u, y - 8.0f * u, w + 24.0f * u, l.status.y + l.status.h - y + 12.0f * u };
            return l;
        }

        std::string label(int row)
        {
            switch (row)
            {
                case RowSpeed: return "Camera speed";
                case RowFov: return "Field of view";
                case RowRoll: return "Roll";
                case RowWalls: return "Walls";
                case RowTime: return "Time";
                case RowGrid: return "Grid";
                case RowReset: return "Reset camera";
                case RowPhoto: return "Take photo";
                default: return "Exit photo mode";
            }
        }

        std::string value(int row)
        {
            char text[32] = {};
            switch (row)
            {
                case RowSpeed: std::snprintf(text, sizeof(text), "%.1f m/s", speed); break;
                case RowFov: std::snprintf(text, sizeof(text), "%d deg", int(std::lround(fov))); break;
                case RowRoll: std::snprintf(text, sizeof(text), "%d deg", int(std::lround(camera.roll() * 180.0f / Pi))); break;
                case RowWalls: return passThrough ? "Pass through" : "Solid";
                case RowTime: return frozen ? "Stopped" : "Running";
                case RowGrid: return grid ? "Thirds" : "Off";
                default: break;
            }
            return text;
        }

        // ---- Actions ----

        void set_fov(float degrees)
        {
            fov = std::clamp(degrees, 10.0f, 110.0f);
        }

        // The game's FOV value is a projection distance; the screen's half
        // height sits two floats after it, so vertical FOV = 2 atan(half / value)
        float half_height()
        {
            const float h = sh2::ptr<float>(Id::CameraFov)[2];
            return (h > 1.0f && h < 100000.0f) ? h : ProjectionHalfHeight;
        }

        float fov_value(float degrees)
        {
            return half_height() / std::tan(degrees * Pi / 360.0f);
        }

        float vertical_degrees(float value)
        {
            return value > 1.0f ? 2.0f * std::atan(half_height() / value) * 180.0f / Pi : 53.13f;
        }

        void set_fov_value(float value)
        {
            float* fov = sh2::ptr<float>(Id::CameraFov);
            if (*fov == value)
                return;
            *fov = value;
            if (sh2::has(Id::ProjectionUpdate))
                reinterpret_cast<void(__cdecl*)()>(sh2::get(Id::ProjectionUpdate))();
        }

        // The frame's time step is zeroed while time is stopped
        bool timeHook = false;

        void toggle_time()
        {
            if (timeHook)
                frozen = !frozen;
            else
                say("Time cannot be stopped: the frame hook is not in");
        }

        void reset_camera()
        {
            camera.start(startEye, startYaw, startPitch);
            set_fov(vertical_degrees(entryFovValue));
            say("Camera reset");
        }

        void take_photo()
        {
            if (saving == 1)
            {
                say("Still saving the last photo");
                return;
            }
            captureStage = 1;
        }

        void close();

        void activate(int row)
        {
            switch (row)
            {
                case RowWalls: passThrough = !passThrough; break;
                case RowTime: toggle_time(); break;
                case RowGrid: grid = !grid; break;
                case RowReset: reset_camera(); break;
                case RowPhoto: take_photo(); break;
                case RowExit: close(); break;
                default: break;
            }
        }

        void adjust(int row, int step)
        {
            switch (row)
            {
                case RowSpeed: speed = std::clamp(step > 0 ? speed * 1.25f : speed / 1.25f, 0.1f, 20.0f); break;
                case RowFov: set_fov(fov + float(step)); break;
                case RowRoll: camera.set_roll(std::clamp(camera.roll() + float(step) * Pi / 180.0f, -0.785f, 0.785f)); break;
                default: activate(row); break;     // left and right flip the on/off rows too
            }
        }

        // ---- Opening and closing ----

        void camera_frame();

        bool can_open()
        {
            return ots::player_has_control();
        }

        // While open, photo mode stays as long as the game is in free play
        bool can_stay()
        {
            return ots::in_free_play();
        }

        void open()
        {
            const float* m = sh2::ptr<float>(Id::ViewMatrix);
            const float* p = sh2::ptr<float>(Id::JamesPosX);
            entryFovValue = *sh2::ptr<float>(Id::CameraFov);
            set_fov(vertical_degrees(entryFovValue));
            startEye = { m[12], m[13], m[14] };
            startYaw = std::atan2(m[8], m[10]);
            startPitch = std::asin(std::clamp(-m[9], -1.0f, 1.0f));
            camera.start(startEye, startYaw, startPitch);
            anchor = { p[0], p[1], p[2] };
            input::take_mouse();
            input::take_wheel();
            input::block_game(true);
            frozen = timeHook && settings.photoStopTime;
            panelShown = true;
            captureStage = 0;
            selected = RowPhoto;
            lastTime.QuadPart = 0;
            active = true;
            message.clear();
            ots::set_photo_view(&camera_frame);
            minimap_photo_open(true);
            logfile::line("Photo mode: open, %s", frozen ? "time stopped" : timeHook ? "time running (StopTime = 0)" : "time cannot be stopped");
            logfile::debug_line("Photo mode: starts at %.2f %.2f %.2f m, yaw %.0f, pitch %.0f, %.0f deg vertical", startEye.x / UnitsPerMetre,
                startEye.y / UnitsPerMetre, startEye.z / UnitsPerMetre, startYaw * 180.0f / Pi, startPitch * 180.0f / Pi, fov);
        }

        void close()
        {
            if (!active)
                return;
            active = false;
            frozen = false;
            ots::set_photo_view(nullptr);
            minimap_photo_open(false);
            // The game's zoom back; its camera (or the shoulder camera) writes the view from the next frame
            set_fov_value(entryFovValue);
            releaseWait = true;     // the game's input stays blocked until everything is let go
            logfile::line("Photo mode: closed");
        }

        // ---- Saving a photo ----

        std::wstring photo_folder()
        {
            wchar_t exe[MAX_PATH * 2] = {};
            GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
            std::wstring folder = exe;
            folder.erase(folder.find_last_of(L"\\/") + 1);
            folder += L"sh2_ots_photos\\";
            CreateDirectoryW(folder.c_str(), nullptr);
            return folder;
        }

        struct Job
        {
            std::wstring path;
            int width, height;
            std::vector<uint8_t> rgb;
        };

        void append(void* context, void* data, int size)
        {
            auto* out = static_cast<std::vector<uint8_t>*>(context);
            const auto* bytes = static_cast<const uint8_t*>(data);
            out->insert(out->end(), bytes, bytes + size);
        }

        DWORD WINAPI write_photo(void* parameter)
        {
            Job* job = static_cast<Job*>(parameter);
            std::vector<uint8_t> png;
            png.reserve(job->rgb.size() / 2);
            bool ok = stbi_write_png_to_func(&append, &png, job->width, job->height, 3, job->rgb.data(), job->width * 3) != 0;
            if (ok)
            {
                HANDLE file = CreateFileW(job->path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
                DWORD written = 0;
                ok = file != INVALID_HANDLE_VALUE && WriteFile(file, png.data(), DWORD(png.size()), &written, nullptr) &&
                    written == png.size();
                if (file != INVALID_HANDLE_VALUE)
                    CloseHandle(file);
            }
            delete job;
            saving = ok ? 2 : 3;
            return 0;
        }

        // Pixels of a locked surface to RGB rows, for the formats a back buffer can have
        bool to_rgb(const D3DLOCKED_RECT& locked, D3DFORMAT format, int x0, int y0, int width, int height, std::vector<uint8_t>& rgb)
        {
            if (format != D3DFMT_X8R8G8B8 && format != D3DFMT_A8R8G8B8 && format != D3DFMT_R5G6B5 &&
                format != D3DFMT_X1R5G5B5 && format != D3DFMT_A1R5G5B5)
                return false;
            rgb.resize(size_t(width) * size_t(height) * 3);
            for (int y = 0; y < height; ++y)
            {
                const uint8_t* row = static_cast<const uint8_t*>(locked.pBits) + size_t(y0 + y) * size_t(locked.Pitch);
                uint8_t* out = rgb.data() + size_t(y) * size_t(width) * 3;
                for (int x = 0; x < width; ++x)
                {
                    uint8_t r, g, b;
                    if (format == D3DFMT_X8R8G8B8 || format == D3DFMT_A8R8G8B8)
                    {
                        const uint8_t* px = row + size_t(x0 + x) * 4;
                        b = px[0], g = px[1], r = px[2];
                    }
                    else
                    {
                        uint16_t v;
                        std::memcpy(&v, row + size_t(x0 + x) * 2, 2);
                        if (format == D3DFMT_R5G6B5)
                            r = uint8_t((v >> 11) * 255 / 31), g = uint8_t(((v >> 5) & 63) * 255 / 63), b = uint8_t((v & 31) * 255 / 31);
                        else
                            r = uint8_t(((v >> 10) & 31) * 255 / 31), g = uint8_t(((v >> 5) & 31) * 255 / 31), b = uint8_t((v & 31) * 255 / 31);
                    }
                    out[x * 3] = r, out[x * 3 + 1] = g, out[x * 3 + 2] = b;
                }
            }
            return true;
        }

        // The back buffer, copied to system memory. Fails on a multisampled back buffer.
        bool grab_back_buffer(IDirect3DDevice8* device, Job& job)
        {
            IDirect3DSurface8* back = nullptr;
            if (FAILED(device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &back)) || !back)
                return false;
            D3DSURFACE_DESC desc{};
            back->GetDesc(&desc);
            bool ok = false;
            IDirect3DSurface8* copy = nullptr;
            if (desc.MultiSampleType == D3DMULTISAMPLE_NONE &&
                SUCCEEDED(device->CreateImageSurface(desc.Width, desc.Height, desc.Format, &copy)) && copy)
            {
                D3DLOCKED_RECT locked{};
                if (SUCCEEDED(device->CopyRects(back, nullptr, 0, copy, nullptr)) && SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
                {
                    job.width = int(desc.Width);
                    job.height = int(desc.Height);
                    ok = to_rgb(locked, desc.Format, 0, 0, job.width, job.height, job.rgb);
                    copy->UnlockRect();
                }
                copy->Release();
            }
            back->Release();
            return ok;
        }

        // What is on the screen, cut to the game's window
        bool grab_front_buffer(IDirect3DDevice8* device, Job& job)
        {
            D3DDISPLAYMODE mode{};
            if (FAILED(device->GetDisplayMode(&mode)))
                return false;
            IDirect3DSurface8* copy = nullptr;
            if (FAILED(device->CreateImageSurface(mode.Width, mode.Height, D3DFMT_A8R8G8B8, &copy)) || !copy)
                return false;
            bool ok = false;
            D3DLOCKED_RECT locked{};
            if (SUCCEEDED(device->GetFrontBuffer(copy)) && SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
            {
                RECT area = { 0, 0, LONG(mode.Width), LONG(mode.Height) };
                HWND window = display::get().window;
                RECT client{};
                if (window && GetClientRect(window, &client))
                {
                    POINT corner = { 0, 0 };
                    ClientToScreen(window, &corner);
                    area = { std::max(0L, corner.x), std::max(0L, corner.y),
                             std::min(LONG(mode.Width), corner.x + client.right), std::min(LONG(mode.Height), corner.y + client.bottom) };
                }
                job.width = int(area.right - area.left);
                job.height = int(area.bottom - area.top);
                ok = job.width > 0 && job.height > 0 && to_rgb(locked, D3DFMT_A8R8G8B8, area.left, area.top, job.width, job.height, job.rgb);
                copy->UnlockRect();
            }
            copy->Release();
            return ok;
        }

        // The frame for a photo: first the back buffer. If that cannot be read
        // (a multisampled back buffer), the next frame is also drawn without
        // the panel and the screen is read then, which by that time shows the
        // clean frame. False while that second try is pending.
        bool capture(bool fromScreen)
        {
            IDirect3DDevice8* device = display::get().device;
            if (!device)
                return true;
            auto* job = new Job{};
            const bool grabbed = fromScreen ? grab_front_buffer(device, *job) : grab_back_buffer(device, *job);
            if (!grabbed)
            {
                delete job;
                if (!fromScreen)
                    return false;
                say("Could not read the frame for the photo");
                logfile::line("Photo mode: could not read the back buffer or the screen");
                return true;
            }
            SYSTEMTIME t{};
            GetLocalTime(&t);
            wchar_t name[64];
            std::swprintf(name, 64, L"sh2_%04u-%02u-%02u_%02u-%02u-%02u", unsigned(t.wYear), unsigned(t.wMonth), unsigned(t.wDay),
                unsigned(t.wHour), unsigned(t.wMinute), unsigned(t.wSecond));
            const std::wstring folder = photo_folder();
            std::wstring file = std::wstring(name) + L".png";
            for (int n = 2; GetFileAttributesW((folder + file).c_str()) != INVALID_FILE_ATTRIBUTES && n < 100; ++n)
                file = std::wstring(name) + L"_" + std::to_wstring(n) + L".png";
            job->path = folder + file;
            savingName.assign(file.begin(), file.end());
            saving = 1;
            if (HANDLE thread = CreateThread(nullptr, 0, &write_photo, job, 0, nullptr))
                CloseHandle(thread);
            else
                write_photo(job);
            return true;
        }

        // ---- Drawing ----

        IDirect3DTexture8* font = nullptr;

        void load_font(IDirect3DDevice8* device)
        {
            if (font)
            {
                font->Release();
                font = nullptr;
            }
            if (sh2PhotoFontEnd - sh2PhotoFont != AtlasSize * AtlasSize)
                return;
            if (FAILED(device->CreateTexture(AtlasSize, AtlasSize, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &font)))
                return;
            D3DLOCKED_RECT locked{};
            if (FAILED(font->LockRect(0, &locked, nullptr, 0)))
            {
                font->Release();
                font = nullptr;
                return;
            }
            for (int row = 0; row < AtlasSize; ++row)
            {
                auto* out = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(locked.pBits) + row * locked.Pitch);
                const uint8_t* in = sh2PhotoFont + row * AtlasSize;
                for (int x = 0; x < AtlasSize; ++x)
                    out[x] = (uint32_t(in[x]) << 24) | 0x00FFFFFF;
            }
            font->UnlockRect(0);
        }

        struct Vertex
        {
            float x, y, z, w;
            DWORD colour;
            float u, v;
        };

        struct Batch
        {
            std::vector<Vertex> v;

            void quad(float x, float y, float w, float h, DWORD colour, float u0, float v0, float u1, float v1)
            {
                x -= 0.5f, y -= 0.5f;
                const Vertex a{ x, y, 0, 1, colour, u0, v0 }, b{ x + w, y, 0, 1, colour, u1, v0 };
                const Vertex c{ x, y + h, 0, 1, colour, u0, v1 }, d{ x + w, y + h, 0, 1, colour, u1, v1 };
                v.insert(v.end(), { a, b, c, b, d, c });
            }

            void box(float x, float y, float w, float h, DWORD colour)
            {
                constexpr float solid = 504.0f / AtlasSize;
                quad(x, y, w, h, colour, solid, solid, solid, solid);
            }

            void box(const Box& b, DWORD colour) { box(b.x, b.y, b.w, b.h, colour); }

            static float width(const std::string& s, float size) { return float(s.size()) * Advance * size / CellH; }

            void text(const std::string& s, float x, float y, float size, DWORD colour)
            {
                const float scale = size / CellH;
                for (char ch : s)
                {
                    const int code = static_cast<unsigned char>(ch);
                    if (code > 32 && code < 127)
                    {
                        const int i = code - 32;
                        const float u = (i % 16) * CellW / AtlasSize, t = (i / 16) * CellH / AtlasSize;
                        quad(x - (CellW - Advance) * 0.5f * scale, y, CellW * scale, size, colour, u, t, u + CellW / AtlasSize, t + CellH / AtlasSize);
                    }
                    x += Advance * scale;
                }
            }

            // Text centred on a box's height, starting at x
            void text_in(const std::string& s, const Box& b, float x, float size, DWORD colour)
            {
                text(s, x, b.y + (b.h - size) * 0.5f, size, colour);
            }
        };

        constexpr DWORD PanelColour = 0xC0101317;
        constexpr DWORD RowColour = 0x30FFFFFF;
        constexpr DWORD SelectedColour = 0xA0356B66;   // verdigris
        constexpr DWORD TextColour = 0xFFE8E8E8;
        constexpr DWORD DimColour = 0xFF9AA3A8;
        constexpr DWORD TitleColour = 0xFF8FD3C7;

        void draw_cursor(Batch& b, float x, float y, float u)
        {
            // An arrow: outline first, then the fill, from stacked boxes
            const float s = 2.0f * u;
            for (int pass = 0; pass < 2; ++pass)
            {
                const DWORD colour = pass ? 0xFFFFFFFF : 0xFF000000;
                const float grow = pass ? 0.0f : s;
                for (int i = 0; i < 9; ++i)
                {
                    const float width = (float(i) + 1.0f) * s * 1.1f;
                    b.box(x - grow, y + float(i) * s * 2.0f - grow, width + 2 * grow, s * 2.0f + 2 * grow, colour);
                }
                b.box(x + 2.0f * s - grow, y + 18.0f * s - grow, 2.5f * s + 2 * grow, 6.0f * s + 2 * grow, colour);
            }
        }

        bool cursor_position(float width, float height, float& x, float& y)
        {
            HWND window = display::get().window;
            POINT cursor{};
            RECT client{};
            if (!window || !GetCursorPos(&cursor) || !ScreenToClient(window, &cursor) || !GetClientRect(window, &client) ||
                client.right <= 0 || client.bottom <= 0)
                return false;
            x = float(cursor.x) * width / float(client.right);
            y = float(cursor.y) * height / float(client.bottom);
            return true;
        }

        void draw(IDirect3DDevice8* device)
        {
            if (!active || !font || captureStage)
                return;
            IDirect3DSurface8* target = nullptr;
            if (FAILED(device->GetRenderTarget(&target)) || !target)
                return;
            D3DSURFACE_DESC surface{};
            const HRESULT described = target->GetDesc(&surface);
            target->Release();
            if (FAILED(described) || !surface.Width || !surface.Height)
                return;
            const float width = float(surface.Width), height = float(surface.Height);
            const Layout l = layout(width, height);
            const float u = l.unit;

            Batch b;
            if (grid)
            {
                const float line = std::max(1.0f, u * 1.5f);
                for (int i = 1; i <= 2; ++i)
                {
                    b.box(width * float(i) / 3.0f - line * 0.5f, 0.0f, line, height, 0x70FFFFFF);
                    b.box(0.0f, height * float(i) / 3.0f - line * 0.5f, width, line, 0x70FFFFFF);
                }
            }
            if (panelShown)
            {
                b.box(l.panel, PanelColour);
                b.text_in("PHOTO MODE", l.title, l.title.x, 34.0f * u, TitleColour);
                for (int r = 0; r < RowCount; ++r)
                {
                    const Box& row = l.rows[r];
                    b.box(row, r == selected ? SelectedColour : RowColour);
                    b.text_in(label(r), row, row.x + 14.0f * u, l.text, TextColour);
                    if (has_value(r))
                    {
                        const std::string v = value(r);
                        const Box& less = l.less[r];
                        const Box& more = l.more[r];
                        const float middle = (less.x + less.w + more.x) * 0.5f;
                        b.text_in("<", less, less.x + (less.w - Batch::width("<", l.text)) * 0.5f, l.text, DimColour);
                        b.text_in(">", more, more.x + (more.w - Batch::width(">", l.text)) * 0.5f, l.text, DimColour);
                        b.text_in(v, row, middle - Batch::width(v, l.text) * 0.5f, l.text, TextColour);
                    }
                }
                const float hint = 22.0f * u;
                const char* lines[] =
                {
                    "Hold right mouse: look   WASD: move",
                    "Q/E: down/up   Shift/Ctrl: fast/slow",
                    "Z/C: roll   Wheel: zoom   P: photo",
                    "T: time   H: hide panel   Esc: exit",
                };
                if (pad::read(Deadzone).connected)
                {
                    lines[0] = "Sticks: move and look   LT/RT: down/up";
                    lines[1] = "LB/RB: roll   D-pad: menu   A: select";
                    lines[2] = "X: photo   Y: hide panel   View: reset";
                    lines[3] = "B or L3+R3: exit";
                }
                for (int i = 0; i < 4; ++i)
                    b.text(lines[i], l.hints.x + 4.0f * u, l.hints.y + float(i) * 32.0f * u, hint, DimColour);
                std::string status = now() < messageUntil ? message : "";
                if (status.empty())
                    status = "Photos go to sh2_ots_photos";
                b.text_in(status, l.status, l.status.x + 4.0f * u, hint, TitleColour);

                float cx = 0, cy = 0;
                if (!down(VK_RBUTTON) && cursor_position(width, height, cx, cy))
                    draw_cursor(b, cx, cy, u);
            }
            else if (now() < messageUntil)
            {
                // Messages still show with the panel hidden, at the bottom
                const float size = 26.0f * u;
                const float w = Batch::width(message, size) + 24.0f * u;
                b.box((width - w) * 0.5f, height - 70.0f * u, w, 44.0f * u, PanelColour);
                b.text(message, (width - w) * 0.5f + 12.0f * u, height - 70.0f * u + 9.0f * u, size, TitleColour);
            }
            if (b.v.empty())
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
            device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
            device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
            device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
            device->SetTexture(0, font);
            device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            device->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
            device->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
            device->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
            device->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            device->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
            device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(b.v.size() / 3), b.v.data(), sizeof(Vertex));
            device->ApplyStateBlock(saved);
            device->SetStreamSource(0, stream, stride);
            device->SetIndices(indices, base);
            if (stream)
                stream->Release();
            if (indices)
                indices->Release();
            device->DeleteStateBlock(saved);
        }

        // ---- Every frame ----

        // In the frame hook, where the shoulder camera would write its view: ours
        void camera_frame()
        {
            if (!active)
                return;
            float* matrix = sh2::ptr<float>(Id::ViewMatrix);
            std::memcpy(matrix, camera.world(), 16 * sizeof(float));
            *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(matrix) - 4) = 0;   // the game's setter clears this too
            set_fov_value(fov_value(fov));
        }

        // The time step globals FrameTimeSet writes, read from its own code
        float* stepSeconds = nullptr;   // + 0x24
        float* stepFrames = nullptr;    // + 0x30
        int32_t* stepTicks = nullptr;   // + 0x14
        void(__cdecl* realFrameTime)(float) = nullptr;

        void __cdecl frame_time(float seconds)
        {
            realFrameTime(seconds);
            if (active && frozen)
            {
                *stepSeconds = 0.0f;
                *stepFrames = 0.0f;
                *stepTicks = 0;
            }
        }

        template<class T>
        T* global_at(const uint8_t* code, int offset)
        {
            uint32_t value = 0;
            std::memcpy(&value, code + offset, sizeof(value));
            return reinterpret_cast<T*>(static_cast<uintptr_t>(value));
        }

        bool install_time_hook()
        {
            const auto code = reinterpret_cast<const uint8_t*>(sh2::get(Id::FrameTimeSet));
            if (!code || !pattern::readable(code, 0x34) || code[0x13] != 0xA3 || code[0x23] != 0xA3 || code[0x2E] != 0xD9 || code[0x2F] != 0x1D)
                return false;
            stepTicks = global_at<int32_t>(code, 0x14);
            stepSeconds = global_at<float>(code, 0x24);
            stepFrames = global_at<float>(code, 0x30);
            if (!pattern::readable(stepTicks, 4) || !pattern::readable(stepSeconds, 4) || !pattern::readable(stepFrames, 4))
                return false;
            return hook::create(const_cast<uint8_t*>(code), &frame_time, &realFrameTime) && hook::apply();
        }

        void panel_input(const Keys& k, const pad::Gamepad& p, WORD pressedButtons)
        {
            // Keyboard and D-pad: choose a row, change it, use it
            const bool upHeld = k.now[VK_UP] || (p.buttons & pad::button::Up);
            const bool downHeld = k.now[VK_DOWN] || (p.buttons & pad::button::Down);
            const bool leftHeld = k.now[VK_LEFT] || (p.buttons & pad::button::Left);
            const bool rightHeld = k.now[VK_RIGHT] || (p.buttons & pad::button::Right);
            if (repeatUp.fire(upHeld))
                selected = (selected + RowCount - 1) % RowCount;
            if (repeatDown.fire(downHeld))
                selected = (selected + 1) % RowCount;
            const bool leftFirst = leftHeld && !repeatLeft.was, rightFirst = rightHeld && !repeatRight.was;
            const bool left = repeatLeft.fire(leftHeld), right = repeatRight.fire(rightHeld);
            if (adjustable(selected) && (left || right))
                adjust(selected, right ? 1 : -1);
            else if (has_value(selected) && !adjustable(selected) && (leftFirst || rightFirst))
                activate(selected);     // on and off rows flip once per press
            if (k.hit(VK_RETURN) || (pressedButtons & pad::button::A))
            {
                if (!adjustable(selected))
                    activate(selected);
            }

            // Mouse: click a row, or hold an arrow
            if (!panelShown || k.now[VK_RBUTTON])
            {
                leftWas = k.now[VK_LBUTTON];
                return;
            }
            const auto& st = display::get();
            if (!st.device || !st.width || !st.height)
                return;
            const float width = float(st.width), height = float(st.height);
            float x = 0, y = 0;
            if (!cursor_position(width, height, x, y))
                return;
            const Layout l = layout(width, height);
            const bool click = k.now[VK_LBUTTON] && !leftWas;
            leftWas = k.now[VK_LBUTTON];
            bool onArrow = false;
            for (int r = 0; r < RowCount; ++r)
            {
                if (!l.rows[r].contains(x, y))
                    continue;
                if (adjustable(r) && (l.less[r].contains(x, y) || l.more[r].contains(x, y)))
                {
                    onArrow = true;
                    if (repeatMouse.fire(k.now[VK_LBUTTON]))
                    {
                        selected = r;
                        adjust(r, l.more[r].contains(x, y) ? 1 : -1);
                    }
                }
                else if (click)
                {
                    selected = r;
                    if (!adjustable(r))
                        activate(r);
                }
            }
            if (!onArrow)
                repeatMouse.fire(false);
        }

        void present_frame()
        {
            if (captureStage)
            {
                const bool done = capture(captureStage == 2);
                captureStage = done ? 0 : 2;
            }
            const int state = saving.load();
            if (state == 2 || state == 3)
            {
                saving = 0;
                say(state == 2 ? "Saved " + savingName : "Could not save " + savingName);
                logfile::line(state == 2 ? "Photo mode: saved %s" : "Photo mode: could not save %s", savingName.c_str());
            }

            if (releaseWait)
            {
                if (!in_front() || !anything_held())
                {
                    releaseWait = false;
                    input::block_game(false);
                }
                Keys k;
                read_keys(k);
                remember_keys(k);
                padWas = pad::read(Deadzone).buttons;
                return;
            }

            if (!in_front())
            {
                std::memset(keyWas, 0, sizeof(keyWas));
                return;
            }
            Keys k;
            read_keys(k);
            const pad::Gamepad p = pad::read(Deadzone);
            const WORD pressedButtons = p.buttons & ~padWas;
            constexpr WORD Sticks = pad::button::LeftThumb | pad::button::RightThumb;
            const bool padToggle = (p.buttons & Sticks) == Sticks && (padWas & Sticks) != Sticks;
            padWas = p.buttons;

            if (!active)
            {
                if ((k.hit(settings.photoKey) || padToggle) && can_open())
                    open();
                remember_keys(k);
                return;
            }
            if (!can_stay())
            {
                logfile::debug_line("Photo mode: the game left free play");
                close();
                remember_keys(k);
                return;
            }
            if (k.hit(settings.photoKey) || k.hit(VK_ESCAPE) || padToggle || (pressedButtons & pad::button::B))
            {
                close();
                remember_keys(k);
                return;
            }

            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            static LARGE_INTEGER frequency{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            const float dt = lastTime.QuadPart ? std::clamp(float(double(t.QuadPart - lastTime.QuadPart) / double(frequency.QuadPart)), 0.0f, 0.1f) : 0.0f;
            lastTime = t;

            // Hotkeys
            if (k.hit('H') || (pressedButtons & pad::button::Y))
                panelShown = !panelShown;
            if (k.hit('V'))
                passThrough = !passThrough;
            if (k.hit('T'))
                toggle_time();
            if (k.hit('G'))
                grid = !grid;
            if (k.hit('R') || k.hit(VK_BACK) || (pressedButtons & pad::button::Back))
                reset_camera();
            if (k.hit('P') || (pressedButtons & pad::button::X))
                take_photo();
            if (k.hit('X'))
                camera.set_roll(0.0f);
            panel_input(k, p, pressedButtons);
            if (!active)
            {
                remember_keys(k);
                return;     // Exit was chosen on the panel
            }

            // The camera
            FreeInput in;
            in.forward = (k.now['W'] ? 1.0f : 0.0f) - (k.now['S'] ? 1.0f : 0.0f) + p.ly;
            in.right = (k.now['D'] ? 1.0f : 0.0f) - (k.now['A'] ? 1.0f : 0.0f) + p.lx;
            auto trigger = [](float v) { return v < 0.1f ? 0.0f : (v - 0.1f) / 0.9f; };   // no drift from a resting trigger
            in.up = (k.now['E'] ? 1.0f : 0.0f) - (k.now['Q'] ? 1.0f : 0.0f) + trigger(p.rt) - trigger(p.lt);
            in.forward = std::clamp(in.forward, -1.0f, 1.0f);
            in.right = std::clamp(in.right, -1.0f, 1.0f);
            in.up = std::clamp(in.up, -1.0f, 1.0f);
            in.speedScale = k.now[VK_SHIFT] ? 4.0f : k.now[VK_CONTROL] ? 0.25f : 1.0f;

            const auto [mx, my] = input::take_mouse();
            const float zoomScale = fov / 53.13f;      // slower turning when zoomed in
            if (k.now[VK_RBUTTON])
            {
                const float mouse = MouseRadiansPerCount * settings.mouseSensitivity * zoomScale;
                in.yaw += float(settings.invertX ? -mx : mx) * mouse;
                in.pitch -= float(settings.invertY ? -my : my) * mouse;
            }
            const float stick = StickRadiansPerSecond * settings.stickSensitivity * zoomScale * dt;
            in.yaw += (settings.invertX ? -p.rx : p.rx) * std::fabs(p.rx) * stick;
            in.pitch += (settings.invertY ? -p.ry : p.ry) * std::fabs(p.ry) * stick;
            const float roll = RollRadiansPerSecond * dt;
            in.roll = ((k.now['C'] || (p.buttons & pad::button::RightShoulder)) ? roll : 0.0f) -
                ((k.now['Z'] || (p.buttons & pad::button::LeftShoulder)) ? roll : 0.0f);

            const long wheel = input::take_wheel();
            if (wheel)
                set_fov(fov - float(wheel) / 120.0f * 2.0f);

            FreeLimits limits;
            limits.speed = speed;
            limits.unitsPerMetre = UnitsPerMetre;
            limits.leash = settings.photoRange;
            limits.collision = !passThrough;
            camera.update(in, limits, dt, anchor, [](const Vec3& from, const Vec3& to)
            {
                return ots::free_fraction(from, to);
            });
            remember_keys(k);
        }
    }

    void install_photo(const ots::Settings& s)
    {
        settings = s;
        speed = s.photoSpeed;
        if (!s.photoMode)
        {
            logfile::line("Photo mode: off");
            return;
        }
        if (!has(Id::ViewMatrix) || !has(Id::CameraFov) || !has(Id::JamesPosX))
        {
            logfile::line("Photo mode: NOT AVAILABLE, the camera matrix, the FOV or James were not found (see the lookups above)");
            return;
        }
        timeHook = install_time_hook();
        if (!timeHook)
            logfile::line("Photo mode: the frame time step was not found, so time keeps running in photo mode");
        input::install();
        display::on_device_ready().push_back(&load_font);
        display::on_overlay().push_back(&draw);
        display::on_present().push_back(&present_frame);
        logfile::line("Photo mode: ready, %s or L3 + R3 during play. Range %.0f m, %s, photos to sh2_ots_photos",
            s.photoKey == VK_F4 ? "F4" : "the PhotoMode key", s.photoRange, !timeHook ? "time keeps running" : s.photoStopTime ? "time stops" : "time keeps running");
    }
}
