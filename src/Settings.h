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
    std::wstring defaultPrefix;
    bool hasHeader = false;
    bool hasSearch = true;
};

enum class SettingsSection
{
    Common = 0,
    Appearance,
    Launcher,
    Fonts,
    Plugins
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
    std::map<std::wstring, std::wstring, std::less<>> pluginPrefixes;
    std::map<std::wstring, std::map<std::wstring, bool, std::less<>>, std::less<>> pluginOptions;
    bool useMyMemory = false;
    bool animations = true;
    std::wstring uiFontFamily;
    int uiFontSize = 13;
    std::wstring headerProvider = L"header-status";

    std::wstring_view PluginPrefix(std::wstring_view id, std::wstring_view fallback) const;
    const std::wstring& PluginCredential(std::wstring_view id) const;
    bool PluginOption(std::wstring_view id, std::wstring_view key, bool fallback) const;
    bool PluginEnabled(std::wstring_view id) const;
};

std::filesystem::path ThemesFolder();
std::vector<std::wstring> ListThemes();
Palette LauncherPalette(const std::wstring& theme);
Settings LoadSettings();
bool SaveSettings(const Settings& settings);

std::wstring LauncherStartupCommand();
bool IsLauncherStartupRegistered();
bool SetLauncherStartup(bool enabled);
bool RepairLauncherStartup();

HWND OpenLauncherSettings(const Settings& settings, std::vector<PluginInfo> plugins,
    std::function<const wchar_t*(const Settings&)> apply);
void SelectLauncherSettingsPage(HWND dialog, int page);
void SelectLauncherSettingsTheme(HWND dialog, const std::wstring& theme);
bool HandleLauncherSettingsInput(HWND dialog, MSG& message);

HWND OpenNativeLauncherSettings(const Settings& settings, std::vector<PluginInfo> plugins,
    std::function<const wchar_t*(const Settings&)> apply);
void SelectNativeLauncherSettingsTheme(HWND dialog, const std::wstring& theme);
bool HandleNativeLauncherSettingsInput(HWND dialog, MSG& message);
