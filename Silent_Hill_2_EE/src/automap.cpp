// The minimap's view of Silent Hill 2's collision. Our own work.
//
// SH2 runs on the same engine as SH3, and its collision is laid out the same
// way (static RE on v1.0, see RE_NOTES.md):
//
//   - Map pieces: 8 slots, each with a pointer per piece kind and a byte of
//     "loaded" bits; kind 3 is collision. A collision piece holds groups of
//     polygons, each with 16 cells of index lists (-1 ends a list), and an
//     array offset per group at + 0x160. Polygons are 0x50-byte records: byte
//     1 says triangle (0) or quad (1), the type at + 8, corners at + 0x10,
//     + 0x20, + 0x30 and + 0x40. Groups 0 to 3 use these records (0 is the
//     floor, 1 and 2 walls); group 4 holds something else and is skipped.
//     These are remembered: they are the rooms.
//   - Scripted lists: rebuilt by room code, for doors and blockers that come
//     and go. Same records; byte 0 = 0 ends a list. Drawn live, never kept.
//
// Type 0x0C is skipped, as every query of the game's skips it.
//
// Areas: SH2 has no stage table like SH3's, so rooms are grouped by the name
// SH2EE gives them (all of the east apartments, the hospital, the otherworld
// hospital and so on), and the outdoor town is one area. Each area is its own
// layer on the map, so buildings that share coordinates never overlap.

#include "automap.hpp"

#include <windows.h>

#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_set>

#include "addresses.hpp"
#include "display.hpp"
#include "foreground.hpp"
#include "log.hpp"
#include "minimap.hpp"
#include "ots.hpp"
#include "pattern.hpp"
#include "rooms.hpp"

namespace sh2
{
    namespace
    {
        constexpr int Slots = 8;
        constexpr int SlotStride = 0x1C;
        constexpr int CollisionKind = 3;
        constexpr int RecordGroups = 4;
        constexpr int CellsPerGroup = 16;
        constexpr size_t RecordSize = 0x50;
        constexpr uint32_t TypeSkipped = 0x0C;
        constexpr int SetStride = 0x84;
        constexpr int ListsPerSet = 32;

        ots::Settings settings;
        minimap::Style style;
        std::unique_ptr<minimap::Map> map;
        std::wstring savePath;

        uint8_t* slots = nullptr;
        int32_t* loaded = nullptr;
        uint8_t* listSets = nullptr;
        int32_t* listSelector = nullptr;

        bool shown = true;
        bool keyWasDown = false;
        uint64_t signature = 0;
        double signatureSince = 0.0;
        bool scanned = false;
        double playSince = -1.0;
        double lastSave = 0.0;
        int lastArea = -1;
        uint32_t lastRoom = 0xFFFFFFFF;
        bool photoOpen = false;

