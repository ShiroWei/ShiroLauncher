#pragma once

#include <windows.h>

#include <filesystem>
#include <functional>
#include <string>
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
    std::wstring deepSeekKey;
};

std::filesystem::path ThemesFolder();
std::vector<std::wstring> ListThemes();
Palette LauncherPalette(const std::wstring& theme);
Settings LoadSettings();
bool SaveSettings(const Settings& settings);

bool EditLauncherSettings(HWND owner, const Settings& settings,
    const std::function<const wchar_t*(const Settings&)>& apply);
