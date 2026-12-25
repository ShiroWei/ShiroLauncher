#pragma once

#include <windows.h>

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "Strings.h"

struct Palette
{
    bool dark;
    COLORREF background;
    COLORREF input;
    COLORREF line;
    COLORREF searchText;
    COLORREF accent;
    COLORREF results;
    COLORREF text;
    COLORREF selection;
    COLORREF selectedText;
    COLORREF selectionIndicator;
    COLORREF emptyText;
    COLORREF subtitle;
    COLORREF divider;
    COLORREF buttonText;
    COLORREF buttonPressed;
};

struct PluginInfo
{
    std::wstring id;
    std::array<std::wstring, 5> names;
    std::wstring version, author, date, credentialLabel;
};

struct Settings
{
    enum class Backdrop { Solid, Mica, Acrylic };

    std::wstring theme = L"Light";
    bool hideOnBlur = true;
    bool clearOnHide = true;
    bool showIcons = true;
    UINT hotkeyModifiers = MOD_ALT;
    UINT hotkeyKey = VK_SPACE;
    Backdrop backdrop = Backdrop::Solid;
    I18n::Language language = I18n::Language::English;
    std::map<std::wstring, std::wstring, std::less<>> pluginCredentials;
    std::vector<std::wstring> disabledPlugins;

    const std::wstring& PluginCredential(std::wstring_view id) const;
    bool PluginEnabled(std::wstring_view id) const;
};

std::filesystem::path ThemesFolder();
std::vector<std::wstring> ListThemes();
Palette LauncherPalette(const std::wstring& theme);
Settings LoadSettings();
bool SaveSettings(const Settings& settings);

bool EditLauncherSettings(HWND owner, const Settings& settings, const std::vector<PluginInfo>& plugins,
    const std::function<const wchar_t*(const Settings&)>& apply);
