#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <imm.h>
#include <windowsx.h>
#include <objbase.h>
#include <shellapi.h>

#include <exception>
#include <algorithm>
#include <memory>
#include <thread>

#include "WindowsApps.h"

namespace
{
constexpr int hotkeyId = 1;
constexpr UINT indexReady = WM_APP + 1;
constexpr int closeButtonId = 101;

struct Palette
{
    COLORREF background;
    COLORREF input;
    COLORREF line;
    COLORREF text;
    COLORREF secondary;
    COLORREF selection;
    COLORREF selectedText;
    COLORREF accent;
};

Palette LauncherPalette()
{
    HIGHCONTRASTW highContrast{ sizeof(highContrast) };
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(highContrast), &highContrast, 0) &&
        (highContrast.dwFlags & HCF_HIGHCONTRASTON))
    {
        const auto background = GetSysColor(COLOR_WINDOW);
        const auto text = GetSysColor(COLOR_WINDOWTEXT);
        const auto highlight = GetSysColor(COLOR_HIGHLIGHT);
        return { background, background, text, text, text, highlight,
            GetSysColor(COLOR_HIGHLIGHTTEXT), highlight };
    }
    return { RGB(248, 249, 252), RGB(255, 255, 255), RGB(218, 225, 237),
        RGB(25, 36, 57), RGB(78, 93, 118), RGB(228, 237, 255), RGB(22, 52, 111), RGB(54, 104, 221) };
}

using Font = std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)>;
using Brush = std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)>;
using ImageList = std::unique_ptr<std::remove_pointer_t<HIMAGELIST>, decltype(&ImageList_Destroy)>;

class ComApartment
{
public:
    ComApartment() = default;
    ComApartment(const ComApartment&) = delete;
    ComApartment& operator=(const ComApartment&) = delete;
    ~ComApartment()
    {
        if (Succeeded())
            CoUninitialize();
    }
    bool Succeeded() const { return SUCCEEDED(result_); }

private:
    HRESULT result_ = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
};

class LauncherWindow
{
public:
    LauncherWindow() = default;
    LauncherWindow(const LauncherWindow&) = delete;
    LauncherWindow& operator=(const LauncherWindow&) = delete;
    ~LauncherWindow()
    {
        if (window_)
            DestroyWindow(window_);
    }

    bool Create(HINSTANCE instance)
    {
        WNDCLASSW windowClass{};
        windowClass.hInstance = instance;
        windowClass.lpfnWndProc = WindowProc;
        windowClass.lpszClassName = L"ShiroLauncher";
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
        if (!RegisterClassW(&windowClass))
            return false;

        return CreateWindowExW(WS_EX_TOOLWINDOW, windowClass.lpszClassName,
            L"ShiroLauncher", WS_POPUP | WS_THICKFRAME | WS_SYSMENU,
            0, 0, 640, 400, nullptr, nullptr, instance, this) != nullptr;
    }

    bool RegisterShortcut() const
    {
        return RegisterHotKey(window_, hotkeyId, MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, VK_SPACE) != FALSE;
    }

    void StartIndex()
    {
        indexer_ = std::jthread([this](std::stop_token stop) {
            const ComApartment apartment;
            try
            {
                if (apartment.Succeeded())
                    pendingApps_ = IndexWindowsApps(stop);
            }
            catch (const std::exception&)
            {
                // Keep the launcher responsive if an index cannot be built.
            }
            if (!stop.stop_requested())
                PostMessageW(window_, indexReady, 0, 0);
        });
    }

private:
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
        if (message == WM_NCCREATE)
        {
            auto& creation = *reinterpret_cast<CREATESTRUCTW*>(lparam);
            auto* self = static_cast<LauncherWindow*>(creation.lpCreateParams);
            self->window_ = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }

