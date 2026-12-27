#pragma once

#include "Drawing.h"
#include "Settings.h"
#include "Strings.h"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>
#include <string_view>
#include <unordered_set>

// Small, non-activating start notification. It stays visible until the launched
// app window appears, with a short minimum display time and a bounded timeout.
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
        window_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
            type.lpszClassName, L"", WS_POPUP | WS_THICKFRAME, 0, 0, 100, 100, nullptr, nullptr, instance, this);
        if (!window_)
            return false;
        SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        const MARGINS frame{ 1, 1, 1, 1 };
        DwmExtendFrameIntoClientArea(window_, &frame);
        const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
        dwmRounded_ = SUCCEEDED(DwmSetWindowAttribute(window_, DWMWA_WINDOW_CORNER_PREFERENCE,
            &corners, sizeof(corners)));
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
        const BOOL dark = palette_.dark;
        DwmSetWindowAttribute(window_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DwmSetWindowAttribute(window_, DWMWA_BORDER_COLOR, &palette_.line, sizeof(palette_.line));
        if (!dwmRounded_)
            SetWindowRgn(window_, CreateRoundRectRgn(0, 0, width + 1, height + 1, Scale(28), Scale(28)), TRUE);

        foreground_ = GetForegroundWindow();
        existingWindows_.clear();
        EnumWindows([](HWND window, LPARAM data) -> BOOL {
            auto* self = reinterpret_cast<LaunchToast*>(data);
            if (IsWindowVisible(window))
                self->existingWindows_.insert(window);
            return TRUE;
        }, reinterpret_cast<LPARAM>(this));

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
    static constexpr ULONGLONG minVisibleMs = 350;
    static constexpr ULONGLONG maxDurationMs = 8000;

    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
        auto* self = reinterpret_cast<LaunchToast*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (!self)
            return DefWindowProcW(window, message, wparam, lparam);
        switch (message)
        {
        case WM_NCCALCSIZE:
            return 0;
        case WM_NCACTIVATE:
            return DefWindowProcW(window, message, wparam, -1);
        case WM_NCPAINT:
            return 0;
        case WM_PAINT:
            self->Paint(window);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_TIMER:
            if (wparam == timerId)
            {
                const ULONGLONG elapsed = GetTickCount64() - self->shownAt_;
                if (elapsed >= maxDurationMs || (elapsed >= minVisibleMs && self->AppWindowAppeared()))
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

    bool IsAppWindow(HWND window) const
    {
        if (!window || window == window_ || !IsWindowVisible(window))
            return false;
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process == GetCurrentProcessId())
            return false;
        wchar_t className[128]{};
        if (!GetClassNameW(window, className, static_cast<int>(std::size(className))))
            return false;
        const std::wstring_view name(className);
        if (name == L"Shell_TrayWnd" || name == L"Shell_SecondaryTrayWnd" || name == L"Progman" ||
            name == L"WorkerW" || name == L"Shell_InputSwitchTopLevelWindow" ||
            name == L"TaskListThumbnailWnd")
            return false;
        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked)
            return false;
        RECT bounds{};
        if (!GetWindowRect(window, &bounds) || bounds.right <= bounds.left || bounds.bottom <= bounds.top)
            return false;
        return GetWindowTextLengthW(window) > 0;
    }

    bool AppWindowAppeared() const
    {
        const HWND foreground = GetForegroundWindow();
        if (foreground && foreground != foreground_ && IsAppWindow(foreground))
            return true;
        struct Search
        {
            const LaunchToast* self;
            bool found{};
        } search{ this };
        EnumWindows([](HWND window, LPARAM data) -> BOOL {
            auto* state = reinterpret_cast<Search*>(data);
            if (state->self->existingWindows_.contains(window) || !state->self->IsAppWindow(window))
                return TRUE;
            state->found = true;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&search));
        return search.found;
    }

    void Paint(HWND window) const
    {
        PAINTSTRUCT paint{};
        const HDC dc = BeginPaint(window, &paint);
        RECT client{};
        GetClientRect(window, &client);
        SetDCBrushColor(dc, palette_.results);
        FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        if (!dwmRounded_)
            Drawing::RoundedRect(dc, client, palette_.results, palette_.line, Scale(28));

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
        Drawing::RoundedRect(dc, track, palette_.divider, palette_.divider, trackHeight);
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
    HWND foreground_{};
    std::unordered_set<HWND> existingWindows_;
    bool dwmRounded_{};
};
