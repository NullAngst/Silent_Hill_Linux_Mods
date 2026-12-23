// Checks common/minimap.cpp without a game: a made-up two-storey building in
// SH3's units, drawn with a small software rasteriser into minimap_test.ppm
// (so the look can be judged), plus the remembering, the duplicate check, the
// height filter and the turning. Built on Linux with the stand-ins in
// tests/shim for the two Windows headers it needs:
//
//   g++ -std=c++20 -O2 -I tests/shim -I common tests/minimap_test.cpp common/minimap.cpp -o minimap_test

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <vector>

#include "minimap.hpp"

// The log, which the plugins write beside the game
namespace logfile
{
    void line(const char* format, ...)
    {
        va_list args;
        va_start(args, format);
        std::vprintf(format, args);
        va_end(args);
        std::putchar('\n');
    }
}

namespace
{
    constexpr float U = 500.0f;     // SH3's units per metre
    int failures = 0;

    void check(bool ok, const char* what)
    {
        std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok)
            ++failures;
    }

    // y is down, as in SH3: a floor at height h metres is at y = -h * U
    void wall(minimap::Map& m, float x0, float z0, float x1, float z1, float floorHeight, bool live = false)
    {
        const float bottom = -floorHeight * U, top = -(floorHeight + 2.5f) * U;
        float c[4][3] = { { x0 * U, bottom, z0 * U }, { x1 * U, bottom, z1 * U }, { x1 * U, top, z1 * U }, { x0 * U, top, z0 * U } };
        const float* p[4] = { c[0], c[1], c[2], c[3] };
        if (live)
            m.add_live_polygon(p, 4);
        else
            m.add_polygon(p, 4);
    }

    void floor_quad(minimap::Map& m, float x0, float z0, float x1, float z1, float floorHeight)
    {
        const float y = -floorHeight * U;
        float c[4][3] = { { x0 * U, y, z0 * U }, { x1 * U, y, z0 * U }, { x1 * U, y, z1 * U }, { x0 * U, y, z1 * U } };
        const float* p[4] = { c[0], c[1], c[2], c[3] };
        m.add_polygon(p, 4);
    }

    // A room with a door gap on one side
    void room(minimap::Map& m, float x0, float z0, float x1, float z1, float h, float gapFrom, float gapTo)
    {
        floor_quad(m, x0, z0, x1, z1, h);
        wall(m, x0, z0, x1, z0, h);
        wall(m, x1, z0, x1, z1, h);
        wall(m, x0, z1, x0, z0, h);
        // the top wall, with the door gap
        wall(m, x1, z1, gapTo, z1, h);
        wall(m, gapFrom, z1, x0, z1, h);
    }

    void build_level(minimap::Map& m)
    {
        // Ground floor: a hall, a corridor going north, a side room
        room(m, -4, -3, 4, 3, 0, -0.6f, 0.6f);
        floor_quad(m, -0.6f, 3, 0.6f, 14, 0);
        wall(m, -0.6f, 3, -0.6f, 14, 0);
        wall(m, 0.6f, 3, 0.6f, 8, 0);
        wall(m, 0.6f, 9.2f, 0.6f, 14, 0);
        room(m, 0.6f, 7, 7, 11, 0, 0, 0);       // its door is the corridor gap
        // furniture: a table in the hall
        wall(m, -2.5f, -1.0f, -1.0f, -1.0f, 0);
        wall(m, -1.0f, -1.0f, -1.0f, -1.8f, 0);
        wall(m, -1.0f, -1.8f, -2.5f, -1.8f, 0);
        wall(m, -2.5f, -1.8f, -2.5f, -1.0f, 0);
        // Upstairs, right above the hall but a different shape: must not show from the ground floor
        room(m, -8, -8, 8, 8, 4, 0, 0);
    }

    struct Image
    {
        int w, h;
        std::vector<float> rgb;
        Image(int width, int height) : w(width), h(height), rgb(size_t(width) * height * 3)
        {
            // a dark, foggy game picture behind
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float g = 0.18f + 0.10f * float(y) / h;
                    rgb[(size_t(y) * w + x) * 3 + 0] = g;
                    rgb[(size_t(y) * w + x) * 3 + 1] = g * 0.98f;
                    rgb[(size_t(y) * w + x) * 3 + 2] = g * 0.95f;
                }
        }

        void triangle(const minimap::Vertex& a, const minimap::Vertex& b, const minimap::Vertex& c)
        {
            const int x0 = std::max(0, int(std::floor(std::min({ a.x, b.x, c.x }))));
            const int x1 = std::min(w - 1, int(std::ceil(std::max({ a.x, b.x, c.x }))));
            const int y0 = std::max(0, int(std::floor(std::min({ a.y, b.y, c.y }))));
            const int y1 = std::min(h - 1, int(std::ceil(std::max({ a.y, b.y, c.y }))));
            const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (std::fabs(area) < 1e-6f)
                return;
            auto channel = [](D3DCOLOR col, int shift) { return float((col >> shift) & 0xFF) / 255.0f; };
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                {
                    const float px = x + 0.5f, py = y + 0.5f;
                    const float w0 = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) / area;
                    const float w1 = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) / area;
                    const float w2 = 1.0f - w0 - w1;
                    if (w0 < 0 || w1 < 0 || w2 < 0)
                        continue;
                    float* d = &rgb[(size_t(y) * w + x) * 3];
                    const float alpha = w0 * channel(a.colour, 24) + w1 * channel(b.colour, 24) + w2 * channel(c.colour, 24);
                    for (int k = 0; k < 3; ++k)
                    {
                        const int shift = 16 - 8 * k;
                        const float src = w0 * channel(a.colour, shift) + w1 * channel(b.colour, shift) + w2 * channel(c.colour, shift);
                        d[k] = src * alpha + d[k] * (1.0f - alpha);
                    }
                }
        }

        void draw(const std::vector<minimap::Vertex>& v)
        {
            for (size_t i = 0; i + 2 < v.size(); i += 3)
                triangle(v[i], v[i + 1], v[i + 2]);
        }

        bool write(const char* path) const
        {
            FILE* f = std::fopen(path, "wb");
            if (!f)
                return false;
            std::fprintf(f, "P6\n%d %d\n255\n", w, h);
            for (float c : rgb)
                std::fputc(int(std::clamp(c, 0.0f, 1.0f) * 255.0f + 0.5f), f);
            return std::fclose(f) == 0;
        }
    };

    minimap::View view_at(float x, float z, float yawDegrees, float floorHeight)
    {
        const float yaw = yawDegrees * 3.14159265f / 180.0f;
        minimap::View v;
        v.x = x * U;
        v.y = -floorHeight * U;
        v.z = z * U;
        v.forwardX = std::sin(yaw);
        v.forwardZ = std::cos(yaw);
        v.rightX = std::cos(yaw);
        v.rightZ = -std::sin(yaw);
        v.facingX = std::sin(yaw + 0.5f);
        v.facingZ = std::cos(yaw + 0.5f);
        return v;
    }
}

