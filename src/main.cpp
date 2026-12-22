#include <windows.h>
#include <commctrl.h>
#include <imm.h>
#include <windowsx.h>
#include <objbase.h>
#include <shellapi.h>

#include <exception>
#include <memory>
#include <thread>

#include "WindowsApps.h"

namespace
{
constexpr int hotkeyId = 1;
constexpr UINT indexReady = WM_APP + 1;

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
            L"ShiroLauncher", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
            CW_USEDEFAULT, CW_USEDEFAULT, 640, 360, nullptr, nullptr, instance, this) != nullptr;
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
        InvalidateRect(results_, nullptr, TRUE);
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
        edit_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr,
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, window_, nullptr, nullptr, nullptr);
        results_ = CreateWindowExW(0, WC_LISTVIEWW, nullptr,
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            0, 0, 0, 0, window_, nullptr, nullptr, nullptr);
        if (!edit_ || !results_)
            return false;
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
            if (const HFONT font = CreateFontIndirectW(&fontDetails))
            {
                SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
                SendMessageW(results_, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
                font_.reset(font);
                fontDpi_ = dpi;
            }
        }
        RECT client{};
        GetClientRect(window_, &client);
        const int margin = MulDiv(12, dpi, 96);
        const int inputHeight = MulDiv(30, dpi, 96);
        const int width = client.right - 2 * margin;
        MoveWindow(edit_, margin, margin, width, inputHeight, TRUE);
        MoveWindow(results_, margin, 2 * margin + inputHeight, width,
            client.bottom - 3 * margin - inputHeight, TRUE);
        ListView_SetColumnWidth(results_, 0, LVSCW_AUTOSIZE_USEHEADER);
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
            const auto dpi = static_cast<int>(GetDpiForWindow(window_));
            const int width = MulDiv(640, dpi, 96);
            const int height = MulDiv(360, dpi, 96);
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
        case WM_CREATE:
            if (!CreateControls())
                return -1;
            Layout();
            return 0;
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
            if (reinterpret_cast<HWND>(lparam) == edit_ && HIWORD(wparam) == EN_CHANGE)
                UpdateResults();
            return 0;
        case WM_NOTIFY:
        {
            const auto& notification = *reinterpret_cast<const NMHDR*>(lparam);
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
    std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> font_{ nullptr, DeleteObject };
    int fontDpi_{};
    bool composing_{};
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
