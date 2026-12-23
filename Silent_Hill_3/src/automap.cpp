// The minimap's view of Silent Hill 3's collision. Our own work.
//
// The game keeps two kinds of collision, and its wall query (the one the
// shoulder camera uses) walks both:
//
//   - Map blocks: up to 16 slots of loaded collision files. Each block holds
//     four groups of polygons, each with 16 cells of index lists (-1 ends a
//     list). Polygons are 0x50-byte records: byte 1 says triangle (0) or
//     quad (1), corners at +0x10, +0x20, +0x30 and +0x40 (x, y, z, w). These
//     are remembered: they are the rooms.
//   - Scripted lists: rebuilt every frame by room code, for doors, barriers
//     and event pieces that come and go. Records are the same; byte 0 = 0
//     ends a list. These are drawn live and never remembered.
//
// The blocks are read when what is loaded changes (and every few seconds),
// once it has been steady for half a second, and only during free play, so
// a room half loaded or a cutscene's set never lands on the map.

#include "automap.hpp"

#include <windows.h>

#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_set>

#include "display.hpp"
#include "foreground.hpp"
#include "log.hpp"
#include "minimap.hpp"
#include "ots.hpp"
#include "pattern.hpp"
#include "photo.hpp"

namespace sh3
{
    namespace
    {
        constexpr float UnitsPerMetre = 500.0f;
        constexpr int BlockGroups = 4;
        constexpr int CellsPerGroup = 16;
        constexpr size_t RecordSize = 0x50;
        constexpr int SetStride = 0x84;     // count, then 32 list pointers
        constexpr int ListsPerSet = 32;

        Settings settings;
        minimap::Style style;
        std::unique_ptr<minimap::Map> map;
        std::wstring savePath;

        int32_t* room = nullptr;
        int32_t* blocksLoaded = nullptr;
        uint8_t** blockSlots = nullptr;
        int blockCount = 0;
        int32_t* listSelector = nullptr;
        uint8_t* listSets = nullptr;
        int16_t* stageEnds = nullptr;      // room numbers where each stage ends (the table + 2)

        bool shown = true;
        bool keyWasDown = false;
        uint64_t signature = 0;
        double signatureSince = 0.0;
        bool scanned = false;           // the blocks loaded now have been read
        double playSince = -1.0;        // free play without a break since then; -1 = not in free play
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

        // Memory we may read: committed and not a guard page. One region is
        // remembered, for this frame only: the game frees rooms it leaves
        uintptr_t regionStart = 0, regionEnd = 0;

        bool readable(const void* p, size_t size)
        {
            const uintptr_t a = reinterpret_cast<uintptr_t>(p);
            if (a >= regionStart && a + size <= regionEnd)
                return true;
            MEMORY_BASIC_INFORMATION info;
            if (!p || !VirtualQuery(p, &info, sizeof(info)) || info.State != MEM_COMMIT)
                return false;
            const DWORD bad = PAGE_NOACCESS | PAGE_GUARD;
            if (info.Protect & bad)
                return false;
            regionStart = reinterpret_cast<uintptr_t>(info.BaseAddress);
            regionEnd = regionStart + info.RegionSize;
            return a + size <= regionEnd;
        }

        int area_now()
        {
            if (!room || !stageEnds)
                return 0;
            const int r = *room;
            for (int s = 0; s <= 0x27; ++s)
            {
                if (r < stageEnds[s])
                    return s;
            }
            return 0;
        }

        // A record's corners, if it looks like one
        int corners_of(const uint8_t* record, const float* out[4])
        {
            if (!readable(record, RecordSize))
                return 0;
            const uint8_t kind = record[1];
            if (kind > 1)
                return 0;
            const int n = kind ? 4 : 3;
            for (int i = 0; i < n; ++i)
                out[i] = reinterpret_cast<const float*>(record + 0x10 + 0x10 * i);
            return n;
        }

        uint64_t loaded_signature()
        {
            uint64_t h = 0xCBF29CE484222325ull;
            auto mix = [&](uint64_t v) { h = (h ^ v) * 0x100000001B3ull; };
            mix(blocksLoaded ? static_cast<uint32_t>(*blocksLoaded) : 0);
            for (int i = 0; i < blockCount; ++i)
            {
                uint8_t* b = blockSlots[i];
                mix(reinterpret_cast<uintptr_t>(b));
                if (b && readable(b + 0x1C, 4))
                    mix(*reinterpret_cast<uint32_t*>(b + 0x1C));
            }
            mix(static_cast<uint32_t>(area_now()));
            return h;
        }

