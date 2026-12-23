#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>

namespace Drawing
{
class Session
{
public:
    Session()
    {
        const Gdiplus::GdiplusStartupInput input;
        Gdiplus::GdiplusStartup(&token_, &input, nullptr);
    }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    ~Session()
    {
        if (token_)
            Gdiplus::GdiplusShutdown(token_);
    }

private:
    ULONG_PTR token_{};
};

inline Gdiplus::Color Color(COLORREF color)
{
    return Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
}

inline void RoundedRect(HDC dc, const RECT& rect, COLORREF fill, COLORREF border, int diameter)
{
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    if (width <= 1 || height <= 1)
        return;
    const auto x = static_cast<float>(rect.left) + 0.5f;
    const auto y = static_cast<float>(rect.top) + 0.5f;
    const auto w = static_cast<float>(width - 1);
    const auto h = static_cast<float>(height - 1);
    const auto d = static_cast<float>(std::min({ diameter, width - 1, height - 1 }));
    Gdiplus::Graphics graphics(dc);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush brush(Color(fill));
    Gdiplus::Pen pen(Color(border));
    if (d > 0)
    {
        Gdiplus::GraphicsPath path;
        path.AddArc(x, y, d, d, 180.f, 90.f);
        path.AddArc(x + w - d, y, d, d, 270.f, 90.f);
        path.AddArc(x + w - d, y + h - d, d, d, 0.f, 90.f);
        path.AddArc(x, y + h - d, d, d, 90.f, 90.f);
        path.CloseFigure();
        graphics.FillPath(&brush, &path);
        if (fill != border)
            graphics.DrawPath(&pen, &path);
    }
    else
    {
        graphics.FillRectangle(&brush, rect.left, rect.top, width, height);
        if (fill != border)
            graphics.DrawRectangle(&pen, x, y, w, h);
    }
}
}