        auto* self = reinterpret_cast<LauncherWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        return self ? self->HandleMessage(message, wparam, lparam)
                    : DefWindowProcW(window, message, wparam, lparam);
    }

    static LRESULT CALLBACK ControlProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
        UINT_PTR subclass, DWORD_PTR reference)
    {
        auto& self = *reinterpret_cast<LauncherWindow*>(reference);
        if (message == WM_IME_STARTCOMPOSITION)
            self.composing_ = true;
        if (message == WM_IME_ENDCOMPOSITION)
            self.composing_ = false;
        if (message == WM_KEYDOWN && !self.composing_ && !self.IsComposing())
        {
            switch (wparam)
            {
            case VK_ESCAPE:
                self.Hide();
                return 0;
            case VK_RETURN:
                self.LaunchSelection();
                return 0;
            case VK_UP:
            case VK_DOWN:
                if (window == self.edit_)
                {
                    self.SelectNext(wparam == VK_DOWN ? 1 : -1);
                    return 0;
                }
                break;
            }
        }
        if (message == WM_CHAR && (wparam == VK_ESCAPE || wparam == VK_RETURN) && !self.composing_)
            return 0;
        if (message == WM_NCDESTROY)
            RemoveWindowSubclass(window, ControlProc, subclass);
        return DefSubclassProc(window, message, wparam, lparam);
    }

    void UpdateResults()
    {
        wchar_t query[257]{};
        GetWindowTextW(edit_, query, static_cast<int>(std::size(query)));
        matches_ = SearchWindowsApps(apps_, query);
        SendMessageW(results_, WM_SETREDRAW, FALSE, 0);
        ListView_DeleteAllItems(results_);
        for (std::size_t i = 0; i < matches_.size(); ++i)
        {
            LVITEMW item{};
            item.mask = LVIF_TEXT;
            item.iItem = static_cast<int>(i);
            item.pszText = apps_[matches_[i]].name.data();
            ListView_InsertItem(results_, &item);
        }
        if (!matches_.empty())
            ListView_SetItemState(results_, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        SendMessageW(results_, WM_SETREDRAW, TRUE, 0);
        FitResultColumn();
        InvalidateRect(results_, nullptr, TRUE);
        SetWindowTextW(empty_, indexComplete_ ? L"No apps found" : L"Finding apps…");
        ShowWindow(empty_, matches_.empty() ? SW_SHOWNA : SW_HIDE);
        ShowWindow(results_, matches_.empty() ? SW_HIDE : SW_SHOWNA);
    }

    void SelectNext(int direction) const
    {
        const int selection = ListView_GetNextItem(results_, -1, LVNI_SELECTED);
        const int next = selection < 0 ? 0 : selection + direction;
        if (next < 0 || next >= ListView_GetItemCount(results_))
            return;
        ListView_SetItemState(results_, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_SetItemState(results_, next, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(results_, next, FALSE);
    }

    void LaunchSelection()
    {
        const int selection = ListView_GetNextItem(results_, -1, LVNI_SELECTED);
        if (selection < 0 || static_cast<std::size_t>(selection) >= matches_.size())
            return;

        SHELLEXECUTEINFOW execution{};
        execution.cbSize = sizeof(execution);
        execution.fMask = SEE_MASK_FLAG_NO_UI;
        execution.hwnd = window_;
        execution.lpFile = apps_[matches_[selection]].shortcut.c_str();
        execution.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&execution))
            Hide();
        else
            MessageBoxW(window_, L"Windows could not open this shortcut.", L"ShiroLauncher", MB_OK | MB_ICONERROR);
    }

    bool IsComposing() const
    {
        if (GetFocus() != edit_)
            return false;
        const auto context = ImmGetContext(edit_);
        if (!context)
            return false;
        const auto length = ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
        ImmReleaseContext(edit_, context);
        return length > 0;
    }

    bool CreateControls()
    {
        edit_ = CreateWindowExW(0, L"EDIT", nullptr,
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, window_, nullptr, nullptr, nullptr);
        results_ = CreateWindowExW(0, WC_LISTVIEWW, nullptr,
            WS_CHILD | LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS,
            0, 0, 0, 0, window_, nullptr, nullptr, nullptr);
        close_ = CreateWindowExW(0, L"BUTTON", L"Close ShiroLauncher", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(closeButtonId)), nullptr, nullptr);
        empty_ = CreateWindowExW(0, L"STATIC", L"Finding apps…", WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE,
            0, 0, 0, 0, window_, nullptr, nullptr, nullptr);
        if (!edit_ || !results_ || !close_ || !empty_)
            return false;
        ListView_SetExtendedListViewStyle(results_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        SendMessageW(edit_, EM_SETLIMITTEXT, 256, 0);
        SendMessageW(edit_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Search apps"));
        LVCOLUMNW column{};
        column.mask = LVCF_WIDTH;
        column.cx = 600;
        if (ListView_InsertColumn(results_, 0, &column) == -1)
            return false;
        return SetWindowSubclass(edit_, ControlProc, 1, reinterpret_cast<DWORD_PTR>(this)) &&
               SetWindowSubclass(results_, ControlProc, 1, reinterpret_cast<DWORD_PTR>(this));
    }

    int Dip(int value) const
    {
        return MulDiv(value, static_cast<int>(GetDpiForWindow(window_)), 96);
    }

    void ApplyPalette()
    {
        palette_ = LauncherPalette();
        inputBrush_.reset(CreateSolidBrush(palette_.input));
        backgroundBrush_.reset(CreateSolidBrush(palette_.background));
        ListView_SetBkColor(results_, palette_.background);
        ListView_SetTextBkColor(results_, palette_.background);
        ListView_SetTextColor(results_, palette_.text);
        RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }

    void Layout()
    {
        if (!results_)
            return;
        const auto dpi = static_cast<int>(GetDpiForWindow(window_));
        if (dpi != fontDpi_)
        {
            LOGFONTW fontDetails{};
            NONCLIENTMETRICSW metrics{ sizeof(metrics) };
            if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi))
                fontDetails = metrics.lfMessageFont;
            else
                fontDetails.lfHeight = -MulDiv(12, dpi, 96);
            fontDetails.lfHeight = -Dip(15);
            Font body(CreateFontIndirectW(&fontDetails), DeleteObject);
            fontDetails.lfHeight = -Dip(22);
            Font input(CreateFontIndirectW(&fontDetails), DeleteObject);
            if (body)
            {
                SendMessageW(results_, WM_SETFONT, reinterpret_cast<WPARAM>(body.get()), TRUE);
                SendMessageW(empty_, WM_SETFONT, reinterpret_cast<WPARAM>(body.get()), TRUE);
                font_ = std::move(body);
            }
            if (input)
            {
                SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(input.get()), TRUE);
                inputFont_ = std::move(input);
            }
            ImageList rows(ImageList_Create(1, Dip(34), ILC_COLOR32, 0, 1), ImageList_Destroy);
            if (rows)
            {
                ListView_SetImageList(results_, rows.get(), LVSIL_SMALL);
                rowHeight_ = std::move(rows);
            }
            fontDpi_ = dpi;
        }
        RECT client{};
        GetClientRect(window_, &client);
        const int margin = Dip(18);
        const int listTop = Dip(82);
        const int listHeight = std::max(0L, client.bottom - listTop - Dip(44));
        MoveWindow(edit_, Dip(56), Dip(28), std::max(0L, client.right - Dip(128)), Dip(30), TRUE);
        MoveWindow(close_, client.right - Dip(54), Dip(25), Dip(30), Dip(32), TRUE);
        MoveWindow(results_, margin, listTop, std::max(0L, client.right - 2 * margin), listHeight, TRUE);
        MoveWindow(empty_, margin, listTop, std::max(0L, client.right - 2 * margin), listHeight, TRUE);
        FitResultColumn();
        InvalidateRect(window_, nullptr, FALSE);
    }

    void FitResultColumn() const
    {
        RECT client{};
        GetClientRect(results_, &client);
        const int scrollbar = GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(window_));
        ListView_SetColumnWidth(results_, 0, std::max(0L, client.right - scrollbar));
        ShowScrollBar(results_, SB_HORZ, FALSE);
    }

    void Paint()
    {
        PAINTSTRUCT paint{};
        const HDC dc = BeginPaint(window_, &paint);
        RECT client{};
        GetClientRect(window_, &client);
        FillRect(dc, &client, BackgroundBrush());
        const int saved = SaveDC(dc);
        SelectObject(dc, GetStockObject(DC_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCPenColor(dc, palette_.line);
        SetDCBrushColor(dc, palette_.input);
        RoundRect(dc, Dip(18), Dip(16), client.right - Dip(18), Dip(68), Dip(16), Dip(16));

        SelectObject(dc, GetStockObject(NULL_BRUSH));
        SetDCPenColor(dc, palette_.accent);
        Ellipse(dc, Dip(33), Dip(33), Dip(44), Dip(44));
        MoveToEx(dc, Dip(42), Dip(42), nullptr);
        LineTo(dc, Dip(48), Dip(48));

        const int footerTop = client.bottom - Dip(41);
        SetDCPenColor(dc, palette_.line);
        MoveToEx(dc, Dip(18), footerTop, nullptr);
        LineTo(dc, client.right - Dip(18), footerTop);
        RECT footer{ Dip(26), footerTop, client.right - Dip(26), client.bottom };
        if (font_)
            SelectObject(dc, font_.get());
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, palette_.secondary);
        DrawTextW(dc, L"↑ ↓  Select     Enter  Open     Esc  Hide", -1, &footer,
            DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        RestoreDC(dc, saved);
        EndPaint(window_, &paint);
    }

    HBRUSH BackgroundBrush() const
    {
        return backgroundBrush_ ? backgroundBrush_.get() : GetSysColorBrush(COLOR_WINDOW);
    }

    LRESULT DrawResult(const NMLVCUSTOMDRAW& draw) const
    {
        if (draw.nmcd.dwDrawStage == CDDS_PREPAINT)
            return CDRF_NOTIFYITEMDRAW;
        if (draw.nmcd.dwDrawStage != CDDS_ITEMPREPAINT)
            return CDRF_DODEFAULT;
        const auto index = static_cast<int>(draw.nmcd.dwItemSpec);
        if (index < 0 || static_cast<std::size_t>(index) >= matches_.size())
            return CDRF_DODEFAULT;

        const HDC dc = draw.nmcd.hdc;
        RECT row{};
        if (!ListView_GetItemRect(results_, index, &row, LVIR_BOUNDS))
            return CDRF_DODEFAULT;
        RECT client{};
        GetClientRect(results_, &client);
        row.left = 0;
        row.right = client.right;
        FillRect(dc, &row, BackgroundBrush());

        const int saved = SaveDC(dc);
        const bool selected = (ListView_GetItemState(results_, index, LVIS_SELECTED) & LVIS_SELECTED) != 0;
        if (selected)
        {
            SelectObject(dc, GetStockObject(NULL_PEN));
            SelectObject(dc, GetStockObject(DC_BRUSH));
            SetDCBrushColor(dc, palette_.selection);
            RoundRect(dc, row.left, row.top + Dip(2), row.right, row.bottom - Dip(2), Dip(12), Dip(12));
        }
        row.left += Dip(13);
        row.right -= Dip(13);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, selected ? palette_.selectedText : palette_.text);
        const auto& name = apps_[matches_[index]].name;
        DrawTextW(dc, name.c_str(), -1, &row, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        if (selected && GetFocus() == results_)
        {
            InflateRect(&row, Dip(8), -Dip(3));
            DrawFocusRect(dc, &row);
        }
        RestoreDC(dc, saved);
        return CDRF_SKIPDEFAULT;
    }

    void DrawClose(const DRAWITEMSTRUCT& button) const
    {
        const HDC dc = button.hDC;
        const int saved = SaveDC(dc);
        const bool pressed = (button.itemState & ODS_SELECTED) != 0;
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, pressed ? palette_.selection : palette_.input);
        const auto& rect = button.rcItem;
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCPenColor(dc, pressed ? palette_.selectedText : palette_.secondary);
        const int x = (rect.left + rect.right) / 2;
        const int y = (rect.top + rect.bottom) / 2;
        const int radius = Dip(5);
        MoveToEx(dc, x - radius, y - radius, nullptr);
        LineTo(dc, x + radius + 1, y + radius + 1);
        MoveToEx(dc, x + radius, y - radius, nullptr);
        LineTo(dc, x - radius - 1, y + radius + 1);
        if (button.itemState & ODS_FOCUS)
            DrawFocusRect(dc, &rect);
        RestoreDC(dc, saved);
    }

    void Show()
    {
        POINT cursor{};
        GetCursorPos(&cursor);
        MONITORINFO monitor{ sizeof(monitor) };
        if (GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor))
        {
            const auto& work = monitor.rcWork;
            SetWindowPos(window_, nullptr, work.left, work.top, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
            const int width = std::min(Dip(640), static_cast<int>(work.right - work.left));
            const int height = std::min(Dip(400), static_cast<int>(work.bottom - work.top));
            SetWindowPos(window_, nullptr, work.left + (work.right - work.left - width) / 2,
                work.top + (work.bottom - work.top - height) / 4, width, height, SWP_NOACTIVATE | SWP_NOZORDER);
        }
        ShowWindow(window_, SW_SHOW);
        SetForegroundWindow(window_);
        if (GetForegroundWindow() == window_)
            SetFocus(edit_);
    }

    void Hide()
    {
        ShowWindow(window_, SW_HIDE);
    }

    LRESULT HandleMessage(UINT message, WPARAM wparam, LPARAM lparam)
    {
        switch (message)
        {
        case WM_NCCALCSIZE:
            return 0;
        case WM_CREATE:
            if (!CreateControls())
                return -1;
            {
                const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
                DwmSetWindowAttribute(window_, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
                const MARGINS frame{ 1, 1, 1, 1 };
                DwmExtendFrameIntoClientArea(window_, &frame);
            }
            ApplyPalette();
            Layout();
            return 0;
        case WM_NCHITTEST:
        {
            POINT cursor{ GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
            ScreenToClient(window_, &cursor);
            return cursor.y >= 0 && cursor.y < Dip(16) ? HTCAPTION : HTCLIENT;
        }
        case WM_PAINT:
            Paint();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
            ApplyPalette();
            break;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC:
        {
            const auto dc = reinterpret_cast<HDC>(wparam);
            const bool input = message == WM_CTLCOLOREDIT;
            SetTextColor(dc, input ? palette_.text : palette_.secondary);
            SetBkColor(dc, input ? palette_.input : palette_.background);
            return reinterpret_cast<LRESULT>(input && inputBrush_ ? inputBrush_.get() : BackgroundBrush());
        }
        case WM_DRAWITEM:
            if (wparam == closeButtonId)
            {
                DrawClose(*reinterpret_cast<const DRAWITEMSTRUCT*>(lparam));
                return TRUE;
            }
            break;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_DPICHANGED:
        {
            const auto& rect = *reinterpret_cast<const RECT*>(lparam);
            SetWindowPos(window_, nullptr, rect.left, rect.top, rect.right - rect.left,
                rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
            Layout();
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wparam) != WA_INACTIVE)
                SetFocus(edit_);
            return 0;
        case WM_COMMAND:
            if (LOWORD(wparam) == closeButtonId && reinterpret_cast<HWND>(lparam) == close_)
            {
                DestroyWindow(window_);
                return 0;
            }
            if (reinterpret_cast<HWND>(lparam) == edit_ && HIWORD(wparam) == EN_CHANGE)
                UpdateResults();
            return 0;
        case WM_NOTIFY:
        {
            const auto& notification = *reinterpret_cast<const NMHDR*>(lparam);
            if (notification.hwndFrom == results_ && notification.code == NM_CUSTOMDRAW)
                return DrawResult(*reinterpret_cast<const NMLVCUSTOMDRAW*>(lparam));
            if (notification.hwndFrom == results_ && notification.code == NM_DBLCLK)
            {
                const auto& doubleClick = *reinterpret_cast<const NMITEMACTIVATE*>(lparam);
                if (doubleClick.iItem >= 0)
                    LaunchSelection();
            }
            return 0;
        }
        case indexReady:
            indexer_.join();
            apps_.swap(pendingApps_);
            indexComplete_ = true;
            UpdateResults();
            return 0;
        case WM_HOTKEY:
            if (wparam == hotkeyId)
            {
                if (IsWindowVisible(window_))
                    Hide();
                else
                    Show();
            }
            return 0;
        case WM_DESTROY:
            if (indexer_.joinable())
            {
                indexer_.request_stop();
                indexer_.join();
            }
            UnregisterHotKey(window_, hotkeyId);
            PostQuitMessage(0);
            return 0;
        case WM_NCDESTROY:
        {
            const HWND window = window_;
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            window_ = nullptr;
            return DefWindowProcW(window, message, wparam, lparam);
        }
        }
        return DefWindowProcW(window_, message, wparam, lparam);
    }

    HWND window_{};
    HWND edit_{};
    HWND results_{};
    HWND empty_{};
    HWND close_{};
    Font font_{ nullptr, DeleteObject };
    Font inputFont_{ nullptr, DeleteObject };
    Brush backgroundBrush_{ nullptr, DeleteObject };
    Brush inputBrush_{ nullptr, DeleteObject };
    ImageList rowHeight_{ nullptr, ImageList_Destroy };
    Palette palette_ = LauncherPalette();
    int fontDpi_{};
    bool composing_{};
    bool indexComplete_{};
    std::vector<WindowsApp> apps_;
    std::vector<WindowsApp> pendingApps_;
    std::vector<std::size_t> matches_;
    std::jthread indexer_;
};
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    const ComApartment apartment;
    INITCOMMONCONTROLSEX controls{ sizeof(controls), ICC_LISTVIEW_CLASSES };
    if (!apartment.Succeeded() || !InitCommonControlsEx(&controls))
        return 1;

    LauncherWindow launcher;
    if (!launcher.Create(instance) || !launcher.RegisterShortcut())
    {
        MessageBoxW(nullptr, L"Unable to start ShiroLauncher or reserve Alt+Shift+Space.",
            L"ShiroLauncher", MB_OK | MB_ICONERROR);
        return 1;
    }
    try
    {
        launcher.StartIndex();
    }
    catch (const std::exception&)
    {
        MessageBoxW(nullptr, L"Unable to start the application index.", L"ShiroLauncher", MB_OK | MB_ICONERROR);
        return 1;
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return message.message == WM_QUIT ? static_cast<int>(message.wParam) : 1;
}
