#include "minimap.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <utility>

#include "log.hpp"

namespace minimap
{
    namespace
    {
        constexpr float Pi = 3.14159265358979f;
        constexpr int RimSides = 64;
        constexpr float FadeFrom = 0.8f;                // of the radius: from here to the rim things fade out
        constexpr uint32_t FileMagic = 0x4D4D4853;     // "SHMM"
        constexpr uint32_t FileVersion = 1;

        struct Point
        {
            float x, y;     // screen pixels
            float a;        // alpha 0..1 before the edge fade
        };

        std::wstring lower(std::wstring s)
        {
            for (auto& c : s)
                c = static_cast<wchar_t>(towlower(c));
            return s;
        }

        uint64_t mix(uint64_t h, int32_t v)
        {
            h ^= static_cast<uint32_t>(v);
            h *= 0x100000001B3ull;
            return h;
        }

        int32_t quantise(float v, float step) { return static_cast<int32_t>(std::lround(v / step)); }

        // The same wall or floor piece gives the same key, whichever way round it comes
        uint64_t wall_key(float x0, float z0, float x1, float z1, float bottom, float top, float step)
        {
            int32_t q[4] = { quantise(x0, step), quantise(z0, step), quantise(x1, step), quantise(z1, step) };
            if (q[0] > q[2] || (q[0] == q[2] && q[1] > q[3]))
                std::swap(q[0], q[2]), std::swap(q[1], q[3]);
            uint64_t h = 0xCBF29CE484222325ull;
            for (int32_t value : q)
                h = mix(h, value);
            h = mix(h, quantise(bottom, 0.1f));
            return mix(h, quantise(top, 0.1f));
        }

        uint64_t floor_key(const float* x, const float* z, float height, float step)
        {
            std::pair<int32_t, int32_t> q[3];
            for (int i = 0; i < 3; ++i)
                q[i] = { quantise(x[i], step), quantise(z[i], step) };
            std::sort(q, q + 3);
            uint64_t h = 0x84222325CBF29CE4ull;
            for (const auto& xz : q)
                h = mix(mix(h, xz.first), xz.second);
            return mix(h, quantise(height, 0.1f));
        }

        // What gets drawn this frame, built on the CPU and sent in one go
        class Batch
        {
        public:
            Batch(float cx, float cy, float radius) : cx_(cx), cy_(cy), r_(radius)
            {
                for (int i = 0; i < RimSides; ++i)
                {
                    const float t = 2.0f * Pi * i / RimSides;
                    rim_[i] = { cx + std::cos(t) * radius, cy + std::sin(t) * radius, 0.0f };
                }
                inner_ = radius * std::cos(Pi / RimSides);
            }

            // A convex polygon in screen space, clipped to the disc, faded at the rim
            void polygon(const Point* points, int count, int r, int g, int b, float alpha)
            {
                for (int i = 1; i + 1 < count; ++i)
                    piece(points[0], points[i], points[i + 1], r, g, b, alpha, 0);
            }

            // A line of the given width
            void line(float x0, float y0, float x1, float y1, float width, int r, int g, int b, float alpha)
            {
                const float dx = x1 - x0, dy = y1 - y0;
                const float length = std::sqrt(dx * dx + dy * dy);
                if (length < 0.01f)
                    return;
                const float nx = -dy / length * width * 0.5f, ny = dx / length * width * 0.5f;
                const Point quad[4] = { { x0 + nx, y0 + ny, 1 }, { x1 + nx, y1 + ny, 1 }, { x1 - nx, y1 - ny, 1 }, { x0 - nx, y0 - ny, 1 } };
                polygon(quad, 4, r, g, b, alpha);
            }

            // Unclipped, unfaded: the disc, the rim, the arrow
            void raw_triangle(const Point& a, const Point& b, const Point& c, int r, int g, int bl, float alpha)
            {
                for (const Point* p : { &a, &b, &c })
                    vertices_.push_back({ p->x, p->y, 0.0f, 1.0f, colour(r, g, bl, alpha * p->a) });
            }

            const Point* rim() const { return rim_; }
            std::vector<Vertex> take() { return std::move(vertices_); }

        private:
            float distance(float x, float y) const { return std::sqrt((x - cx_) * (x - cx_) + (y - cy_) * (y - cy_)); }

