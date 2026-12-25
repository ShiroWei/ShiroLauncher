#pragma once

#include "Drawing.h"
#include <commctrl.h>
#include <windowsx.h>

// Keep the native list's scroll range and keyboard/wheel behavior. Paint and
// drag a narrow themed thumb over its non-client vertical scrollbar.
class ThemedScrollbar
{
public:
    bool Attach(HWND target, bool document = false)
    {
        target_ = target;
        document_ = document;
        bar_ = CreateWindowExW(0, L"Static", nullptr, WS_CHILD | WS_CLIPSIBLINGS | SS_NOTIFY,
            0, 0, 0, 0, document ? target : GetParent(target), nullptr, GetModuleHandleW(nullptr), nullptr);
        return bar_ && SetWindowSubclass(bar_, BarProc, 1, reinterpret_cast<DWORD_PTR>(this)) &&
            SetWindowSubclass(target_, TargetProc, 2, reinterpret_cast<DWORD_PTR>(this));
    }

    void SetDocumentRange(const SCROLLINFO& scroll)
    {
        documentScroll_ = scroll;
        Refresh();
    }

    void SetColors(COLORREF background, COLORREF thumb)
    {
        background_ = background;
        thumb_ = thumb;
        HIGHCONTRASTW settings{ sizeof(settings) };
        native_ = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(settings), &settings, 0) &&
            (settings.dwFlags & HCF_HIGHCONTRASTON);
        Refresh();
    }

    void Refresh() const
    {
        if (!bar_ || !target_)
            return;
        SCROLLINFO scroll{ sizeof(scroll), SIF_ALL };
        RECT bounds{}, client{};
        GetWindowRect(target_, &bounds);
        GetClientRect(target_, &client);
        const int strip = document_ ? MulDiv(14, GetDpiForWindow(target_), 96) : bounds.right - bounds.left - client.right;
        if ((!document_ && native_) || !IsWindowVisible(target_) || strip <= 0 || client.bottom < 16 ||
            !ReadScroll(scroll) || Range(scroll) <= 0)
        {
            ShowWindow(bar_, SW_HIDE);
            return;
        }
        if (!document_)
            MapWindowPoints(nullptr, GetParent(bar_), reinterpret_cast<POINT*>(&bounds), 2);
        SetWindowPos(bar_, HWND_TOP, (document_ ? client.right : bounds.right) - strip,
            document_ ? 0 : bounds.top, strip, client.bottom,
            SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(bar_, nullptr, FALSE);
    }

private:
    bool ReadScroll(SCROLLINFO& scroll) const
    {
        if (!document_)
            return GetScrollInfo(target_, SB_VERT, &scroll) != FALSE;
        scroll = documentScroll_;
        return true;
    }

    static int Range(const SCROLLINFO& info)
    {
        return std::max(0, info.nMax - info.nMin - std::max(0, static_cast<int>(info.nPage) - 1));
    }

    RECT Thumb(const RECT& bounds, const SCROLLINFO& info) const
    {
        const int available = bounds.bottom - 6;
        const int height = std::clamp(MulDiv(available, static_cast<int>(info.nPage), info.nMax - info.nMin + 1),
            std::min(18, available), available);
        const int top = 3 + MulDiv(available - height, info.nPos - info.nMin, Range(info));
        const int width = std::min<LONG>(bounds.right, MulDiv(5, GetDpiForWindow(bar_), 96));
        const LONG left = (bounds.right - width) / 2;
        return { left, top, left + width, top + height };
    }

    void Drag(int y) const
    {
        RECT bounds{};
        GetClientRect(bar_, &bounds);
        SCROLLINFO scroll{ sizeof(scroll), SIF_ALL };
        if (!ReadScroll(scroll) || !Range(scroll) || bounds.bottom < 16)
            return;
        const auto thumb = Thumb(bounds, scroll);
        const int travel = bounds.bottom - 6 - (thumb.bottom - thumb.top);
        if (travel > 0)
        {
            const int pos = scroll.nMin + MulDiv(std::clamp(y - dragOffset_ - 3, 0, travel), Range(scroll), travel);
            SendMessageW(target_, WM_VSCROLL, MAKEWPARAM(SB_THUMBPOSITION, pos), 0);
        }
    }

    static LRESULT CALLBACK TargetProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
    {
        const auto self = reinterpret_cast<ThemedScrollbar*>(data);
        if (message == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hwnd, TargetProc, id);
            self->target_ = nullptr;
        }
        const auto result = DefSubclassProc(hwnd, message, wp, lp);
        switch (message)
        {
        case WM_MOUSEWHEEL: case WM_VSCROLL: case WM_KEYDOWN: case WM_WINDOWPOSCHANGED:
        case LVM_ENSUREVISIBLE: case LB_SETTOPINDEX: case LB_SETCURSEL:
            self->Refresh();
            break;
        }
        return result;
    }

    static LRESULT CALLBACK BarProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
    {
        const auto self = reinterpret_cast<ThemedScrollbar*>(data);
        switch (message)
        {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT:
        case WM_PRINTCLIENT:
        {
            PAINTSTRUCT paint{};
            const auto dc = message == WM_PAINT ? BeginPaint(hwnd, &paint) : reinterpret_cast<HDC>(wp);
            RECT bounds{};
            GetClientRect(hwnd, &bounds);
            SetDCBrushColor(dc, self->background_);
            FillRect(dc, &bounds, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            SCROLLINFO scroll{ sizeof(scroll), SIF_ALL };
            if (self->ReadScroll(scroll) && Range(scroll) && bounds.bottom >= 16)
            {
                const auto thumb = self->Thumb(bounds, scroll);
                Drawing::RoundedRect(dc, thumb, self->thumb_, self->thumb_, thumb.right - thumb.left);
            }
            if (message == WM_PAINT)
                EndPaint(hwnd, &paint);
            return 0;
        }
        case WM_LBUTTONDOWN:
        {
            RECT bounds{};
            GetClientRect(hwnd, &bounds);
            SCROLLINFO scroll{ sizeof(scroll), SIF_ALL };
            if (!self->ReadScroll(scroll) || !Range(scroll) || bounds.bottom < 16)
                return 0;
            const auto thumb = self->Thumb(bounds, scroll);
            const int y = GET_Y_LPARAM(lp);
            self->dragOffset_ = y >= thumb.top && y < thumb.bottom ? y - thumb.top : (thumb.bottom - thumb.top) / 2;
            SetCapture(hwnd);
            self->Drag(y);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (GetCapture() == hwnd && (wp & MK_LBUTTON))
                self->Drag(GET_Y_LPARAM(lp));
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == hwnd)
                ReleaseCapture();
            return 0;
        case WM_MOUSEWHEEL:
            return SendMessageW(self->target_, message, wp, lp);
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, BarProc, id);
            self->bar_ = nullptr;
            break;
        }
        return DefSubclassProc(hwnd, message, wp, lp);
    }

    HWND target_{}, bar_{};
    COLORREF background_{}, thumb_{};
    int dragOffset_{};
    bool native_{};
    bool document_{};
    SCROLLINFO documentScroll_{};
};
