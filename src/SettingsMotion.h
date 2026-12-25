#pragma once

#include <windows.h>
#include <algorithm>

class SettingsMotion
{
public:
    static constexpr UINT_PTR Timer = 31;

    ~SettingsMotion() { Stop(); }

    void Start(HWND dialog, int from, int to)
    {
        const double previous = Active() ? Position() : from;
        Stop();
        BOOL animate = FALSE;
        HIGHCONTRASTW contrast{ sizeof(contrast) };
        if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0) || !animate ||
            (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
             (contrast.dwFlags & HCF_HIGHCONTRASTON)))
            return;
        if (!SetTimer(dialog, Timer, 15, nullptr))
            return;
        dialog_ = dialog;
        from_ = previous;
        to_ = to;
        started_ = GetTickCount64();
    }

    double Position() const
    {
        const double rest = 1.0 - Progress();
        return to_ + (from_ - to_) * rest * rest * rest;
    }

    bool Active() const { return dialog_ != nullptr; }

    void Tick()
    {
        if (Progress() >= 1.0)
            Stop();
    }

    void Stop()
    {
        if (dialog_)
            KillTimer(dialog_, Timer);
        dialog_ = nullptr;
    }

private:
    double Progress() const
    {
        return std::min(1.0, static_cast<double>(GetTickCount64() - started_) / 160.0);
    }

    HWND dialog_{};
    ULONGLONG started_{};
    double from_{}, to_{};
};
