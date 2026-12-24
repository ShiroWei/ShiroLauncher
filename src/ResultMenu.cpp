#include "ResultMenu.h"
#include "Drawing.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <memory>
#include <utility>

namespace
{
using Font = std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)>;
constexpr wchar_t menuClass[] = L"ShiroLauncher.ResultMenu";

struct Menu
{
    HWND owner;
    std::span<const ResultMenuItem> items;
    const Palette& palette;
    UINT dpi;
    HWND window{};
    UINT selected{};
    Font text{ nullptr, DeleteObject };
    Font symbols{ nullptr, DeleteObject };

    int Dip(int value) const { return MulDiv(value, dpi, 96); }

    void Close(UINT action = 0)
    {
        selected = action;
        if (const auto closing = std::exchange(window, nullptr))
            DestroyWindow(closing);
        PostMessageW(owner, WM_NULL, 0, 0);
    }

    void PaintItem(const NMCUSTOMDRAW& item) const
    {
        const auto option = std::ranges::find(items, item.hdr.idFrom, &ResultMenuItem::id);
        if (option == items.end())
            return;
        const HDC dc = item.hdc;
        const int saved = SaveDC(dc);
        RECT row = item.rc;
        const bool focused = GetFocus() == item.hdr.hwndFrom;
        const bool hovered = (item.uItemState & (CDIS_HOT | CDIS_SELECTED)) != 0;
        const auto fill = focused || hovered ? palette.selection : palette.input;
        SetDCBrushColor(dc, palette.input);
        FillRect(dc, &row, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        Drawing::RoundedRect(dc, row, fill, focused && !hovered ? palette.line : fill, Dip(10));

        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, focused || hovered ? palette.selectedText : palette.text);
        if (symbols)
        {
            SelectObject(dc, symbols.get());
            RECT icon{ row.left + Dip(8), row.top, row.left + Dip(26), row.bottom };
            DrawTextW(dc, &option->icon, 1, &icon, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        }
        if (text)
            SelectObject(dc, text.get());
        row.left += Dip(36);
        row.right -= Dip(8);
        DrawTextW(dc, option->label, -1, &row, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        RestoreDC(dc, saved);
    }
};

LRESULT CALLBACK MenuProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCCREATE)
    {
        const auto& create = *reinterpret_cast<const CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create.lpCreateParams));
    }
    auto* state = reinterpret_cast<Menu*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!state)
        return DefWindowProcW(window, message, wparam, lparam);
    auto& menu = *state;
    switch (message)
    {
    case WM_NCCALCSIZE:
        return 0;
    case WM_NCACTIVATE:
        return DefWindowProcW(window, message, wparam, -1);
    case WM_NCPAINT:
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint{};
        const auto dc = BeginPaint(window, &paint);
        SetDCBrushColor(dc, menu.palette.input);
        FillRect(dc, &paint.rcPaint, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        RECT bounds{};
        GetClientRect(window, &bounds);
        int y = menu.Dip(6);
        for (const auto& item : menu.items)
        {
            if (item.startsGroup)
            {
                const RECT line{ menu.Dip(12), y + menu.Dip(3), bounds.right - menu.Dip(12), y + menu.Dip(3) + 1 };
                SetDCBrushColor(dc, menu.palette.divider);
                FillRect(dc, &line, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
                y += menu.Dip(7);
            }
            y += menu.Dip(34);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_NOTIFY:
    {
        const auto& item = *reinterpret_cast<const NMCUSTOMDRAW*>(lparam);
        if (item.hdr.code == NM_CUSTOMDRAW && item.dwDrawStage == CDDS_PREPAINT)
        {
            menu.PaintItem(item);
            return CDRF_SKIPDEFAULT;
        }
        break;
    }
    case WM_COMMAND:
        if (lparam && HIWORD(wparam) == BN_CLICKED)
            menu.Close(LOWORD(wparam));
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wparam) == WA_INACTIVE && menu.window)
            menu.Close();
        return 0;
    case WM_CLOSE:
        menu.Close();
        return 0;
    case WM_NCDESTROY:
        menu.window = nullptr;
        break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
}

UINT ShowResultMenu(HWND owner, POINT anchor, std::span<const ResultMenuItem> items, const Palette& palette,
    ResultMenuOptions options)
{
    if (items.empty())
        return 0;
    const auto instance = GetModuleHandleW(nullptr);
    WNDCLASSW type{};
    type.lpfnWndProc = MenuProc;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.lpszClassName = menuClass;
    if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return 0;

    Menu menu{ owner, items, palette, GetDpiForWindow(owner) };
    LOGFONTW font{};
    NONCLIENTMETRICSW metrics{ sizeof(metrics) };
    if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, menu.dpi))
        font = metrics.lfMenuFont;
    font.lfHeight = -menu.Dip(14);
    font.lfQuality = CLEARTYPE_QUALITY;
    menu.text.reset(CreateFontIndirectW(&font));
    wcscpy_s(font.lfFaceName, L"Segoe MDL2 Assets");
    menu.symbols.reset(CreateFontIndirectW(&font));
    int width = menu.Dip(208);
    int height = menu.Dip(12);
    const HDC dc = GetDC(owner);
    const int saved = dc ? SaveDC(dc) : 0;
    if (dc && menu.text)
        SelectObject(dc, menu.text.get());
    for (const auto& item : items)
    {
        SIZE size{};
        if (dc)
            GetTextExtentPoint32W(dc, item.label, lstrlenW(item.label), &size);
        width = std::max(width, static_cast<int>(size.cx) + menu.Dip(64));
        height += menu.Dip(34) + (item.startsGroup ? menu.Dip(7) : 0);
    }
    if (dc)
    {
        RestoreDC(dc, saved);
        ReleaseDC(owner, dc);
    }
    MONITORINFO monitor{ sizeof(monitor) };
    if (GetMonitorInfoW(MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST), &monitor))
    {
        const auto& work = monitor.rcWork;
        anchor.x = std::clamp(anchor.x, work.left, std::max(work.left, work.right - width));
        if (anchor.y + height > work.bottom)
            anchor.y -= height;
        anchor.y = std::max(anchor.y, work.top);
    }

    menu.window = CreateWindowExW(WS_EX_TOOLWINDOW, menuClass, nullptr,
        WS_POPUP | WS_THICKFRAME | WS_CLIPCHILDREN, anchor.x, anchor.y, width, height,
        owner, nullptr, instance, &menu);
    if (!menu.window)
        return 0;
    const MARGINS frame{ 1, 1, 1, 1 };
    DwmExtendFrameIntoClientArea(menu.window, &frame);
    const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
    if (FAILED(DwmSetWindowAttribute(menu.window, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners))))
    {
        const auto region = CreateRoundRectRgn(0, 0, width + 1, height + 1, menu.Dip(16), menu.Dip(16));
        if (region && !SetWindowRgn(menu.window, region, FALSE))
            DeleteObject(region);
    }
    DwmSetWindowAttribute(menu.window, DWMWA_BORDER_COLOR, &palette.line, sizeof(palette.line));

    int y = menu.Dip(6);
    for (const auto& item : items)
    {
        if (item.startsGroup)
            y += menu.Dip(7);
        if (!CreateWindowExW(0, L"BUTTON", item.label, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                menu.Dip(6), y, width - 2 * menu.Dip(6), menu.Dip(34), menu.window,
                reinterpret_cast<HMENU>(static_cast<UINT_PTR>(item.id)), instance, nullptr))
        {
            menu.Close();
            return 0;
        }
        y += menu.Dip(34);
    }
    if (options.topmost)
        SetWindowPos(menu.window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    else
        ShowWindow(menu.window, SW_SHOWNORMAL);
    SetFocus(GetDlgItem(menu.window, items.front().id));
    MSG message{};
    while (menu.window)
    {
        const int status = GetMessageW(&message, nullptr, 0, 0);
        if (status <= 0)
        {
            if (menu.window)
                menu.Close();
            if (status == 0)
                PostQuitMessage(static_cast<int>(message.wParam));
            break;
        }
        if (menu.window && options.hotkeyAction && message.message == WM_HOTKEY &&
            message.hwnd == owner && message.wParam == options.hotkeyId)
        {
            menu.Close(options.hotkeyAction);
            break;
        }
        if (menu.window && message.message == WM_KEYDOWN &&
            (message.hwnd == menu.window || IsChild(menu.window, message.hwnd)))
        {
            const auto focused = std::ranges::find(items, static_cast<UINT>(GetDlgCtrlID(GetFocus())), &ResultMenuItem::id);
            const auto index = static_cast<std::size_t>(focused - items.begin()) % items.size();
            switch (message.wParam)
            {
            case VK_ESCAPE: menu.Close(); continue;
            case VK_RETURN: menu.Close(items[index].id); continue;
            case VK_HOME: SetFocus(GetDlgItem(menu.window, items.front().id)); continue;
            case VK_END: SetFocus(GetDlgItem(menu.window, items.back().id)); continue;
            case VK_UP:
            case VK_DOWN:
            case VK_TAB:
            {
                const bool reverse = message.wParam == VK_UP || (message.wParam == VK_TAB && GetKeyState(VK_SHIFT) < 0);
                const auto offset = reverse ? items.size() - 1 : 1;
                SetFocus(GetDlgItem(menu.window, items[(index + offset) % items.size()].id));
                continue;
            }
            }
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return menu.selected;
}
