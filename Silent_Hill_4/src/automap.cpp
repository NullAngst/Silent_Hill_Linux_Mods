// The minimap's view of Silent Hill 4's collision. Our own work, from static
// RE on the GOG v7 exe (see RE_NOTES.md).
//
// The game loads one collision file at a time (0x561A20 takes it; magic
// 0xFF11). In it:
//
//   - A box tree at file + [file + 4]: each node has its box (min at + 0,
//     max at + 0x10), a polygon list at + 0x20 (count, then an offset from
//     the list to the polygons) and [+ 0x0C] children, whose offsets from the
//     node follow at + 0x28. The wall query walks this tree when the file has
//     no plane tree, so it holds the level's polygons either way.
//   - Polygons are rows of 16 bytes, one per corner (x, y, z, then bytes);
//     the corner count is the byte at + 0x0C of the first row, and the next
//     polygon follows the last corner.
//   - Eight more polygon lists (count, offset) are added and removed by the
//     game for things that come and go; these are drawn live, never kept.
//
// The file is read once it has been in place for half a second of free play.
// Areas are told apart by a hash of the file's own bytes, so the same room
// gets the same area in every session.

#include "automap.hpp"

#include <windows.h>

#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "display.hpp"
#include "foreground.hpp"
#include "log.hpp"
#include "minimap.hpp"
#include "pattern.hpp"
#include "photo.hpp"

namespace sh4
{
    namespace
    {
        constexpr float UnitsPerMetre = 200.0f;
        constexpr int DynamicLists = 8;
        constexpr int MaxCorners = 16;

        Settings settings;
        Game game;
        minimap::Style style;
        std::unique_ptr<minimap::Map> map;
        std::wstring savePath;

        uint8_t** collisionFile = nullptr;  // the file
        uint8_t** boxTree = nullptr;        // its box tree
        uint8_t* dynamicLists = nullptr;    // 8 x (count, offset)

        bool shown = true;
        bool keyWasDown = false;
        uint64_t loaded = 0;                // what loaded_signature() said last frame
        double fileSince = 0.0;
        bool scanned = false;
        double playSince = -1.0;
        double lastSave = 0.0;
        int lastArea = -1;