            // One triangle. The fade is only worked out at corners, so a long piece
            // reaching the fading part is halved until its corners sit close enough
            // together: whole, it would take its fade from corners on or past the
            // rim and disappear, however much of it runs through the middle
            void piece(const Point& p0, const Point& p1, const Point& p2, int r, int g, int b, float alpha, int depth)
            {
                const Point t[3] = { p0, p1, p2 };
                if (!reaches_disc(t))
                    return;
                float farthest = 0.0f, longest = 0.0f;
                int edge = 0;
                for (int i = 0; i < 3; ++i)
                {
                    const Point& u = t[i];
                    const Point& v = t[(i + 1) % 3];
                    farthest = std::max(farthest, distance(u.x, u.y));
                    const float dx = v.x - u.x, dy = v.y - u.y;
                    const float length = std::sqrt(dx * dx + dy * dy);
                    if (length > longest)
                        longest = length, edge = i;
                }
                if (farthest <= r_ * FadeFrom)
                {
                    fan(t, 3, r, g, b, alpha);
                    return;
                }
                if (longest > r_ * 0.2f && depth < 48)
                {
                    const Point& u = t[edge];
                    const Point& v = t[(edge + 1) % 3];
                    const Point& w = t[(edge + 2) % 3];
                    const Point middle{ (u.x + v.x) * 0.5f, (u.y + v.y) * 0.5f, (u.a + v.a) * 0.5f };
                    piece(u, middle, w, r, g, b, alpha, depth + 1);
                    piece(middle, v, w, r, g, b, alpha, depth + 1);
                    return;
                }
                if (farthest <= inner_)
                    fan(t, 3, r, g, b, alpha);
                else
                    clip(t, r, g, b, alpha);
            }

            // Sutherland-Hodgman against the rim, for a piece small enough to cross only a few of its sides
            void clip(const Point (&t)[3], int r, int g, int b, float alpha)
            {
                Point a[32], bb[32];
                int n = 3;
                std::copy(t, t + n, a);
                Point* in = a;
                Point* out = bb;
                for (int e = 0; e < RimSides && n > 0; ++e)
                {
                    const Point& p0 = rim_[e];
                    const Point& p1 = rim_[(e + 1) % RimSides];
                    // Inside is the side the centre is on
                    auto side = [&](const Point& p) { return (p1.x - p0.x) * (p.y - p0.y) - (p1.y - p0.y) * (p.x - p0.x); };
                    const float centreSide = side({ cx_, cy_, 0 });
                    int m = 0;
                    for (int i = 0; i < n && m < 30; ++i)
                    {
                        const Point& s = in[i];
                        const Point& q = in[(i + 1) % n];
                        const float ds = side(s) * centreSide, dq = side(q) * centreSide;
                        if (ds >= 0)
                            out[m++] = s;
                        if ((ds >= 0) != (dq >= 0))
                        {
                            const float k = ds / (ds - dq);
                            out[m++] = { s.x + (q.x - s.x) * k, s.y + (q.y - s.y) * k, s.a + (q.a - s.a) * k };
                        }
                    }
                    n = m;
                    std::swap(in, out);
                }
                if (n >= 3)
                    fan(in, n, r, g, b, alpha);
            }

            // An edge passing through the disc, or the whole disc inside the triangle
            bool reaches_disc(const Point (&t)[3]) const
            {
                int positive = 0, negative = 0;
                for (int i = 0; i < 3; ++i)
                {
                    const Point& a = t[i];
                    const Point& b = t[(i + 1) % 3];
                    const float dx = b.x - a.x, dy = b.y - a.y;
                    const float len2 = dx * dx + dy * dy;
                    float k = len2 > 0 ? ((cx_ - a.x) * dx + (cy_ - a.y) * dy) / len2 : 0.0f;
                    k = std::clamp(k, 0.0f, 1.0f);
                    if (distance(a.x + dx * k, a.y + dy * k) <= r_)
                        return true;
                    const float side = dx * (cy_ - a.y) - dy * (cx_ - a.x);
                    positive += side > 0;
                    negative += side < 0;
                }
                return positive == 3 || negative == 3;
            }

            D3DCOLOR colour(int r, int g, int b, float alpha) const
            {
                const int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
                return D3DCOLOR_ARGB(a, r, g, b);
            }

