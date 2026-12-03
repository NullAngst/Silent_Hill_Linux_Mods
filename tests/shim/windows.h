// Just enough of <windows.h> to build common/minimap.cpp on Linux for
// tests/minimap_test.cpp. Never used for the plugins.
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

using UINT = unsigned int;
using DWORD = uint32_t;
using BYTE = uint8_t;
using BOOL = int;
using HRESULT = long;
#define TRUE 1
#define FALSE 0
#define FAILED(hr) ((HRESULT)(hr) < 0)
#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define MOVEFILE_REPLACE_EXISTING 1

namespace shim
{
    inline std::string narrow(const wchar_t* w)
    {
        std::string s;
        for (; *w; ++w)
            s += static_cast<char>(*w);
        return s;
    }
}

inline FILE* _wfopen(const wchar_t* path, const wchar_t* mode) { return std::fopen(shim::narrow(path).c_str(), shim::narrow(mode).c_str()); }
inline BOOL MoveFileExW(const wchar_t* from, const wchar_t* to, DWORD) { return std::rename(shim::narrow(from).c_str(), shim::narrow(to).c_str()) == 0; }
inline BOOL DeleteFileW(const wchar_t* path) { return std::remove(shim::narrow(path).c_str()) == 0; }