        double now()
        {
            static LARGE_INTEGER frequency{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            return double(t.QuadPart) / double(frequency.QuadPart);
        }

        bool readable(const void* p, size_t size)
        {
            return pattern::readable(p, size);
        }

        bool in_free_play()
        {
            return game.character && *game.character && game.gameMode && *game.gameMode == 0 && game.sceneFlags &&
                !(*game.sceneFlags & 1) && game.sceneFlag2 && !*game.sceneFlag2 && game.gameOver && !*game.gameOver;
        }

        // The area a collision file is: a hash of its header, the box tree's
        // root (whose box spans the whole level) and the root's first polygons.
        // All of it lies inside the file, so the same room hashes the same in
        // every session.
        int area_of(const uint8_t* file, const uint8_t* root)
        {
            uint32_t h = 2166136261u;
            auto mix = [&](const uint8_t* p, size_t n)
            {
                for (size_t i = 0; i < n && readable(p + i, 1); ++i)
                    h = (h ^ p[i]) * 16777619u;
            };
            mix(file, 16);
            if (root && readable(root, 0x28))
            {
                mix(root, 0x20);
                int32_t count, offset;
                std::memcpy(&count, root + 0x20, 4);
                std::memcpy(&offset, root + 0x24, 4);
                if (count > 0)
                    mix(root + 0x20 + offset, 256);
            }
            return static_cast<int>(h & 0x7FFFFFFF);
        }

        // Which file is in place: where it is and how it and its box tree start.
        // The next room's file can land on the last one's address, so the
        // address alone does not tell them apart. 0 = no file.
        uint64_t loaded_signature(const uint8_t* file, const uint8_t* root)
        {
            if (!file)
                return 0;
            uint64_t h = 0xCBF29CE484222325ull;
            auto mix = [&](const void* p, size_t n)
            {
                for (size_t i = 0; i < n; ++i)
                    h = (h ^ static_cast<const uint8_t*>(p)[i]) * 0x100000001B3ull;
            };
            mix(&file, sizeof(file));
            mix(&root, sizeof(root));
            if (readable(file, 16))
                mix(file, 16);
            if (root && readable(root, 0x28))
                mix(root, 0x28);
            return h;
        }

        // One polygon list: count polygons from list + offset. live = this frame only.
        size_t read_list(const uint8_t* list, bool live)
        {
            if (!readable(list, 8))
                return 0;
            int32_t count, offset;
            std::memcpy(&count, list, 4);
            std::memcpy(&offset, list + 4, 4);
            if (count <= 0 || count > 200000)
                return 0;
            const uint8_t* polygon = list + offset;
            size_t added = 0;
            for (int i = 0; i < count; ++i)
            {
                if (!readable(polygon, 16))
                    break;
                const int corners = polygon[0x0C];
                if (corners < 3 || corners > MaxCorners || !readable(polygon, size_t(corners) * 16))
                    break;
                const float* c[MaxCorners];
                for (int k = 0; k < corners; ++k)
                    c[k] = reinterpret_cast<const float*>(polygon + 16 * k);
                // A fan of triangles, or the polygon itself when it has 3 or 4 corners
                if (corners <= 4)
                {
                    live ? map->add_live_polygon(c, corners) : map->add_polygon(c, corners);
                }
                else
                {
                    for (int k = 1; k + 1 < corners; ++k)
                    {
                        const float* tri[3] = { c[0], c[k], c[k + 1] };
                        live ? map->add_live_polygon(tri, 3) : map->add_polygon(tri, 3);
                    }
                }
                ++added;
                polygon += size_t(corners) * 16;
            }
            return added;
        }

        // Every polygon in the box tree, depth first; nodes seen once
        size_t read_tree(const uint8_t* root)
        {
            size_t polygons = 0, nodes = 0;
            std::vector<const uint8_t*> stack{ root };
            while (!stack.empty() && nodes < 100000)
            {
                const uint8_t* node = stack.back();
                stack.pop_back();
                if (!readable(node, 0x28))
                    continue;
                ++nodes;
                polygons += read_list(node + 0x20, false);
                int32_t children;
                std::memcpy(&children, node + 0x0C, 4);
                if (children <= 0 || children > 64 || !readable(node + 0x28, size_t(children) * 4))
                    continue;
                for (int i = 0; i < children; ++i)
                {
                    int32_t offset;
                    std::memcpy(&offset, node + 0x28 + 4 * i, 4);
                    if (offset > 0)     // children always follow their parent; this also rules out loops
                        stack.push_back(node + offset);
                }
            }
            logfile::debug_line("Minimap: box tree has %u nodes, %u polygons", static_cast<unsigned>(nodes), static_cast<unsigned>(polygons));
            return polygons;
        }

        void scan()
        {
            const uint8_t* root = *boxTree;
            if (!root)
                return;
            const size_t wallsBefore = map->wall_count(), floorsBefore = map->floor_count();
            const size_t polygons = read_tree(root);
            if (map->wall_count() != wallsBefore || map->floor_count() != floorsBefore)
            {
                logfile::line("Minimap: area %08X, %u polygons loaded, the area now has %u walls and %u floor pieces", map->area(),
                    static_cast<unsigned>(polygons), static_cast<unsigned>(map->wall_count()), static_cast<unsigned>(map->floor_count()));
            }
        }

        void read_dynamic()
        {
            map->begin_live();
            if (!dynamicLists)
                return;
            for (int i = 0; i < DynamicLists; ++i)
                read_list(dynamicLists + 8 * i, true);
        }

        template<class F>
        void timed(const char* what, F work)
        {
            const double start = now();
            work();
            const double ms = (now() - start) * 1000.0;
            if (ms > 4.0)
                logfile::line("Minimap: %s took %.1f ms", what, ms);
            else
                logfile::debug_line("Minimap: %s took %.2f ms", what, ms);
        }

        bool toggled()
        {
            const bool down = (GetAsyncKeyState(settings.minimapKey) & 0x8000) != 0;
            const bool edge = down && !keyWasDown && game_in_front();
            keyWasDown = down;
            return edge;
        }

        void every_frame()
        {
            if (toggled())
            {
                shown = !shown;
                logfile::line("Minimap: %s", shown ? "shown" : "hidden");
            }
            const double t = now();
            if (!in_free_play() || photo_open())
            {
                if (playSince >= 0.0)
                    logfile::debug_line("Minimap: paused (%s)", photo_open() ? "photo mode" : "not in free play");
                playSince = -1.0;
                return;
            }
            if (playSince < 0.0)
            {
                playSince = t;
                logfile::debug_line("Minimap: free play");
            }

            const uint8_t* file = *collisionFile;
            if (const uint64_t signature = loaded_signature(file, *boxTree); signature != loaded)
            {
                loaded = signature;
                fileSince = t;
                scanned = false;
                logfile::debug_line("Minimap: collision file %p", static_cast<const void*>(file));
            }
            if (!file)
                return;
            if (!scanned && t - fileSince > 0.5 && t - playSince > 1.0)
            {
                const int area = area_of(file, *boxTree);
                if (area != lastArea)
                {
                    if (settings.minimapRemember && map->dirty())
                        timed("saving the map", [] { map->save(savePath); });
                    map->set_area(area);
                    lastArea = area;
                    lastSave = t;
                    logfile::debug_line("Minimap: area %08X", area);
                }
                timed("reading the rooms", [] { scan(); });
                scanned = true;
            }
            read_dynamic();

            if (settings.minimapRemember && map->dirty() && t - lastSave > 10.0 && t - playSince > 1.0)
            {
                timed("saving the map", [] { map->save(savePath); });
                lastSave = t;
            }
        }

        void draw(IDirect3DDevice8* device)
        {
            if (!shown || playSince < 0.0 || !scanned || photo_open() || !in_free_play())
                return;
            const float* p = reinterpret_cast<const float*>(game.playerStatus);
            const float* m = game.cameraMatrix;
            if (!p || !m)
                return;
            minimap::View v;
            v.x = p[0];
            v.y = p[1];
            v.z = p[2];
            const float rl = std::sqrt(m[0] * m[0] + m[2] * m[2]);
            const float fl = std::sqrt(m[8] * m[8] + m[10] * m[10]);
            if (rl < 0.001f || fl < 0.001f)
                return;
            v.rightX = m[0] / rl;
            v.rightZ = m[2] / rl;
            v.forwardX = m[8] / fl;
            v.forwardZ = m[10] / fl;
            float yaw;
            std::memcpy(&yaw, game.playerStatus + 0x84, sizeof(yaw));
            v.facingX = std::sin(yaw);
            v.facingZ = std::cos(yaw);
            const auto& st = display::get();
            map->draw(device, st.width, st.height, style, v);
        }

        template<class T>
        T* pointer_at(const uint8_t* at)
        {
            uint32_t value;
            std::memcpy(&value, at, sizeof(value));
            return reinterpret_cast<T*>(static_cast<uintptr_t>(value));
        }

        uint8_t* find(const pattern::Section& text, const char* name, const char* bytes)
        {
            uint8_t* hit = pattern::find_unique(text, pattern::parse(bytes));
            logfile::line("  %-15s %s", name, hit ? "found" : "NOT FOUND");
            return hit;
        }
    }

