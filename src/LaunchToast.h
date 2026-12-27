#pragma once

#include "Drawing.h"
#include "Settings.h"
#include "Strings.h"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>
#include <string_view>

// Small, non-activating progress toast used while an app is being started.
class LaunchToast
{
public:
    LaunchToast() = default;
    LaunchToast(const LaunchToast&) = delete;
    LaunchToast& operator=(const LaunchToast&) = delete;
    ~LaunchToast() { Destroy(); }

    bool Create(HINSTANCE instance)
    {
        if (window_)
            return true;
        WNDCLASSW type{};
        type.hInstance = instance;
        type.lpfnWndProc = WindowProc;
        type.lpszClassName = L"ShiroLauncher.LaunchToast";
        type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            return false;
        window_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_LAYERED,
            type.lpszClassName, L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, instance, this);
        if (!window_)
            return false;
        SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        SetLayeredWindowAttributes(window_, 0, 255, LWA_ALPHA);
        return true;
    }

    void Show(HWND anchor, const Settings& settings, const Palette& palette, std::wstring_view title)
    {
        if (!window_)
            return;
        palette_ = palette;
        text_ = std::wstring(I18n::launchStarting[settings.language]) + L" " + std::wstring(title) + L"...";
        dpi_ = std::max(96, static_cast<int>(GetDpiForWindow(anchor)));

        if (font_)
        {
            DeleteObject(font_);
            font_ = nullptr;
        }
        LOGFONTW details{};
        NONCLIENTMETRICSW metrics{ sizeof(metrics) };
        if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi_))
            details = metrics.lfMessageFont;
        if (!settings.uiFontFamily.empty())
            wcsncpy_s(details.lfFaceName, settings.uiFontFamily.c_str(), _TRUNCATE);
        details.lfHeight = -MulDiv(std::clamp(settings.uiFontSize, 9, 18), dpi_, 96);
        details.lfQuality = CLEARTYPE_QUALITY;
        font_ = CreateFontIndirectW(&details);

        const int width = Scale(360);
        const int height = Scale(56);
        MONITORINFO monitor{ sizeof(monitor) };
        RECT work{};
        const HMONITOR screen = MonitorFromWindow(anchor, MONITOR_DEFAULTTONEAREST);
        if (screen && GetMonitorInfoW(screen, &monitor))
            work = monitor.rcWork;
        else
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        const int x = work.left + (work.right - work.left - width) / 2;
        const int y = work.bottom - height - Scale(28);
        SetWindowRgn(window_, CreateRoundRectRgn(0, 0, width + 1, height + 1, Scale(28), Scale(28)), TRUE);
        SetWindowPos(window_, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        ShowWindow(window_, SW_SHOWNOACTIVATE);
        shownAt_ = GetTickCount64();
        SetTimer(window_, timerId, 16, nullptr);
        InvalidateRect(window_, nullptr, TRUE);
    }

    void Hide()
    {
        if (!window_)
            return;
        KillTimer(window_, timerId);
        ShowWindow(window_, SW_HIDE);
    }

    void Destroy()
    {
        if (font_)
        {
            DeleteObject(font_);
            font_ = nullptr;
        }
        if (window_)
        {
            KillTimer(window_, timerId);
            DestroyWindow(window_);
            window_ = nullptr;
        }
    }

private:
    static constexpr UINT_PTR timerId = 1;
    static constexpr ULONGLONG durationMs = 3000;

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
        auto* self = reinterpret_cast<LaunchToast*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (!self)
            return DefWindowProcW(window, message, wparam, lparam);
        switch (message)
        {
        case WM_PAINT:
            self->Paint(window);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_TIMER:
            if (wparam == timerId)
            {
                if (GetTickCount64() - self->shownAt_ >= durationMs)
                    self->Hide();
                else
                    InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_NCDESTROY:
            self->window_ = nullptr;
            return DefWindowProcW(window, message, wparam, lparam);
        default:
            return DefWindowProcW(window, message, wparam, lparam);
        }
    }

    int Scale(int value) const { return MulDiv(value, dpi_, 96); }

    void Paint(HWND window) const
    {
        PAINTSTRUCT paint{};
        const HDC dc = BeginPaint(window, &paint);
        RECT client{};
        GetClientRect(window, &client);
        Drawing::RoundedRect(dc, client, palette_.selection, palette_.line, Scale(28));

        RECT text{ client.left + Scale(18), client.top + Scale(8), client.right - Scale(18),
            client.bottom - Scale(22) };
        const int saved = SaveDC(dc);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, palette_.text);
        HFONT previous = font_ ? static_cast<HFONT>(SelectObject(dc, font_)) : nullptr;
        DrawTextW(dc, text_.c_str(), -1, &text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        if (previous)
            SelectObject(dc, previous);
        RestoreDC(dc, saved);

        const int trackHeight = Scale(4);
        const int trackTop = client.bottom - Scale(14);
        RECT track{ client.left + Scale(18), trackTop, client.right - Scale(18), trackTop + trackHeight };
        Drawing::RoundedRect(dc, track, Drawing::Mix(palette_.selection, palette_.text, 18),
            Drawing::Mix(palette_.selection, palette_.text, 18), trackHeight);
        const int width = track.right - track.left;
        const int segment = std::max(Scale(36), width / 4);
        const int range = std::max(0, width - segment);
        const double phase = static_cast<double>(GetTickCount64() - shownAt_) / 1500.0;
        const double wave = 0.5 - 0.5 * std::cos(phase * 6.283185307179586);
        const int x = track.left + static_cast<int>(range * wave);
        RECT bar{ x, track.top, x + segment, track.bottom };
        Drawing::RoundedRect(dc, bar, palette_.selectionIndicator, palette_.selectionIndicator, trackHeight);
        EndPaint(window, &paint);
    }

    HWND window_{};
    HFONT font_{};
    std::wstring text_;
    Palette palette_{};
    int dpi_ = 96;
    ULONGLONG shownAt_{};
};
