#pragma once

#include <filesystem>
#include "PluginApi.h"
#include <string>
#include <string_view>
#include <vector>

struct WindowsApp
{
    std::wstring name;
    std::filesystem::path shortcut;
    std::wstring pinyin;
    std::wstring pinyinInitials;
    std::wstring appId;
};

std::vector<WindowsApp> IndexWindowsApps(PluginStop stop, bool packaged);
struct WindowsAppMatch
{
    std::size_t index;
    unsigned rank;
};

std::vector<WindowsAppMatch> SearchWindowsApps(const std::vector<WindowsApp>& apps, std::wstring_view query);
