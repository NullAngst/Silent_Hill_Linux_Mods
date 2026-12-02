// INI reader on top of GetPrivateProfileStringW, which Wine implements well.
//
// GetPrivateProfileString returns everything after the = sign, comments
// included, so this strips a trailing "; comment" and surrounding spaces.
// Values out of range are clamped and the caller is told, so the plugin can
// log it.
#pragma once

#include <windows.h>
#include <string>
#include <vector>

class Ini
{
public:
    explicit Ini(std::wstring path);

    const std::wstring& path() const { return path_; }
    bool exists() const;

    // Raw value with the comment stripped. Empty when missing.
    std::wstring text(const wchar_t* section, const wchar_t* key) const;

    int integer(const wchar_t* section, const wchar_t* key, int fallback, int lo, int hi) const;
    float number(const wchar_t* section, const wchar_t* key, float fallback, float lo, float hi) const;
    bool flag(const wchar_t* section, const wchar_t* key, bool fallback) const;

    // Comma-separated integers. Accepts decimal or 0x-prefixed hex.
    std::vector<int> integers(const wchar_t* section, const wchar_t* key) const;

    // Names of keys whose value had to be clamped or replaced by the fallback.
    const std::vector<std::wstring>& problems() const { return problems_; }

private:
    std::wstring path_;
    mutable std::vector<std::wstring> problems_;
};

// Helpers shared by plugins
std::wstring trim(const std::wstring& s);
std::string narrow(const std::wstring& s);
