// Room names for the log, and the exclusion list from sh2_ots.ini.
#pragma once

#include <cstdint>
#include <vector>

namespace ots
{
    // SH2EE's R_* name for a room ID, or "unknown".
    const char* room_name(uint32_t id);

    class RoomList
    {
    public:
        void set(const std::vector<int>& ids);
        bool contains(uint32_t id) const;
        size_t size() const { return count_; }

    private:
        bool excluded_[256] = {};
        size_t count_ = 0;
    };
}