            // Fades to nothing from FadeFrom to the rim
            float fade(const Point& p) const
            {
                const float d = distance(p.x, p.y);
                return std::clamp((r_ - d) / (r_ * (1.0f - FadeFrom)), 0.0f, 1.0f);
            }

            void fan(const Point* p, int n, int r, int g, int b, float alpha)
            {
                for (int i = 1; i + 1 < n; ++i)
                {
                    for (const Point* q : { &p[0], &p[i], &p[i + 1] })
                        vertices_.push_back({ q->x, q->y, 0.0f, 1.0f, colour(r, g, b, alpha * q->a * fade(*q)) });
                }
            }

            float cx_, cy_, r_, inner_;
            Point rim_[RimSides];
            std::vector<Vertex> vertices_;
        };
    }

    bool corner_from_name(const std::wstring& name, Corner& out)
    {
        const std::wstring n = lower(name);
        if (n == L"topleft")
            out = Corner::TopLeft;
        else if (n == L"topright")
            out = Corner::TopRight;
        else if (n == L"bottomleft")
            out = Corner::BottomLeft;
        else if (n == L"bottomright")
            out = Corner::BottomRight;
        else
            return false;
        return true;
    }

    bool size_from_name(const std::wstring& name, float& out)
    {
        const std::wstring n = lower(name);
        if (n == L"small")
            out = 0.20f;
        else if (n == L"medium")
            out = 0.28f;
        else if (n == L"large")
            out = 0.38f;
        else
            return false;
        return true;
    }

    const char* corner_name(Corner c)
    {
        switch (c)
        {
            case Corner::TopLeft: return "top left";
            case Corner::TopRight: return "top right";
            case Corner::BottomLeft: return "bottom left";
            default: return "bottom right";
        }
    }

    Map::Map(World world) : world_(world) {}

    float Map::up(float y) const { return (world_.yDown ? -y : y) / world_.unitsPerMetre; }

    void Map::set_area(int area) { area_ = area; }

    void Map::add_polygon(const float* const* corners, int count)
    {
        if (area_ < 0)
            return;
        add(areas_[area_], corners, count, true);
    }

    void Map::add_live_polygon(const float* const* corners, int count) { add(live_, corners, count, false); }

    void Map::begin_live()
    {
        live_.walls.clear();
        live_.floors.clear();
    }

