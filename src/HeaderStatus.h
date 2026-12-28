#pragma once

#include "HeaderProviderApi.h"
#include "Settings.h"

void DrawHeaderStatus(HDC dc, int left, int right, int dpi, BYTE opacity, COLORREF background,
    const Palette& palette, const HeaderFrame& frame);
