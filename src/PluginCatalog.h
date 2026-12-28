#pragma once

#include <algorithm>
#include <string_view>

struct CatalogPlugin
{
    std::wstring_view id, category;
    bool enabledByDefault = false;
};

inline constexpr CatalogPlugin bundledPlugins[]{
    { L"applications", L"launch", true },
    { L"packaged-apps", L"launch", true },
    { L"steam", L"launch" },
    { L"wegame", L"launch" },
    { L"files", L"tools" },
    { L"calculator", L"tools" },
    { L"translation", L"web" },
    { L"web", L"web" },
    { L"header-status", L"interface" }
};

inline std::wstring_view PluginCategory(std::wstring_view id)
{
    const auto plugin = std::ranges::find(bundledPlugins, id, &CatalogPlugin::id);
    return plugin != std::end(bundledPlugins) ? plugin->category : L"other";
}
