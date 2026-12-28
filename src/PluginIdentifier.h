#pragma once

#include <algorithm>
#include <string_view>

inline bool IsPluginIdentifier(std::wstring_view text)
{
    return !text.empty() && text.size() <= 64 && std::ranges::all_of(text, [](wchar_t c) {
        return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-';
    });
}

inline bool IsPluginOption(std::wstring_view text)
{
    return !text.empty() && text.size() <= 64 && std::ranges::all_of(text, [](wchar_t c) {
        return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
            (c >= L'0' && c <= L'9') || c == L'-';
    });
}
