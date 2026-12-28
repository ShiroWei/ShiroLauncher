#include "HeaderStatus.h"
#include "Drawing.h"

namespace
{
void Text(HDC dc, const wchar_t* text, RECT bounds, int height, int weight, COLORREF color,
    bool rightAligned = true)
{
    if (!*text)
        return;
    const auto font = CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    const auto previous = font ? SelectObject(dc, font) : nullptr;
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &bounds, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS |
        (rightAligned ? DT_RIGHT : DT_LEFT));
    if (font)
    {
        SelectObject(dc, previous);
        DeleteObject(font);
    }
}

}

void DrawHeaderStatus(HDC dc, int left, int right, int dpi, BYTE opacity, COLORREF background,
    const Palette& palette, const HeaderFrame& frame)
{
    if (opacity == 0 || left >= right)
        return;
    const auto dip = [dpi](int value) { return MulDiv(value, dpi, 96); };
    const int percent = MulDiv(opacity, 100, 255);
    const auto fade = [background, percent](COLORREF color) { return Drawing::Mix(background, color, percent); };
    const auto text = fade(palette.searchText);
    const auto secondary = fade(palette.subtitle);
    const auto& primary = frame.rows[0];
    const auto& detail = frame.rows[1];
    const bool twoRows = *detail.label || *detail.value;
    SetBkMode(dc, TRANSPARENT);
    if (!*primary.label && !*detail.label && primary.progress < 0 && detail.progress < 0)
    {
        const int top = twoRows ? 9 : 19;
        Text(dc, primary.value, { left, dip(top), right, dip(top + 26) }, dip(19), FW_SEMIBOLD, text);
        Text(dc, detail.value, { left, dip(35), right, dip(54) }, dip(11), FW_NORMAL, secondary);
        return;
    }
    const auto maxChars = static_cast<int>(std::max(primary.progress >= 0 ? wcslen(primary.value) : 0u,
        detail.progress >= 0 ? wcslen(detail.value) : 0u));
    const int valueWidth = std::min(dip(std::clamp(maxChars * 6 + 8, 37, 86)), (right - left) * 2 / 3);
    const int labelWidth = dip(32);
    const int barWidth = right - valueWidth - left - labelWidth - dip(8);
    const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    for (int i = 0; i < (twoRows ? 2 : 1); ++i)
    {
        const auto& row = frame.rows[i];
        const int y = dip(twoRows ? 14 + 19 * i : 23);
        Text(dc, row.label, { left, y, left + labelWidth, y + dip(17) }, dip(10), FW_SEMIBOLD, secondary, false);
        if (barWidth > dip(10) && row.progress >= 0)
        {
            RECT bar{ left + labelWidth, y + dip(7), left + labelWidth + barWidth, y + dip(10) };
            SetDCBrushColor(dc, Drawing::Mix(background, palette.text, percent / 5));
            FillRect(dc, &bar, brush);
            bar.right = bar.left + MulDiv(barWidth, row.progress, 100);
            SetDCBrushColor(dc, fade(palette.accent));
            FillRect(dc, &bar, brush);
        }
        const int valueLeft = row.progress >= 0 ? right - valueWidth : left + labelWidth + dip(4);
        Text(dc, row.value, { valueLeft, y, right, y + dip(17) }, dip(11), FW_NORMAL, text);
    }
}
