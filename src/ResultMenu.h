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

struct ResultMenuOptions
{
    WPARAM hotkeyId{};
    UINT hotkeyAction{};
    bool topmost{};
};

UINT ShowResultMenu(HWND owner, POINT anchor, std::span<const ResultMenuItem> items, const Palette& palette,
    ResultMenuOptions options = {});
