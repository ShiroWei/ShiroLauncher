#pragma once

#include "Settings.h"

#include <span>

struct ResultMenuItem
{
    UINT id;
    const wchar_t* label;
    wchar_t icon;
    bool startsGroup = false;
};

struct ResultMenuHotkey
{
    WPARAM id{};
    UINT action{};
};

UINT ShowResultMenu(HWND owner, POINT anchor, std::span<const ResultMenuItem> items, const Palette& palette,
    ResultMenuHotkey hotkey = {});