    void install_minimap(const Settings& s, const Game& g)
    {
        settings = s;
        game = g;
        if (!s.minimap)
        {
            logfile::line("Minimap: off");
            return;
        }
        const pattern::Section text = pattern::section(nullptr, ".text");
        logfile::line("Minimap lookups:");
        // Takes a collision file: checks the 0xFF11 magic, then stores the file and its box tree
        if (uint8_t* p = find(text, "CollisionFile", "8B 44 24 04 33 C9 3B C1 74 07 66 81 38 11 FF 74 0D 89 0D ? ? ? ? 89 0D ? ? ? ? C3 A3 ? ? ? ? 8B 50 04 03 D0 89 15"))
        {
            collisionFile = pointer_at<uint8_t*>(p + 0x13);
            boxTree = pointer_at<uint8_t*>(p + 0x19);
        }
        // Finds a free one of the eight extra polygon lists
        if (uint8_t* p = find(text, "CollisionLists", "33 C0 B9 ? ? ? ? EB 07 8D A4 24 00 00 00 00 33 D2 81 F9 ? ? ? ? 0F 9C C2 4A 23 D1 83 3A 00"))
            dynamicLists = pointer_at<uint8_t>(p + 3);
        if (!collisionFile || !boxTree || !g.playerStatus || !g.cameraMatrix || !g.gameMode || !g.sceneFlags || !g.sceneFlag2 ||
            !g.gameOver || !g.character)
        {
            logfile::line("Minimap: NOT AVAILABLE, the collision or the game state was not found");
            return;
        }
        if (!dynamicLists)
            logfile::line("Minimap: the extra polygon lists were not found, so things that come and go are not drawn");

        minimap::World world;
        world.unitsPerMetre = UnitsPerMetre;
        world.yDown = true;
        map = std::make_unique<minimap::Map>(world);
        style.corner = static_cast<minimap::Corner>(s.minimapCorner);
        style.size = s.minimapSize;
        style.range = s.minimapRange;
        style.opacity = s.minimapOpacity;

        savePath = logfile::game_folder() + L"sh4_linux_minimap.dat";
        if (s.minimapRemember)
            map->load(savePath);

        display::on_present().push_back(&every_frame);
        display::on_overlay().push_back(&draw);
        logfile::line("Minimap: on, %s, %.0f%% of the screen's height, %.0f m to the edge, %s", minimap::corner_name(style.corner),
            style.size * 100.0f, style.range, s.minimapRemember ? "remembering rooms in sh4_linux_minimap.dat" : "not remembering rooms");
    }
}
