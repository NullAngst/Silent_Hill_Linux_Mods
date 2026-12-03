// Restored audio from files the player supplies (never shipped with the mod):
// the Lisa and TV scene audio cut from the PC release, and the beta sound
// after the final boss. See restored_audio.cpp.
#pragma once

#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

#include "config.hpp"

namespace sh3::restored
{
    void install(const Settings& s);

    // From the DirectSound hooks in fixes.cpp
    bool wants_sound_hooks();
    void device_created(IDirectSound8* device);
    void prepare_buffer(DSBUFFERDESC& desc);    // adds volume control to the game's buffers
    void buffer_created(IDirectSoundBuffer* buffer);
}