        double now()
        {
            static LARGE_INTEGER frequency{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            return double(t.QuadPart) / double(frequency.QuadPart);
        }

        // Rooms that share a map, by the start of SH2EE's names for them.
        // Longer names first, so the otherworld hospital is not the hospital.
        struct Group
        {
            const char* prefix;
            int area;
        };
        const Group groups[] =
        {
            { "R_HSP_ALT_", 2 }, { "R_HSP_", 1 },
            { "R_HTL_ALT_", 4 }, { "R_HTL_", 3 },
            { "R_APT_E_", 5 }, { "R_APT_W_", 6 },
            { "R_PS_", 7 }, { "R_LAB_", 8 }, { "R_MAN_", 9 },
            { "R_HIST_SOC_", 10 }, { "R_STRANGE_AREA_", 11 }, { "R_HOLE_RM_", 11 }, { "R_BUG_RM", 11 },
            { "R_EDI_BOSS_", 12 }, { "R_BOWL_", 13 }, { "R_HEAVENS_NIGHT_", 14 },
            { "R_END_", 15 }, { "R_FINAL_BOSS_RM", 15 },
            { "R_OBSV_DECK", 20 }, { "R_FOREST_CEMETERY", 20 }, { "R_TOWN_", 20 },
        };

        int area_of(uint32_t room)
        {
            const char* name = ots::room_name(room);
            for (const auto& g : groups)
            {
                if (std::strncmp(name, g.prefix, std::strlen(g.prefix)) == 0)
                    return g.area;
            }
            return 0x100 + static_cast<int>(room);     // a room of its own
        }

        uint8_t* collision_piece(int slot)
        {
            uint8_t* base = slots + SlotStride * slot;
            if (!pattern::readable(base, SlotStride))
                return nullptr;
            if (!(base[0x10] & (1u << CollisionKind)))
                return nullptr;
            uint8_t* piece = *reinterpret_cast<uint8_t**>(base + 4 * CollisionKind);
            if (!piece || !pattern::readable(piece, 0x174) || *reinterpret_cast<int32_t*>(piece + 0x1C) != 0)
                return nullptr;
            return piece;
        }

        int corners_of(const uint8_t* record, const float* out[4])
        {
            if (!pattern::readable(record, RecordSize))
                return 0;
            const uint8_t kind = record[1];
            if (kind > 1)
                return 0;
            uint32_t type;
            std::memcpy(&type, record + 8, sizeof(type));
            if (type == TypeSkipped)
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
            mix(loaded ? static_cast<uint32_t>(*loaded) : 0);
            for (int i = 0; i < Slots; ++i)
                mix(reinterpret_cast<uintptr_t>(collision_piece(i)));
            mix(static_cast<uint32_t>(lastArea));
            return h;
        }

        void scan_pieces()
        {
            if (!loaded || !*loaded)
                return;
            size_t polygons = 0, pieces = 0;
            const size_t wallsBefore = map->wall_count(), floorsBefore = map->floor_count();
            for (int slot = 0; slot < Slots; ++slot)
            {
                uint8_t* piece = collision_piece(slot);
                if (!piece)
                    continue;
                ++pieces;
                for (int g = 0; g < RecordGroups; ++g)
                {
                    const uint32_t arrayOffset = *reinterpret_cast<uint32_t*>(piece + 0x160 + 4 * g);
                    if (!arrayOffset)
                        continue;
                    const uint8_t* records = piece + arrayOffset;
                    std::unordered_set<int32_t> seen;
                    for (int cell = 0; cell < CellsPerGroup; ++cell)
                    {
                        const uint32_t listOffset = *reinterpret_cast<uint32_t*>(piece + 0x20 + 0x40 * g + 4 * cell);
                        if (!listOffset)
                            continue;
                        const int32_t* list = reinterpret_cast<const int32_t*>(piece + listOffset);
                        for (int i = 0; i < 200000; ++i)
                        {
                            if (!pattern::readable(list + i, 4))
                                break;
                            const int32_t index = list[i];
                            if (index < 0 || index > 1000000)
                                break;
                            if (!seen.insert(index).second)
                                continue;
                            const float* c[4];
                            if (const int n = corners_of(records + RecordSize * index, c))
                            {
                                map->add_polygon(c, n);
                                ++polygons;
                            }
                        }
                    }
                }
            }
            logfile::debug_line("Minimap: read %u collision pieces, %u polygons", static_cast<unsigned>(pieces), static_cast<unsigned>(polygons));
            if (map->wall_count() != wallsBefore || map->floor_count() != floorsBefore)
            {
                logfile::line("Minimap: area %d, %u polygons loaded, the area now has %u walls and %u floor pieces", map->area(),
                    static_cast<unsigned>(polygons), static_cast<unsigned>(map->wall_count()), static_cast<unsigned>(map->floor_count()));
            }
        }

        void read_scripted()
        {
            map->begin_live();
            if (!listSelector || !listSets)
                return;
            const int set = *listSelector == 0 ? 1 : 0;    // the set the queries read
            const uint8_t* base = listSets + SetStride * set;
            if (!pattern::readable(base, SetStride))
                return;
            const int count = *reinterpret_cast<const int32_t*>(base);
            if (count <= 0 || count > ListsPerSet)
                return;
            for (int l = 0; l < count; ++l)
            {
                const uint8_t* list = *reinterpret_cast<uint8_t* const*>(base + 4 + 4 * l);
                for (int i = 0; i < 4096; ++i)
                {
                    const uint8_t* record = list + RecordSize * i;
                    if (!pattern::readable(record, RecordSize) || record[0] == 0)
                        break;
                    const float* c[4];
                    if (const int n = corners_of(record, c))
                        map->add_live_polygon(c, n);
                }
            }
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
            if (!ots::in_free_play() || photoOpen)
            {
                if (playSince >= 0.0)
                    logfile::debug_line("Minimap: paused (%s)", photoOpen ? "photo mode" : "not in free play");
                playSince = -1.0;
                return;
            }
            if (playSince < 0.0)
            {
                playSince = t;
                logfile::debug_line("Minimap: free play");
            }

            const uint32_t room = *sh2::ptr<uint32_t>(Id::RoomId);
            const int area = area_of(room);
            if (room != lastRoom)
            {
                logfile::debug_line("Minimap: room 0x%02X %s is area %d", room, ots::room_name(room), area);
                lastRoom = room;
            }
            if (area != lastArea)
            {
                if (settings.minimapRemember && map->dirty())
                    timed("saving the map", [] { map->save(savePath); });
                map->set_area(area);
                lastArea = area;
                lastSave = t;
            }

            const uint64_t sig = loaded_signature();
            if (sig != signature)
            {
                signature = sig;
                signatureSince = t;
                scanned = false;
            }
            if (!scanned && t - signatureSince > 0.5 && t - playSince > 1.0)
            {
                timed("reading the rooms", [] { scan_pieces(); });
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
            if (!shown || playSince < 0.0 || photoOpen || !ots::in_free_play())
                return;
            const float* p = sh2::ptr<float>(Id::JamesPosX);
            const float* m = sh2::ptr<float>(Id::ViewMatrix);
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
            const float yaw = sh2::has(Id::JamesYaw) ? *sh2::ptr<float>(Id::JamesYaw) : 0.0f;
            v.facingX = std::sin(yaw);
            v.facingZ = std::cos(yaw);
            const auto& st = display::get();
            map->draw(device, st.width, st.height, style, v);
        }
    }

    void minimap_photo_open(bool open)
    {
        photoOpen = open;
    }

    void install_minimap(const ots::Settings& s)
    {
        settings = s;
        if (!s.minimap)
        {
            logfile::line("Minimap: off");
            return;
        }
        if (!has(Id::MapSlots) || !has(Id::MapLoaded) || !has(Id::RoomId) || !has(Id::JamesPosX) || !has(Id::ViewMatrix))
        {
            logfile::line("Minimap: NOT AVAILABLE, the map pieces, room, James or the camera were not found (see above)");
            return;
        }
        slots = ptr<uint8_t>(Id::MapSlots);
        loaded = ptr<int32_t>(Id::MapLoaded);
        listSets = ptr<uint8_t>(Id::ScriptedLists);
        listSelector = ptr<int32_t>(Id::ScriptedSelector);
        if (!listSets || !listSelector)
            logfile::line("Minimap: the scripted lists were not found, so doors and blockers that come and go are not drawn");

        minimap::World world;
        world.unitsPerMetre = UnitsPerMetre;
        world.yDown = true;
        map = std::make_unique<minimap::Map>(world);
        style.corner = static_cast<minimap::Corner>(s.minimapCorner);
        style.size = s.minimapSize;
        style.range = s.minimapRange;
        style.opacity = s.minimapOpacity;

        savePath = logfile::game_folder() + L"sh2_ots_minimap.dat";
        if (s.minimapRemember)
            map->load(savePath);

        display::on_present().push_back(&every_frame);
        display::on_overlay().push_back(&draw);
        logfile::line("Minimap: on, %s, %.0f%% of the screen's height, %.0f m to the edge, %s", minimap::corner_name(style.corner),
            style.size * 100.0f, style.range, s.minimapRemember ? "remembering rooms in sh2_ots_minimap.dat" : "not remembering rooms");
    }
}
