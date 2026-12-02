#include "ini.hpp"

#include <cwchar>
#include <cstdlib>
#include <cmath>

std::wstring trim(const std::wstring& s)
{
    const wchar_t* spaces = L" \t\r\n";
    const auto first = s.find_first_not_of(spaces);
    if (first == std::wstring::npos)
        return {};
    const auto last = s.find_last_not_of(spaces);
    return s.substr(first, last - first + 1);
}

std::string narrow(const std::wstring& s)
{
    if (s.empty())
        return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), size, nullptr, nullptr);
    return out;
}

Ini::Ini(std::wstring path) : path_(std::move(path)) {}

bool Ini::exists() const
{
    return GetFileAttributesW(path_.c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::wstring Ini::text(const wchar_t* section, const wchar_t* key) const
{
    wchar_t buffer[1024] = {};
    GetPrivateProfileStringW(section, key, L"", buffer, static_cast<DWORD>(std::size(buffer)), path_.c_str());
    std::wstring value = buffer;
    const auto comment = value.find(L';');
    if (comment != std::wstring::npos)
        value.erase(comment);
    return trim(value);
}

int Ini::integer(const wchar_t* section, const wchar_t* key, int fallback, int lo, int hi) const
{
    const auto value = text(section, key);
    if (value.empty())
        return fallback;
    wchar_t* end = nullptr;
    const long parsed = std::wcstol(value.c_str(), &end, 0);
    if (!end || *end != L'\0')
    {
        problems_.push_back(std::wstring(section) + L"." + key);
        return fallback;
    }
    if (parsed < lo || parsed > hi)
    {
        problems_.push_back(std::wstring(section) + L"." + key);
        return parsed < lo ? lo : hi;
    }
    return static_cast<int>(parsed);
}

float Ini::number(const wchar_t* section, const wchar_t* key, float fallback, float lo, float hi) const
{
    const auto value = text(section, key);
    if (value.empty())
        return fallback;
    wchar_t* end = nullptr;
    const float parsed = std::wcstof(value.c_str(), &end);
    if (!end || *end != L'\0' || !std::isfinite(parsed))
    {
        problems_.push_back(std::wstring(section) + L"." + key);
        return fallback;
    }
    if (parsed < lo || parsed > hi)
    {
        problems_.push_back(std::wstring(section) + L"." + key);
        return parsed < lo ? lo : hi;
    }
    return parsed;
}

bool Ini::flag(const wchar_t* section, const wchar_t* key, bool fallback) const
{
    return integer(section, key, fallback ? 1 : 0, 0, 1) != 0;
}

std::vector<int> Ini::integers(const wchar_t* section, const wchar_t* key) const
{
    std::vector<int> out;
    const auto value = text(section, key);
    size_t start = 0;
    while (start <= value.size())
    {
        auto comma = value.find(L',', start);
        if (comma == std::wstring::npos)
            comma = value.size();
        const auto item = trim(value.substr(start, comma - start));
        if (!item.empty())
        {
            wchar_t* end = nullptr;
            const long parsed = std::wcstol(item.c_str(), &end, 0);
            if (end && *end == L'\0')
                out.push_back(static_cast<int>(parsed));
            else
                problems_.push_back(std::wstring(section) + L"." + key + L" (" + item + L")");
        }
        start = comma + 1;
    }
    return out;
}
