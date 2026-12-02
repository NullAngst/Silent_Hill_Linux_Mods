// Every place in sh3.exe the patch reads or changes, found by byte pattern so
// any build of the PC game with the same code works.
//
// Most patterns come from ThirteenAG's SilentHill3.FusionFix
// (WidescreenFixesPack, GPL-3.0), which mapped these parts of the game first;
// the mirror room check and the player motion state are our own. Each one was
// confirmed unique in the sh3.exe with SHA-256 a51f956b... (see RE_NOTES.md).
#pragma once

#include <cstdint>

namespace sh3
{
    struct Addresses
    {
        // System
        uint8_t* safeMode = nullptr;        // empties savedata\disp.ini at start, then warns
        uint8_t* windowStyle = nullptr;     // push 0x300: the white window edge
        uint8_t* pacing = nullptr;          // frame pacing that counted a frame late
        uint8_t* frameWait = nullptr;       // function: waits for the frame interval
        int32_t* frameTicks = nullptr;      // the interval it waits for, in 1/60 s ticks
        uint8_t* firstBoot = nullptr;       // first-boot flag write: logos, warning and opening movie
        uint8_t* sh2Reference = nullptr;    // function: whether new games get the SH2 references
        uint8_t* reverbCheck = nullptr;     // reverb setup result check
        uint8_t* partitionWait = nullptr;   // startup wait on the sound partition
        uint8_t* waveCacheWait = nullptr;   // startup wait on the wave cache
        uint8_t* audioAffinity = nullptr;   // pins the game thread to the first core
        uint8_t* registryRead = nullptr;    // reads the install paths from HKLM

        // Rooms
        int32_t* room = nullptr;            // current room number
        uint32_t mirrorRoom = 0;            // the Nightmare Hospital storeroom, from the game's own mirror check

        // Player
        uint8_t** player = nullptr;         // Heather's object: floats x, y, z at 0, yaw at 5
        int32_t* motionState = nullptr;     // what Heather is doing: walking, running, aiming...
    };

    // Finds everything and logs each line. Returns false only when something
    // the patch cannot run without is missing.
    bool resolve(Addresses& a);
}