        // Every polygon in the loaded map blocks, into the remembered map
        void scan_blocks()
        {
            if (!blocksLoaded || !*blocksLoaded)
                return;
            size_t polygons = 0;
            const size_t wallsBefore = map->wall_count(), floorsBefore = map->floor_count();
            for (int slot = 0; slot < blockCount; ++slot)
            {
                uint8_t* block = blockSlots[slot];
                if (!block || !readable(block, 0x170) || *reinterpret_cast<int32_t*>(block + 0x1C) != 0)
                    continue;
                for (int g = 0; g < BlockGroups; ++g)
                {
                    const uint32_t arrayOffset = *reinterpret_cast<uint32_t*>(block + 0x160 + 4 * g);
                    if (!arrayOffset)
                        continue;
                    const uint8_t* records = block + arrayOffset;
                    std::unordered_set<int32_t> seen;
                    for (int cell = 0; cell < CellsPerGroup; ++cell)
                    {
                        const uint32_t listOffset = *reinterpret_cast<uint32_t*>(block + 0x20 + 0x40 * g + 4 * cell);
                        if (!listOffset)
                            continue;
                        const int32_t* list = reinterpret_cast<const int32_t*>(block + listOffset);
                        for (int i = 0; i < 200000; ++i)
                        {
                            if (!readable(list + i, 4))
                                break;
                            const int32_t index = list[i];
                            if (index < 0 || index > 1000000)
                                break;
                            if (!seen.insert(index).second)
                                continue;
                            const float* c[4];
                            const int n = corners_of(records + RecordSize * index, c);
                            if (n)
                            {
                                map->add_polygon(c, n);
                                ++polygons;
                            }
                        }
                    }
                }
            }
            logfile::debug_line("Minimap: read the map blocks, %u polygons", static_cast<unsigned>(polygons));
            if (map->wall_count() != wallsBefore || map->floor_count() != floorsBefore)
            {
                logfile::line("Minimap: area %d, %u polygons loaded, the area now has %u walls and %u floor pieces", map->area(),
                    static_cast<unsigned>(polygons), static_cast<unsigned>(map->wall_count()), static_cast<unsigned>(map->floor_count()));
            }
        }

        // The pieces room code adds this frame
        void read_scripted()
        {
            map->begin_live();
            if (!listSelector || !listSets)
                return;
            const int set = *listSelector == 0 ? 1 : 0;    // the set the wall query reads
            const uint8_t* base = listSets + SetStride * set;
            const int count = *reinterpret_cast<const int32_t*>(base);
            if (count <= 0 || count > ListsPerSet)
                return;
            for (int l = 0; l < count; ++l)
            {
                const uint8_t* list = *reinterpret_cast<uint8_t* const*>(base + 4 + 4 * l);
                for (int i = 0; i < 4096; ++i)
                {
                    const uint8_t* record = list + RecordSize * i;
                    if (!readable(record, RecordSize) || record[0] == 0)
                        break;
                    const float* c[4];
                    if (const int n = corners_of(record, c))
                        map->add_live_polygon(c, n);
                }
            }
        }

        // Logs anything the minimap does that holds up a frame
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
            regionStart = regionEnd = 0;
            if (toggled())
            {
                shown = !shown;
                logfile::line("Minimap: %s", shown ? "shown" : "hidden");
            }
            const double t = now();
            if (!camera_link::in_free_play() || photo_open())
            {
                if (playSince >= 0.0)
                    logfile::debug_line("Minimap: paused (%s)", photo_open() ? "photo mode" : "not in free play");
                playSince = -1.0;
                return;
            }
            if (playSince < 0.0)
            {
                playSince = t;
                logfile::debug_line("Minimap: free play, room %d", room ? *room : -1);
            }

            const int area = area_now();
            if (area != lastArea)
            {
                if (settings.minimapRemember && map->dirty())
                    timed("saving the map", [] { map->save(savePath); });
                map->set_area(area);
                logfile::debug_line("Minimap: area %d (room %d), %u walls and %u floor pieces remembered", area, room ? *room : -1,
                    static_cast<unsigned>(map->wall_count()), static_cast<unsigned>(map->floor_count()));
                lastArea = area;
                lastSave = t;
            }

            // Read the blocks once what is loaded has been steady for half a
            // second and play has run for a second: never on the frames a
            // cutscene, a menu or loading starts or ends
            const uint64_t sig = loaded_signature();
            if (sig != signature)
            {
                signature = sig;
                signatureSince = t;
                scanned = false;
            }
            if (!scanned && t - signatureSince > 0.5 && t - playSince > 1.0)
            {
                timed("reading the rooms", [] { scan_blocks(); });
                scanned = true;
            }
            read_scripted();

