// The over-the-shoulder camera for Silent Hill 3: sh2_ots's camera, driven
// through the places in the game SilentHill3.FusionFix's modern camera uses.
#pragma once

#include <utility>

#include "addresses.hpp"
#include "camera.hpp"
#include "config.hpp"

namespace sh3
{
    // Queues the hooks for hook::apply() and writes the mid-function patches.
    void install_camera(const Settings& s, const Addresses& a);

    // What the photo mode borrows from the camera: the game's camera matrix,
    // projection, collision, mouse and input. Usable once install_camera ran.
    namespace camera_link
    {
        bool available();
        // Called at the end of the game's camera update each frame; true
        // means photo mode set the camera and the shoulder camera sits out.
        void set_frame_callback(bool (*frame)());
        bool tail_ran();                    // since the last call
        float* player();
        const float* game_matrix();         // rows right, down, forward, eye
        void set_matrix(const float* world);
        float projection();
        void set_projection(float distance);
        float free_fraction(const ots::Vec3& from, const ots::Vec3& to);
        std::pair<long, long> take_mouse();
        long take_wheel();
        void block_game_input(bool block);
        void release_camera();              // the shoulder camera hands the view back
        bool can_open();                    // no pause, cutscene or event
        // can_open(), and Heather's own update ran in the last quarter second:
        // the title menu, its attract movie and loading keep a player in memory
        // but never update her
        bool in_free_play();
    }
}