// How solidly something in the colour with this red is drawn at a point, 0 to 1
float alpha_at(const std::vector<minimap::Vertex>& v, float px, float py, int red)
{
    float best = 0;
    for (size_t i = 0; i + 2 < v.size(); i += 3)
    {
        const auto &a = v[i], &b = v[i + 1], &c = v[i + 2];
        if (static_cast<int>((a.colour >> 16) & 0xFF) != red)
            continue;
        const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::fabs(area) < 1e-6f)
            continue;
        const float wa = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) / area;
        const float wb = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) / area;
        const float wc = 1 - wa - wb;
        if (wa < -1e-3f || wb < -1e-3f || wc < -1e-3f)
            continue;
        best = std::max(best, (wa * (a.colour >> 24) + wb * (b.colour >> 24) + wc * (c.colour >> 24)) / 255.0f);
    }
    return best;
}

int main()
{
    minimap::World world;
    world.unitsPerMetre = U;
    world.yDown = true;

    minimap::Map map(world);
    map.set_area(7);
    build_level(map);
    const size_t walls = map.wall_count(), floors = map.floor_count();
    check(walls > 20 && floors > 4, "walls and floors sorted");
    build_level(map);
    check(map.wall_count() == walls && map.floor_count() == floors, "the same pieces added twice are kept once");

    // A door the room code adds each frame
    map.begin_live();
    wall(map, -0.6f, 3, 0.6f, 3, 0, true);

    minimap::Style style;
    style.corner = minimap::Corner::BottomLeft;
    style.size = 0.38f;
    style.range = 10.0f;

    const auto ground = map.build(960, 540, style, view_at(0, 2, 20, 0));
    const auto upstairs = map.build(960, 540, style, view_at(0, 2, 20, 4));
    check(!ground.empty() && ground.size() != upstairs.size(), "upstairs draws a different floor than the ground floor");

    // Everything stays inside the disc
    const float radius = style.size * 540 * 0.5f, margin = 540 * 0.035f;
    const float cx = margin + radius, cy = 540 - margin - radius;
    bool inside = true;
    for (const auto& v : ground)
        inside = inside && std::hypot(v.x - cx, v.y - cy) <= radius + 0.5f;
    check(inside, "nothing drawn outside the disc");

    // Turning the camera turns the map: a wall straight ahead ends up above the middle
    {
        minimap::Map one(world);
        one.set_area(1);
        wall(one, -1, 5, 1, 5, 0);     // 5 m along +z
        const auto north = one.build(960, 540, style, view_at(0, 0, 0, 0));
        const auto east = one.build(960, 540, style, view_at(0, 0, 90, 0));
        auto wall_centre = [&](const std::vector<minimap::Vertex>& v, float& x, float& y)
        {
            // wall pieces are drawn opaque-ish in the wall colour
            float sx = 0, sy = 0;
            int n = 0;
            for (const auto& p : v)
                if (((p.colour >> 16) & 0xFF) == 222 && (p.colour >> 24) > 40)
                    sx += p.x, sy += p.y, ++n;
            x = n ? sx / n : 0;
            y = n ? sy / n : 0;
            return n > 0;
        };
        float nx, ny, ex, ey;
        const bool found = wall_centre(north, nx, ny);
        check(found && std::fabs(nx - cx) < 3 && ny < cy - 20, "facing the wall puts it straight up");
        check(wall_centre(east, ex, ey) && ex < cx - 20 && std::fabs(ey - cy) < 3, "turning right puts it on the left");
    }

    // Pieces bigger than the map, as in streets and halls, are drawn as solidly as small ones
    {
        const float metre = radius / style.range;
        for (float half : { 4.0f, 6.0f, 9.0f, 12.0f, 40.0f, 400.0f })
        {
            minimap::Map big(world);
            big.set_area(1);
            floor_quad(big, -half, -half, half, half, 0);
            wall(big, -half, 3, half, 3, 0);
            const auto v = big.build(960, 540, style, view_at(0, 0, 0, 0));
            char what[96];
            const float fill = std::min(alpha_at(v, cx + metre, cy + 0.3f * metre, 120), alpha_at(v, cx - 3 * metre, cy + 2 * metre, 120));
            std::snprintf(what, sizeof(what), "a floor %.0f m across is filled in", half * 2);
            check(std::fabs(fill - 0.35f * style.opacity) < 0.02f, what);
            const float line = std::min(alpha_at(v, cx + 0.2f, cy - 3 * metre, 222), alpha_at(v, cx + 3.5f * metre, cy - 3 * metre, 222));
            std::snprintf(what, sizeof(what), "a wall %.0f m long is drawn", half * 2);
            check(std::fabs(line - 0.95f * style.opacity) < 0.02f, what);
            bool within = true;
            for (const auto& p : v)
                within = within && std::hypot(p.x - cx, p.y - cy) <= radius + 0.5f;
            std::snprintf(what, sizeof(what), "and it all stays inside the disc (%u corners)", static_cast<unsigned>(v.size()));
            check(within && v.size() < 6000, what);
            if (half > style.range)
                check(alpha_at(v, cx + 0.9f * radius, cy, 120) < 0.25f, "and it still fades towards the rim");
        }
        minimap::Map off(world);
        off.set_area(1);
        const size_t empty = off.build(960, 540, style, view_at(0, 0, 0, 0)).size();
        floor_quad(off, 12, 12, 200, 200, 0);
        check(off.build(960, 540, style, view_at(0, 0, 0, 0)).size() == empty, "a large floor out of reach draws nothing");
    }

    // Remembered between sessions
    const std::wstring path = L"minimap_test.dat";
    check(map.save(path), "saved");
    minimap::Map again(world);
    check(again.load(path), "loaded");
    again.set_area(7);
    check(again.wall_count() == walls && again.floor_count() == floors, "the same walls and floors after loading");
    DeleteFileW(path.c_str());

    // A picture to look at: every corner and size
    Image picture(960, 540);
    picture.draw(ground);
    minimap::Style small = style;
    small.corner = minimap::Corner::TopRight;
    small.size = 0.20f;
    picture.draw(map.build(960, 540, small, view_at(3, 9, -60, 0)));
    check(picture.write("minimap_test.ppm"), "picture written to minimap_test.ppm");

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
