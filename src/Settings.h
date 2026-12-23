#pragma once

#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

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
    std::wstring theme = L"Light";
    bool hideOnBlur = true;
    bool clearOnHide = true;
    bool showIcons = true;
};

std::filesystem::path ThemesFolder();
std::vector<std::wstring> ListThemes();
Palette LauncherPalette(const std::wstring& theme);
Settings LoadSettings();
bool SaveSettings(const Settings& settings);

bool EditLauncherSettings(HWND owner, Settings& settings);
