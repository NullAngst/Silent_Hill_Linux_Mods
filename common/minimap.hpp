// The minimap: an outline of the rooms around you, drawn from the game's own
// collision. Our own work, shared by the games.
//
// Each game reads its collision polygons and hands them here, in world
// coordinates. Upright polygons become walls, flat ones floor. What a game
// hands over while you are in an area is remembered for that area, so rooms
// you have been in stay on the map; the "live" layer is for pieces that come
// and go (doors and blockers the game adds each frame) and is never kept.
//
// The map is drawn over the finished frame in a corner: you in the middle,
// the map turning with the camera so what the camera faces is always up.
// Only what is near your own height is drawn, so floors above and below do
// not pile on top of each other.
#pragma once

#include <windows.h>
#include <d3d8.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace minimap
{
    enum class Corner { TopLeft, TopRight, BottomLeft, BottomRight };

    struct Style
    {
        Corner corner = Corner::BottomLeft;
        float size = 0.26f;     // diameter as a share of the screen's height
        float range = 10.0f;    // metres from the middle to the edge
        float opacity = 0.85f;  // 0 to 1
    };

    // "BottomLeft" and so on, case ignored. False for an unknown name.
    bool corner_from_name(const std::wstring& name, Corner& out);
    // "Small", "Medium", "Large", case ignored, to a share of the screen's height
    bool size_from_name(const std::wstring& name, float& out);
    const char* corner_name(Corner c);

    struct World
    {
        float unitsPerMetre = 1.0f;
        bool yDown = false;     // true when smaller y is higher up
    };

    // Where you are and which way the camera looks, in world coordinates
    struct View
    {
        float x = 0, y = 0, z = 0;          // your feet
        float rightX = 1, rightZ = 0;       // the camera's right, flat
        float forwardX = 0, forwardZ = 1;   // the camera's forward, flat
        float facingX = 0, facingZ = 1;     // which way you face, flat
    };

    // A pre-transformed, coloured vertex (D3DFVF_XYZRHW | D3DFVF_DIFFUSE)
    struct Vertex
    {
        float x, y, z, rhw;
        D3DCOLOR colour;
    };

    class Map
    {
    public:
        explicit Map(World world);

        // The area polygons are remembered under; the game's own number
        void set_area(int area);
        int area() const { return area_; }

        // A collision polygon of 3 or 4 corners, each x, y, z
        void add_polygon(const float* const* corners, int count);
        // The same, for the live layer, cleared by begin_live()
        void add_live_polygon(const float* const* corners, int count);
        void begin_live();

        // Remembered areas, kept between sessions. Both log what they did.
        bool load(const std::wstring& path);
        bool save(const std::wstring& path);
        bool dirty() const { return dirty_; }

        // The triangles to draw this frame, and drawing them over the frame
        std::vector<Vertex> build(UINT width, UINT height, const Style& style, const View& view) const;
        void draw(IDirect3DDevice8* device, UINT width, UINT height, const Style& style, const View& view) const;

        // For the log: walls and floor pieces in the current area
        size_t wall_count() const;
        size_t floor_count() const;

    private:
        struct Wall
        {
            float x0, z0, x1, z1;
            float bottom, top;      // metres up
        };
        struct Floor
        {
            float x[3], z[3];
            float height;           // metres up
        };
        struct Layer
        {
            std::vector<Wall> walls;
            std::vector<Floor> floors;
            std::unordered_set<uint64_t> wallKeys, floorKeys;
        };

        void add(Layer& layer, const float* const* corners, int count, bool deduplicate);
        float up(float y) const;

        World world_;
        int area_ = -1;
        std::unordered_map<int, Layer> areas_;
        Layer live_;
        bool dirty_ = false;
    };
}