    void Map::add(Layer& layer, const float* const* p, int count, bool deduplicate)
    {
        if (count < 3 || count > 4)
            return;
        for (int i = 0; i < count; ++i)
        {
            if (!std::isfinite(p[i][0]) || !std::isfinite(p[i][1]) || !std::isfinite(p[i][2]) || std::fabs(p[i][0]) > 1e7f ||
                std::fabs(p[i][2]) > 1e7f)
                return;
        }
        // The normal from the diagonals (the two edges from corner 0 for a triangle)
        const float* a0 = p[0];
        const float* a1 = count == 4 ? p[2] : p[1];
        const float* b0 = count == 4 ? p[1] : p[0];
        const float* b1 = count == 4 ? p[3] : p[2];
        const float u[3] = { a1[0] - a0[0], a1[1] - a0[1], a1[2] - a0[2] };
        const float v[3] = { b1[0] - b0[0], b1[1] - b0[1], b1[2] - b0[2] };
        const float n[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (length <= 0.0f)
            return;
        const float upright = std::fabs(n[1]) / length;
        const float step = 0.05f * world_.unitsPerMetre;

        if (upright < 0.35f)
        {
            // A wall: its two corners farthest apart on the ground
            int ia = 0, ib = 1;
            float best = -1.0f;
            for (int i = 0; i < count; ++i)
            {
                for (int j = i + 1; j < count; ++j)
                {
                    const float dx = p[i][0] - p[j][0], dz = p[i][2] - p[j][2];
                    const float d = dx * dx + dz * dz;
                    if (d > best)
                        best = d, ia = i, ib = j;
                }
            }
            if (best < step * step)
                return;
            float bottom = up(p[0][1]), top = bottom;
            for (int i = 1; i < count; ++i)
            {
                bottom = std::min(bottom, up(p[i][1]));
                top = std::max(top, up(p[i][1]));
            }
            Wall w{ p[ia][0], p[ia][2], p[ib][0], p[ib][2], bottom, top };
            if (deduplicate)
            {
                if (!layer.wallKeys.insert(wall_key(w.x0, w.z0, w.x1, w.z1, bottom, top, step)).second)
                    return;
                dirty_ = true;
            }
            layer.walls.push_back(w);
            return;
        }

        // Floor, slope or stair: one or two triangles
        const int tris = count == 4 ? 2 : 1;
        for (int t = 0; t < tris; ++t)
        {
            const float* c[3] = { p[0], p[t + 1], p[t + 2] };
            Floor f{};
            for (int i = 0; i < 3; ++i)
            {
                f.x[i] = c[i][0];
                f.z[i] = c[i][2];
            }
            f.height = (up(c[0][1]) + up(c[1][1]) + up(c[2][1])) / 3.0f;
            if (deduplicate)
            {
                if (!layer.floorKeys.insert(floor_key(f.x, f.z, f.height, step)).second)
                    continue;
                dirty_ = true;
            }
            layer.floors.push_back(f);
        }
    }

    size_t Map::wall_count() const
    {
        auto it = areas_.find(area_);
        return it == areas_.end() ? 0 : it->second.walls.size();
    }

    size_t Map::floor_count() const
    {
        auto it = areas_.find(area_);
        return it == areas_.end() ? 0 : it->second.floors.size();
    }

    // ---- Kept between sessions ----

    bool Map::save(const std::wstring& path)
    {
        const std::wstring temp = path + L".tmp";
        FILE* f = _wfopen(temp.c_str(), L"wb");
        if (!f)
        {
            logfile::line("Minimap: could not write %ls", path.c_str());
            return false;
        }
        auto put = [&](const void* data, size_t size) { return std::fwrite(data, 1, size, f) == size; };
        bool ok = put(&FileMagic, 4) && put(&FileVersion, 4) && put(&world_.unitsPerMetre, 4);
        const uint32_t areaCount = static_cast<uint32_t>(areas_.size());
        ok = ok && put(&areaCount, 4);
        for (const auto& [id, layer] : areas_)
        {
            const int32_t area = id;
            const uint32_t walls = static_cast<uint32_t>(layer.walls.size()), floors = static_cast<uint32_t>(layer.floors.size());
            ok = ok && put(&area, 4) && put(&walls, 4) && put(&floors, 4);
            ok = ok && (layer.walls.empty() || put(layer.walls.data(), layer.walls.size() * sizeof(Wall)));
            ok = ok && (layer.floors.empty() || put(layer.floors.data(), layer.floors.size() * sizeof(Floor)));
        }
        ok = (std::fclose(f) == 0) && ok;
        if (!ok || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
        {
            DeleteFileW(temp.c_str());
            logfile::line("Minimap: could not write %ls", path.c_str());
            return false;
        }
        dirty_ = false;
        return true;
    }

    bool Map::load(const std::wstring& path)
    {
        FILE* f = _wfopen(path.c_str(), L"rb");
        if (!f)
            return false;
        auto get = [&](void* data, size_t size) { return std::fread(data, 1, size, f) == size; };
        uint32_t magic = 0, version = 0, areaCount = 0;
        float units = 0;
        bool ok = get(&magic, 4) && get(&version, 4) && get(&units, 4) && get(&areaCount, 4) && magic == FileMagic &&
            version == FileVersion && units == world_.unitsPerMetre && areaCount < 4096;
        std::unordered_map<int, Layer> loaded;
        size_t wallTotal = 0;
        for (uint32_t i = 0; ok && i < areaCount; ++i)
        {
            int32_t area = 0;
            uint32_t walls = 0, floors = 0;
            ok = get(&area, 4) && get(&walls, 4) && get(&floors, 4) && walls < 4000000 && floors < 4000000;
            if (!ok)
                break;
            Layer& layer = loaded[area];
            layer.walls.resize(walls);
            layer.floors.resize(floors);
            ok = (walls == 0 || get(layer.walls.data(), walls * sizeof(Wall))) && (floors == 0 || get(layer.floors.data(), floors * sizeof(Floor)));
            wallTotal += walls;
        }
        std::fclose(f);
        if (!ok)
        {
            logfile::line("Minimap: %ls is from another version or damaged; starting a new map", path.c_str());
            return false;
        }
        // The keys that stop the same piece being added twice
        const float step = 0.05f * world_.unitsPerMetre;
        for (auto& [id, layer] : loaded)
        {
            std::vector<Wall> walls;
            std::vector<Floor> floors;
            walls.swap(layer.walls);
            floors.swap(layer.floors);
            for (const Wall& w : walls)
            {
                if (layer.wallKeys.insert(wall_key(w.x0, w.z0, w.x1, w.z1, w.bottom, w.top, step)).second)
                    layer.walls.push_back(w);
            }
            for (const Floor& fl : floors)
            {
                if (layer.floorKeys.insert(floor_key(fl.x, fl.z, fl.height, step)).second)
                    layer.floors.push_back(fl);
            }
        }
        areas_.swap(loaded);
        dirty_ = false;
        logfile::line("Minimap: loaded %u area(s), %u walls, from %ls", areaCount, static_cast<unsigned>(wallTotal), path.c_str());
        return true;
    }

    // ---- Drawing ----

    std::vector<Vertex> Map::build(UINT width, UINT height, const Style& style, const View& view) const
    {
        if (!width || !height)
            return {};
        const float h = static_cast<float>(height), w = static_cast<float>(width);
        const float radius = style.size * h * 0.5f;
        const float margin = h * 0.035f;
        const bool left = style.corner == Corner::TopLeft || style.corner == Corner::BottomLeft;
        const bool top = style.corner == Corner::TopLeft || style.corner == Corner::TopRight;
        const float cx = left ? margin + radius : w - margin - radius;
        const float cy = top ? margin + radius : h - margin - radius;
        const float scale = radius / (style.range * world_.unitsPerMetre);
        const float reach = style.range * world_.unitsPerMetre * 1.5f;
        const float opacity = std::clamp(style.opacity, 0.0f, 1.0f);
        const float feet = up(view.y);
        const float line = std::max(1.5f, radius * 0.018f);

        auto to_screen = [&](float x, float z) -> Point
        {
            const float dx = x - view.x, dz = z - view.z;
            return { cx + (dx * view.rightX + dz * view.rightZ) * scale, cy - (dx * view.forwardX + dz * view.forwardZ) * scale, 1.0f };
        };
        auto near_enough = [&](float x, float z) { return std::fabs(x - view.x) < reach && std::fabs(z - view.z) < reach; };

        Batch b(cx, cy, radius);

        // The disc
        const Point centre{ cx, cy, 1.0f };
        const Point* rim = b.rim();
        for (int i = 0; i < RimSides; ++i)
        {
            const Point r0{ rim[i].x, rim[i].y, 1.0f }, r1{ rim[(i + 1) % RimSides].x, rim[(i + 1) % RimSides].y, 1.0f };
            b.raw_triangle(centre, r0, r1, 0, 0, 0, 0.55f * opacity);
        }

        auto draw_layer = [&](const Layer& layer, int r, int g, int bl)
        {
            for (const Floor& f : layer.floors)
            {
                if (std::fabs(f.height - feet) > 0.6f)
                    continue;
                // By its bounds, not its corners: a street's floor can be far bigger than the map
                const auto [xMin, xMax] = std::minmax({ f.x[0], f.x[1], f.x[2] });
                const auto [zMin, zMax] = std::minmax({ f.z[0], f.z[1], f.z[2] });
                if (xMin > view.x + reach || xMax < view.x - reach || zMin > view.z + reach || zMax < view.z - reach)
                    continue;
                const Point tri[3] = { to_screen(f.x[0], f.z[0]), to_screen(f.x[1], f.z[1]), to_screen(f.x[2], f.z[2]) };
                b.polygon(tri, 3, 120, 118, 112, 0.35f * opacity);
            }
            for (const Wall& wl : layer.walls)
            {
                if (wl.top < feet + 0.3f || wl.bottom > feet + 2.0f)
                    continue;
                if (!near_enough(wl.x0, wl.z0) && !near_enough(wl.x1, wl.z1))
                {
                    // A long wall can cross the disc with both ends far away
                    const float dx = wl.x1 - wl.x0, dz = wl.z1 - wl.z0;
                    const float len2 = dx * dx + dz * dz;
                    float t = len2 > 0 ? ((view.x - wl.x0) * dx + (view.z - wl.z0) * dz) / len2 : 0.0f;
                    t = std::clamp(t, 0.0f, 1.0f);
                    if (!near_enough(wl.x0 + dx * t, wl.z0 + dz * t))
                        continue;
                }
                const Point a = to_screen(wl.x0, wl.z0), c = to_screen(wl.x1, wl.z1);
                b.line(a.x, a.y, c.x, c.y, line, r, g, bl, 0.95f * opacity);
            }
        };

        auto it = areas_.find(area_);
        if (it != areas_.end())
            draw_layer(it->second, 222, 220, 212);
        draw_layer(live_, 239, 159, 39);        // pieces that come and go: doors, barriers

        // What the camera sees: a soft wedge straight up
        {
            const float length = radius * 0.6f;
            const float half = 32.0f * Pi / 180.0f;
            for (int i = 0; i < 8; ++i)
            {
                const float t0 = -half + 2.0f * half * i / 8.0f, t1 = -half + 2.0f * half * (i + 1) / 8.0f;
                const Point p0{ cx + std::sin(t0) * length, cy - std::cos(t0) * length, 0.0f };
                const Point p1{ cx + std::sin(t1) * length, cy - std::cos(t1) * length, 0.0f };
                b.raw_triangle(centre, p0, p1, 241, 239, 232, 0.14f * opacity);
            }
        }

        // The rim
        for (int i = 0; i < RimSides; ++i)
        {
            const Point& o0 = rim[i];
            const Point& o1 = rim[(i + 1) % RimSides];
            const float k = (radius - line) / radius;
            const Point i0{ cx + (o0.x - cx) * k, cy + (o0.y - cy) * k, 1.0f };
            const Point i1{ cx + (o1.x - cx) * k, cy + (o1.y - cy) * k, 1.0f };
            b.raw_triangle(o0, o1, i1, 136, 135, 128, 0.9f * opacity);
            b.raw_triangle(o0, i1, i0, 136, 135, 128, 0.9f * opacity);
        }

        // You: an arrow the way you face
        {
            float ax = view.facingX * view.rightX + view.facingZ * view.rightZ;
            float ay = -(view.facingX * view.forwardX + view.facingZ * view.forwardZ);
            const float len = std::sqrt(ax * ax + ay * ay);
            if (len > 0.0001f)
                ax /= len, ay /= len;
            else
                ax = 0, ay = -1;
            const float size = std::max(6.0f, radius * 0.09f);
            const float px = -ay, py = ax;
            const Point tip{ cx + ax * size, cy + ay * size, 1.0f };
            const Point back{ cx - ax * size * 0.35f, cy - ay * size * 0.35f, 1.0f };
            const Point leftWing{ cx - ax * size * 0.7f + px * size * 0.6f, cy - ay * size * 0.7f + py * size * 0.6f, 1.0f };
            const Point rightWing{ cx - ax * size * 0.7f - px * size * 0.6f, cy - ay * size * 0.7f - py * size * 0.6f, 1.0f };
            b.raw_triangle(tip, leftWing, back, 241, 239, 232, opacity);
            b.raw_triangle(tip, back, rightWing, 241, 239, 232, opacity);
        }

        return b.take();
    }

    void Map::draw(IDirect3DDevice8* device, UINT width, UINT height, const Style& style, const View& view) const
    {
        if (!device)
            return;
        const std::vector<Vertex> vertices = build(width, height, style, view);
        if (vertices.empty())
            return;
        // Draw over the frame, then put the game's state back
        DWORD saved = 0;
        if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &saved)))
            return;
        IDirect3DVertexBuffer8* stream = nullptr;
        IDirect3DIndexBuffer8* indices = nullptr;
        UINT stride = 0, base = 0;
        device->GetStreamSource(0, &stream, &stride);
        device->GetIndices(&indices, &base);
        device->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        device->SetPixelShader(0);
        device->SetTexture(0, nullptr);
        device->SetRenderState(D3DRS_ZENABLE, FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_LIGHTING, FALSE);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
        device->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, 0xF);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        constexpr size_t Chunk = 3 * 20000;
        for (size_t first = 0; first < vertices.size(); first += Chunk)
        {
            const UINT n = static_cast<UINT>(std::min(Chunk, vertices.size() - first));
            device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, n / 3, &vertices[first], sizeof(Vertex));
        }
        device->ApplyStateBlock(saved);
        device->SetStreamSource(0, stream, stride);
        device->SetIndices(indices, base);
        if (stream)
            stream->Release();
        if (indices)
            indices->Release();
        device->DeleteStateBlock(saved);
    }
}
