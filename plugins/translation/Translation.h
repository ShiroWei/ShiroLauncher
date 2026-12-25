#pragma once

#include "PluginApi.h"
#include <string>
#include <string_view>

std::wstring TranslateWithDeepSeek(std::wstring_view text, std::wstring_view target,
    const std::wstring& apiKey, PluginStop stop);
std::wstring TranslateWithMyMemory(std::wstring_view text, std::wstring_view target, PluginStop stop);
