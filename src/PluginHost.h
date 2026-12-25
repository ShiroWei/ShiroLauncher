#pragma once

#include "PluginApi.h"
#include "Settings.h"

#include <memory>
#include <stop_token>

struct DeleteIcon
{
    void operator()(HICON icon) const { DestroyIcon(icon); }
};
using ResultIcon = std::unique_ptr<std::remove_pointer_t<HICON>, DeleteIcon>;

struct SearchResult
{
    std::wstring title, subtitle, value, copyText;
    PluginAction action{};
    const PluginDescriptor* plugin{};
    ResultIcon icon;
    int shellIcon = -1;
    unsigned rank{};
    std::wstring iconText;
    COLORREF iconColor{};
};

struct PluginResults
{
    std::vector<SearchResult> items;
    std::wstring status;
};

class PluginHost
{
public:
    PluginHost();
    std::vector<PluginInfo> List() const;
    const PluginDescriptor* Match(std::wstring_view& text, const Settings& settings, bool& ambiguous) const;
    PluginResults Query(const PluginDescriptor* selected, bool explicitQuery, const std::wstring& text,
        const Settings& settings, std::stop_token stop) const;
    int RunWindow(HINSTANCE instance, std::wstring_view command, const Settings& settings) const;

private:
    struct ReleaseModule { void operator()(HMODULE module) const { FreeLibrary(module); } };
    struct Module
    {
        std::unique_ptr<std::remove_pointer_t<HMODULE>, ReleaseModule> library;
        const PluginDescriptor* descriptor;
    };
    std::vector<Module> modules_;
};

inline constexpr std::wstring_view pluginWindowArgument = L"--plugin-window=";
bool StartPluginWindow(const PluginDescriptor& plugin, const std::wstring& value);
