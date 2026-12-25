#pragma once

#include <windows.h>
#include <algorithm>

class SettingsMotion
{
public:
    static constexpr UINT_PTR Timer = 31;
    static constexpr unsigned Duration = 200;

    ~SettingsMotion() { Stop(); }

    void Start(HWND dialog, RECT panel, int from, int to, COLORREF background)
    {
        const double previous = started_ ? Position() : from;
        Stop();
        BOOL animate = FALSE;
        HIGHCONTRASTW contrast{ sizeof(contrast) };
        if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0) || !animate ||
            (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
             (contrast.dwFlags & HCF_HIGHCONTRASTON)))
            return;

        dialog_ = dialog;
        panel_ = panel;
        from_ = previous;
        to_ = to;
        started_ = GetTickCount64();
        const int width = panel.right - panel.left;
        const int height = panel.bottom - panel.top;
        const auto screen = GetDC(nullptr);
        if (screen && width > 0 && height > 0)
        {
            old_ = CreateCompatibleDC(screen);
            frame_ = CreateCompatibleDC(screen);
            if (old_ && frame_)
            {
                oldBitmap_ = CreateCompatibleBitmap(screen, width, height);
                frameBitmap_ = CreateCompatibleBitmap(screen, width, height);
                if (oldBitmap_ && frameBitmap_)
                {
                    oldSelection_ = SelectObject(old_, oldBitmap_);
                    frameSelection_ = SelectObject(frame_, frameBitmap_);
                    POINT source{ panel.left, panel.top };
                    ClientToScreen(dialog, &source);
                    if (GetForegroundWindow() == dialog &&
                        BitBlt(old_, 0, 0, width, height, screen, source.x, source.y, SRCCOPY | CAPTUREBLT))
                    {
                        WNDCLASSW type{};
                        type.hInstance = GetModuleHandleW(nullptr);
                        type.lpszClassName = L"ShiroLauncher.SettingsTransition";
                        type.lpfnWndProc = DefWindowProcW;
                        if (RegisterClassW(&type) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS)
                            layer_ = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT,
                                type.lpszClassName, nullptr, WS_POPUP, 0, 0, 0, 0, dialog, nullptr, type.hInstance, nullptr);
                    }
                }
            }
        }
        if (screen)
            ReleaseDC(nullptr, screen);
        background_ = background;
        if (!SetTimer(dialog, Timer, 15, nullptr))
        {
            Stop();
            return;
        }
        Tick();
    }

    double Position() const
    {
        const double progress = Progress();
        const double rest = 1.0 - progress;
        return to_ + (from_ - to_) * rest * rest * rest;
    }

    bool Active() const { return started_ != 0; }

    void Tick()
    {
        const double progress = Progress();
        if (progress >= 1.0 || !IsWindowVisible(dialog_))
        {
            Stop();
            return;
        }
        if (!layer_)
            return;
        const RECT bounds{ 0, 0, panel_.right - panel_.left, panel_.bottom - panel_.top };
        SetDCBrushColor(frame_, background_);
        FillRect(frame_, &bounds, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        if (progress < 0.5)
        {
            const BLENDFUNCTION fade{ AC_SRC_OVER, 0, static_cast<BYTE>(255 * (1.0 - 2.0 * progress)), 0 };
            AlphaBlend(frame_, 0, 0, bounds.right, bounds.bottom, old_, 0, 0, bounds.right, bounds.bottom, fade);
        }
        POINT origin{ panel_.left, panel_.top };
        ClientToScreen(dialog_, &origin);
        SIZE size{ bounds.right, bounds.bottom };
        POINT source{};
        BLENDFUNCTION fade{ AC_SRC_OVER, 0,
            static_cast<BYTE>(progress < 0.5 ? 255 : 255 * (2.0 - 2.0 * progress)), 0 };
        if (!UpdateLayeredWindow(layer_, nullptr, &origin, &size, frame_, &source, 0, &fade, ULW_ALPHA))
        {
            DestroyWindow(layer_);
            layer_ = nullptr;
            return;
        }
        ShowWindow(layer_, SW_SHOWNOACTIVATE);
    }

    void Stop()
    {
        if (dialog_)
            KillTimer(dialog_, Timer);
        if (layer_)
            DestroyWindow(layer_);
        if (oldSelection_)
            SelectObject(old_, oldSelection_);
        if (frameSelection_)
            SelectObject(frame_, frameSelection_);
        if (oldBitmap_)
            DeleteObject(oldBitmap_);
        if (frameBitmap_)
            DeleteObject(frameBitmap_);
        if (old_)
            DeleteDC(old_);
        if (frame_)
            DeleteDC(frame_);
        layer_ = dialog_ = nullptr;
        oldSelection_ = frameSelection_ = nullptr;
        oldBitmap_ = frameBitmap_ = nullptr;
        old_ = frame_ = nullptr;
        started_ = 0;
    }

private:
    double Progress() const
    {
        return std::min(1.0, static_cast<double>(GetTickCount64() - started_) / Duration);
    }

    HWND dialog_{}, layer_{};
    RECT panel_{};
    HDC old_{}, frame_{};
    HBITMAP oldBitmap_{}, frameBitmap_{};
    HGDIOBJ oldSelection_{}, frameSelection_{};
    COLORREF background_{};
    ULONGLONG started_{};
    double from_{}, to_{};
};