            if (settings.minimapRemember && map->dirty() && t - lastSave > 10.0 && t - playSince > 1.0)
            {
                timed("saving the map", [] { map->save(savePath); });
                lastSave = t;
            }
        }

        void draw(IDirect3DDevice8* device)
        {
            if (!shown || playSince < 0.0 || photo_open() || !camera_link::in_free_play())
                return;
            const float* p = camera_link::player();
            const float* m = camera_link::game_matrix();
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
            v.facingX = std::sin(p[5]);
            v.facingZ = std::cos(p[5]);
            const auto& st = display::get();
            map->draw(device, st.backBufferWidth, st.backBufferHeight, style, v);
        }

        template<class T>
        T* pointer_at(const uint8_t* at)
        {
            uint32_t value;
            std::memcpy(&value, at, sizeof(value));
            return reinterpret_cast<T*>(static_cast<uintptr_t>(value));
        }

        // The first match, when every match is the same code (the game has copies)
        uint8_t* find_first(const pattern::Section& text, const char* name, const char* bytes)
        {
            const auto hits = pattern::find_all(text, pattern::parse(bytes));
            if (hits.empty())
            {
                logfile::line("  %-15s NOT FOUND", name);
                return nullptr;
            }
            logfile::line("  %-15s %p (%u copies)", name, static_cast<void*>(hits[0]), static_cast<unsigned>(hits.size()));
            return hits[0];
        }
    }

    void install_minimap(const Settings& s, const Addresses& a)
    {
        settings = s;
        if (!s.minimap)
        {
            logfile::line("Minimap: off");
            return;
        }
        if (!camera_link::available())
        {
            logfile::line("Minimap: NOT AVAILABLE, it needs the camera's lookups (see above)");
            return;
        }
        const pattern::Section text = pattern::section(nullptr, ".text");
        logfile::line("Minimap lookups:");
        // Lists the enabled map blocks: mov eax,[loaded] ... mov edx,slots ... cmp edx,slots end
        if (uint8_t* p = find_first(text, "MapBlocks", "A1 ? ? ? ? 53 33 DB 33 C9 3B C3 74 2A BA ? ? ? ? 8B 02 3B C3 74 14 39 58 1C 75 0F 89 04 CD ? ? ? ? 88 1C CD ? ? ? ? 41 83 C2 04 81 FA"))
        {
            blocksLoaded = pointer_at<int32_t>(p + 1);
            blockSlots = pointer_at<uint8_t*>(p + 0xF);
            uint8_t** end = pointer_at<uint8_t*>(p + 0x32);
            blockCount = static_cast<int>(end - blockSlots);
            if (blockCount <= 0 || blockCount > 64)
                blockSlots = nullptr, blockCount = 0;
        }
        // The scripted lists, from the start of the wall query's walk over them
        if (uint8_t* p = find_first(text, "ScriptedLists", "83 EC 34 8B 15 ? ? ? ? 33 C0 85 D2 0F 94 C0 55 8B 6C 24 3C C7 44 24 08 00 00 00 00 69 C0 84 00 00 00 8B 88"))
        {
            listSelector = pointer_at<int32_t>(p + 5);
            listSets = pointer_at<uint8_t>(p + 0x25);
        }
        // Room number to stage
        if (uint8_t* p = find_first(text, "RoomStage", "8B 4C 24 04 33 C0 EB 08 8D A4 24 00 00 00 00 90 0F BF 14 45 ? ? ? ? 3B CA 7C 08 40 83 F8 27 7E EE 33 C0 C3"))
            stageEnds = pointer_at<int16_t>(p + 0x14);
        room = a.room;
        if (!blockSlots)
        {
            logfile::line("Minimap: NOT AVAILABLE, the map blocks were not found");
            return;
        }

        minimap::World world;
        world.unitsPerMetre = UnitsPerMetre;
        world.yDown = true;
        map = std::make_unique<minimap::Map>(world);
        style.corner = static_cast<minimap::Corner>(s.minimapCorner);
        style.size = s.minimapSize;
        style.range = s.minimapRange;
        style.opacity = s.minimapOpacity;

        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        savePath = exe;
        savePath = savePath.substr(0, savePath.find_last_of(L"\\/") + 1) + L"sh3_linux_minimap.dat";
        if (s.minimapRemember)
            map->load(savePath);

        display::on_present().push_back(&every_frame);
        display::on_overlay().push_back(&draw);
        logfile::line("Minimap: on, %s, %.0f%% of the screen's height, %.0f m to the edge, %s", minimap::corner_name(style.corner),
            style.size * 100.0f, style.range, s.minimapRemember ? "remembering rooms in sh3_linux_minimap.dat" : "not remembering rooms");
    }
}
