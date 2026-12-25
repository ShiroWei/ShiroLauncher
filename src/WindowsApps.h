#pragma once

#include <filesystem>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

struct WebApp;

struct WindowsApp
{
    std::wstring name;
    std::filesystem::path shortcut;
    std::wstring pinyin;
    std::wstring pinyinInitials;
    const WebApp* web{};
    std::wstring appId;
};

std::vector<WindowsApp> IndexWindowsApps(std::stop_token stop);
std::vector<std::size_t> SearchWindowsApps(const std::vector<WindowsApp>& apps, std::wstring_view query);
