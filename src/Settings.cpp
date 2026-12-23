#include "Settings.h"
#include "resource.h"
#include <shellapi.h>

#include <shlobj.h>
#include <commctrl.h>
#include <dwmapi.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>

namespace
{
constexpr Palette light{ false, RGB(243, 243, 243), RGB(243, 243, 243), RGB(197, 197, 197),
    RGB(27, 27, 27), RGB(97, 97, 97), RGB(243, 243, 243), RGB(27, 27, 27),
    RGB(229, 229, 229), RGB(27, 27, 27), RGB(0, 103, 192), RGB(97, 97, 97), RGB(97, 97, 97),
    RGB(218, 218, 218), RGB(91, 91, 91), RGB(224, 224, 224) };

constexpr Palette dark{ true, RGB(32, 32, 32), RGB(32, 32, 32), RGB(69, 69, 69),
    RGB(249, 249, 249), RGB(173, 173, 173), RGB(32, 32, 32), RGB(249, 249, 249),
    RGB(50, 50, 50), RGB(249, 249, 249), RGB(96, 205, 255), RGB(173, 173, 173), RGB(173, 173, 173),
    RGB(57, 57, 57), RGB(195, 195, 195), RGB(58, 58, 58) };

std::filesystem::path DataFolder()
{
    PWSTR raw = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, CoTaskMemFree);
    return SUCCEEDED(result) && path ? std::filesystem::path(path.get()) / L"ShiroLauncher" : std::filesystem::path{};
}

bool SameName(const std::wstring& left, const std::wstring& right)
{
    return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_EQUAL;
}

std::wstring ReadValue(const std::filesystem::path& file, const wchar_t* section,
    const wchar_t* key, const wchar_t* fallback = L"")
{
    wchar_t value[256]{};
    GetPrivateProfileStringW(section, key, fallback, value, static_cast<DWORD>(std::size(value)), file.c_str());
    return value;
}

COLORREF ReadColor(const std::filesystem::path& file, const wchar_t* key, COLORREF fallback)
{
    const auto value = ReadValue(file, L"Colors", key);
    if (value.size() != 7 || value[0] != L'#')
        return fallback;
    unsigned int rgb = 0;
    for (const wchar_t c : std::wstring_view(value).substr(1))
    {
        constexpr std::wstring_view digits = L"0123456789ABCDEF";
        const auto index = digits.find(c >= L'a' && c <= L'f' ? c - L'a' + L'A' : c);
        if (index == std::wstring_view::npos)
            return fallback;
        rgb = (rgb << 4) | static_cast<unsigned int>(index);
    }
    return RGB(rgb >> 16, (rgb >> 8) & 255, rgb & 255);
}
}

std::filesystem::path ThemesFolder()
{
    const auto data = DataFolder();
    return data.empty() ? data : data / L"Themes";
}

std::vector<std::wstring> ListThemes()
{
    std::vector<std::wstring> names{ L"Light", L"Dark" };
    const auto folder = ThemesFolder();
    if (folder.empty())
        return names;

    std::error_code error;
    auto entry = std::filesystem::directory_iterator(folder, error);
    const auto end = std::filesystem::directory_iterator{};
    while (entry != end)
    {
        if (entry->is_regular_file(error) && SameName(entry->path().extension().native(), L".ini"))
        {
            const auto name = entry->path().stem().native();
            if (name.size() < 256 && !std::ranges::any_of(names, [&](const auto& existing) { return SameName(name, existing); }))
                names.push_back(name);
        }
        entry.increment(error);
    }
    std::sort(names.begin() + 2, names.end());
    return names;
}

Palette LauncherPalette(const std::wstring& theme)
{
    HIGHCONTRASTW highContrast{ sizeof(highContrast) };
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(highContrast), &highContrast, 0) &&
        (highContrast.dwFlags & HCF_HIGHCONTRASTON))
    {
        const auto background = GetSysColor(COLOR_WINDOW);
        const auto text = GetSysColor(COLOR_WINDOWTEXT);
        const auto highlight = GetSysColor(COLOR_HIGHLIGHT);
        return { false, background, background, text, text, text, background, text, highlight,
            GetSysColor(COLOR_HIGHLIGHTTEXT), GetSysColor(COLOR_HIGHLIGHTTEXT), text, text, text, text, highlight };
    }
    if (SameName(theme, L"Dark"))
        return dark;
    if (SameName(theme, L"Light"))
        return light;

    const auto folder = ThemesFolder();
    const std::filesystem::path name(theme);
    if (folder.empty() || name.empty() || name != name.filename() || name == L"." || name == L"..")
        return light;

    const auto file = folder / (theme + L".ini");
    Palette palette = SameName(ReadValue(file, L"Theme", L"Base", L"Light"), L"Dark") ? dark : light;
    const std::pair<const wchar_t*, COLORREF Palette::*> keys[] = {
        { L"Window", &Palette::background }, { L"SearchBackground", &Palette::input },
        { L"SearchBorder", &Palette::line }, { L"SearchText", &Palette::searchText },
        { L"SearchIcon", &Palette::accent }, { L"ResultsBackground", &Palette::results },
        { L"ResultText", &Palette::text }, { L"SelectedBackground", &Palette::selection },
        { L"SelectedText", &Palette::selectedText }, { L"SelectionIndicator", &Palette::selectionIndicator },
        { L"EmptyText", &Palette::emptyText },
        { L"FooterText", &Palette::subtitle }, { L"SubtitleText", &Palette::subtitle },
        { L"Divider", &Palette::divider },
        { L"ButtonText", &Palette::buttonText }, { L"ButtonPressed", &Palette::buttonPressed }
    };
    for (const auto& [key, field] : keys)
        palette.*field = ReadColor(file, key, palette.*field);
    return palette;
}

Settings LoadSettings()
{
    Settings settings;
    const auto folder = DataFolder();
    if (folder.empty())
        return settings;
    const auto file = folder / L"Settings.ini";
    const auto selected = ReadValue(file, L"Launcher", L"Theme", L"Light");
    for (const auto& name : ListThemes())
    {
        if (SameName(selected, name))
        {
            settings.theme = name;
            break;
        }
    }
    settings.hideOnBlur = GetPrivateProfileIntW(L"Launcher", L"HideOnBlur", 1, file.c_str()) != 0;
    settings.clearOnHide = GetPrivateProfileIntW(L"Launcher", L"ClearOnHide", 1, file.c_str()) != 0;
    settings.showIcons = GetPrivateProfileIntW(L"Launcher", L"ShowIcons", 1, file.c_str()) != 0;
    const UINT modifiers = GetPrivateProfileIntW(L"Launcher", L"HotkeyModifiers", MOD_ALT, file.c_str());
    const UINT key = GetPrivateProfileIntW(L"Launcher", L"HotkeyKey", VK_SPACE, file.c_str());
    if (modifiers && !(modifiers & ~(MOD_ALT | MOD_CONTROL | MOD_SHIFT)) && key && key <= 0xFE &&
        key != VK_SHIFT && key != VK_CONTROL && key != VK_MENU && key != VK_F12)
    {
        settings.hotkeyModifiers = modifiers;
        settings.hotkeyKey = key;
    }
    return settings;
}

bool SaveSettings(const Settings& settings)
{
    const auto folder = DataFolder();
    if (folder.empty())
        return false;
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error)
        return false;
    const auto file = folder / L"Settings.ini";
    const auto temporary = folder / (L"Settings-" + std::to_wstring(GetCurrentProcessId()) + L".tmp");
    const std::wstring content = L"\uFEFF[Launcher]\r\nTheme=" + settings.theme +
        L"\r\nHideOnBlur=" + (settings.hideOnBlur ? L"1" : L"0") +
        L"\r\nClearOnHide=" + (settings.clearOnHide ? L"1" : L"0") +
        L"\r\nShowIcons=" + (settings.showIcons ? L"1" : L"0") +
        L"\r\nHotkeyModifiers=" + std::to_wstring(settings.hotkeyModifiers) +
        L"\r\nHotkeyKey=" + std::to_wstring(settings.hotkeyKey) + L"\r\n";
    std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(content.data()),
        static_cast<std::streamsize>(content.size() * sizeof(wchar_t)));
    stream.close();
    if (stream && MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    std::filesystem::remove(temporary, error);
    return false;
}

namespace
{
constexpr wchar_t startupKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t startupName[] = L"ShiroLauncher";

LSTATUS ReadStartup()
{
    DWORD size = 0;
    const auto result = RegGetValueW(HKEY_CURRENT_USER, startupKey, startupName,
        RRF_RT_ANY, nullptr, nullptr, &size);
    return result;
}

bool SetStartup(bool enabled)
{
    if (!enabled)
    {
        const auto result = RegDeleteKeyValueW(HKEY_CURRENT_USER, startupKey, startupName);
        return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND;
    }

    // The Run key supports command lines of up to 260 characters, including quotes.
    wchar_t path[261]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    if (!length || length + 2 > 260)
        return false;
    const std::wstring command = L"\"" + std::wstring(path, length) + L"\"";
    return RegSetKeyValueW(HKEY_CURRENT_USER, startupKey, startupName, REG_SZ,
        command.c_str(), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

void FillThemes(HWND dialog, const std::wstring& current)
{
    const HWND list = GetDlgItem(dialog, IDC_THEME);
    SendMessageW(list, CB_RESETCONTENT, 0, 0);
    int selected = 0;
    for (const auto& name : ListThemes())
    {
        const auto index = SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
        if (index >= 0 && SameName(name, current))
            selected = static_cast<int>(index);
    }
    SendMessageW(list, CB_SETCURSEL, selected, 0);
}

std::wstring SelectedTheme(HWND dialog)
{
    wchar_t name[256]{};
    const HWND list = GetDlgItem(dialog, IDC_THEME);
    const auto index = SendMessageW(list, CB_GETCURSEL, 0, 0);
    if (index == CB_ERR || SendMessageW(list, CB_GETLBTEXTLEN, index, 0) >= static_cast<LRESULT>(std::size(name)))
        return L"Light";
    SendMessageW(list, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(name));
    return name;
}

struct DialogState
{
    const Settings& settings;
    const std::function<const wchar_t*(const Settings&)>& apply;
    Palette palette;
    std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)> surface{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)> field{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> heading{ nullptr, DeleteObject };
};

constexpr UINT showSettingsDialog = WM_APP + 1;

void ApplyDialogTheme(HWND dialog, DialogState& state)
{
    state.palette = LauncherPalette(SelectedTheme(dialog));
    state.surface.reset(CreateSolidBrush(state.palette.background));
    state.field.reset(CreateSolidBrush(state.palette.input));
    const BOOL useDark = state.palette.dark;
    DwmSetWindowAttribute(dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
    DwmSetWindowAttribute(dialog, DWMWA_CAPTION_COLOR, &state.palette.background, sizeof(COLORREF));
    DwmSetWindowAttribute(dialog, DWMWA_TEXT_COLOR, &state.palette.text, sizeof(COLORREF));
    DwmSetWindowAttribute(dialog, DWMWA_BORDER_COLOR, &state.palette.line, sizeof(COLORREF));
    RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void DrawSurface(HDC dc, const RECT& bounds, COLORREF fill, COLORREF line, int radius)
{
    const int saved = SaveDC(dc);
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, fill);
    SetDCPenColor(dc, line);
    RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, radius, radius);
    RestoreDC(dc, saved);
}

LRESULT CALLBACK DrawHotkeyField(HWND control, UINT message, WPARAM wparam, LPARAM lparam,
    UINT_PTR id, DWORD_PTR reference)
{
    if (message == WM_NCDESTROY)
        RemoveWindowSubclass(control, DrawHotkeyField, id);
    if (message != WM_PAINT && message != WM_PRINTCLIENT)
    {
        const LRESULT result = DefSubclassProc(control, message, wparam, lparam);
        if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == HKM_SETHOTKEY ||
            message == WM_SETFOCUS || message == WM_KILLFOCUS)
            InvalidateRect(control, nullptr, FALSE);
        return result;
    }

    const auto& palette = reinterpret_cast<const DialogState*>(reference)->palette;
    PAINTSTRUCT paint{};
    const HDC dc = message == WM_PAINT ? BeginPaint(control, &paint) : reinterpret_cast<HDC>(wparam);
    RECT rect{};
    GetClientRect(control, &rect);
    const int saved = SaveDC(dc);
    SetDCBrushColor(dc, palette.input);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    if (GetFocus() == control)
    {
        SetDCBrushColor(dc, palette.selectionIndicator);
        FrameRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    const auto keys = SendMessageW(control, HKM_GETHOTKEY, 0, 0);
    const auto modifiers = HIBYTE(keys);
    std::wstring label;
    if (modifiers & HOTKEYF_CONTROL) label += L"Ctrl + ";
    if (modifiers & HOTKEYF_SHIFT) label += L"Shift + ";
    if (modifiers & HOTKEYF_ALT) label += L"Alt + ";
    const auto scan = MapVirtualKeyW(LOBYTE(keys), MAPVK_VK_TO_VSC);
    wchar_t name[64]{};
    GetKeyNameTextW(static_cast<LONG>((scan << 16) | ((modifiers & HOTKEYF_EXT) ? 0x01000000 : 0)),
        name, static_cast<int>(std::size(name)));
    label += name;
    if (label.empty())
        label = L"Press a shortcut";
    const auto font = SendMessageW(control, WM_GETFONT, 0, 0);
    if (font)
        SelectObject(dc, reinterpret_cast<HFONT>(font));
    SetTextColor(dc, LOBYTE(keys) ? palette.searchText : palette.subtitle);
    SetBkMode(dc, TRANSPARENT);
    rect.left += MulDiv(8, GetDpiForWindow(control), 96);
    DrawTextW(dc, label.c_str(), -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    RestoreDC(dc, saved);
    if (message == WM_PAINT)
        EndPaint(control, &paint);
    return 0;
}

LRESULT CALLBACK DrawThemeArrow(HWND control, UINT message, WPARAM wparam, LPARAM lparam,
    UINT_PTR id, DWORD_PTR reference)
{
    if (message == WM_NCDESTROY)
        RemoveWindowSubclass(control, DrawThemeArrow, id);
    const auto result = DefSubclassProc(control, message, wparam, lparam);
    if (message != WM_PAINT && message != WM_PRINTCLIENT)
        return result;
    COMBOBOXINFO info{ sizeof(info) };
    if (!GetComboBoxInfo(control, &info))
        return result;
    const HDC dc = message == WM_PAINT ? GetDC(control) : reinterpret_cast<HDC>(wparam);
    if (!dc)
        return result;
    const auto& palette = reinterpret_cast<const DialogState*>(reference)->palette;
    const auto& rect = info.rcButton;
    DrawSurface(dc, rect, palette.input, palette.line, 0);
    const int saved = SaveDC(dc);
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCPenColor(dc, palette.buttonText);
    const int x = (rect.left + rect.right) / 2;
    const int y = (rect.top + rect.bottom) / 2;
    const int size = MulDiv(4, GetDpiForWindow(control), 96);
    MoveToEx(dc, x - size, y - size / 2, nullptr);
    LineTo(dc, x, y + size / 2);
    LineTo(dc, x + size, y - size / 2);
    RestoreDC(dc, saved);
    if (message == WM_PAINT)
        ReleaseDC(control, dc);
    return result;
}

void PaintSettings(HWND dialog, const DialogState& state)
{
    PAINTSTRUCT paint{};
    const HDC dc = BeginPaint(dialog, &paint);
    FillRect(dc, &paint.rcPaint, state.surface.get());
    RECT appearance{ 16, 31, 284, 78 };
    RECT interaction{ 16, 103, 284, 215 };
    MapDialogRect(dialog, &appearance);
    MapDialogRect(dialog, &interaction);
    const int radius = MulDiv(12, GetDpiForWindow(dialog), 96);
    DrawSurface(dc, appearance, state.palette.input, state.palette.line, radius);
    DrawSurface(dc, interaction, state.palette.input, state.palette.line, radius);
    EndPaint(dialog, &paint);
}

void DrawSettingsItem(const DRAWITEMSTRUCT& item, const Palette& palette)
{
    const HDC dc = item.hDC;
    const int saved = SaveDC(dc);
    const bool combo = item.CtlType == ODT_COMBOBOX;
    const bool selected = item.itemState & (combo ? ODS_SELECTED : ODS_SELECTED | ODS_HOTLIGHT);
    wchar_t text[256]{};
    if (combo && item.itemID != static_cast<UINT>(-1))
    {
        if (SendMessageW(item.hwndItem, CB_GETLBTEXTLEN, item.itemID, 0) < static_cast<LRESULT>(std::size(text)))
            SendMessageW(item.hwndItem, CB_GETLBTEXT, item.itemID, reinterpret_cast<LPARAM>(text));
    }
    else if (!combo)
        GetWindowTextW(item.hwndItem, text, static_cast<int>(std::size(text)));

    RECT rect = item.rcItem;
    const int radius = MulDiv(8, GetDpiForWindow(item.hwndItem), 96);
    const auto fill = selected ? palette.selection : palette.input;
    DrawSurface(dc, rect, fill, combo ? fill : palette.line, combo ? 0 : radius);
    if (combo)
        rect.left += radius;
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, selected ? palette.selectedText : palette.text);
    DrawTextW(dc, text, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS |
        (combo ? DT_LEFT | DT_NOPREFIX : DT_CENTER));
    if ((item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT))
    {
        rect = item.rcItem;
        InflateRect(&rect, -3, -3);
        DrawFocusRect(dc, &rect);
    }
    RestoreDC(dc, saved);
}

LRESULT DrawSettingsButton(const NMCUSTOMDRAW& item, const Palette& palette)
{
    if (item.dwDrawStage != CDDS_PREPAINT)
        return CDRF_DODEFAULT;
    const HDC dc = item.hdc;
    const HWND button = item.hdr.hwndFrom;
    const UINT dpi = GetDpiForWindow(button);
    const auto dip = [dpi](int size) { return MulDiv(size, dpi, 96); };
    const bool primary = item.hdr.idFrom == IDOK;
    const bool checked = SendMessageW(button, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const bool enabled = IsWindowEnabled(button);
    const bool focused = GetFocus() == button;
    const int saved = SaveDC(dc);
    RECT label = item.rc;

    if (primary)
    {
        const auto fill = item.uItemState & (CDIS_HOT | CDIS_SELECTED) ? palette.selection : palette.selectionIndicator;
        const auto luminance = 299 * GetRValue(fill) + 587 * GetGValue(fill) + 114 * GetBValue(fill);
        DrawSurface(dc, item.rc, fill, fill, dip(8));
        SetTextColor(dc, luminance > 145000 ? RGB(0, 0, 0) : RGB(255, 255, 255));
    }
    else
    {
        SetDCBrushColor(dc, palette.input);
        FillRect(dc, &item.rc, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        const int center = (label.top + label.bottom) / 2;
        RECT track{ label.left + dip(1), center - dip(8), label.left + dip(31), center + dip(8) };
        COLORREF fill = checked && enabled ? palette.selectionIndicator : palette.results;
        DrawSurface(dc, track, fill, checked && enabled ? fill : palette.line, dip(16));
        const int knob = checked ? track.right - dip(8) : track.left + dip(8);
        const auto luminance = 299 * GetRValue(fill) + 587 * GetGValue(fill) + 114 * GetBValue(fill);
        const auto ink = checked && enabled ?
            (luminance > 145000 ? RGB(0, 0, 0) : RGB(255, 255, 255)) : palette.buttonText;
        RECT dot{ knob - dip(4), center - dip(4), knob + dip(4), center + dip(4) };
        DrawSurface(dc, dot, ink, ink, dip(8));
        label.left += dip(42);
        SetTextColor(dc, enabled ? palette.text : palette.subtitle);
    }

    wchar_t text[128]{};
    GetWindowTextW(button, text, static_cast<int>(std::size(text)));
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, text, -1, &label, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | (primary ? DT_CENTER : DT_LEFT));
    if (focused && !(SendMessageW(button, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
    {
        RECT outline = item.rc;
        InflateRect(&outline, -2, -2);
        DrawFocusRect(dc, &outline);
    }
    RestoreDC(dc, saved);
    return CDRF_SKIPDEFAULT;
}

INT_PTR CALLBACK SettingsDialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_INITDIALOG)
    {
        auto& state = *reinterpret_cast<DialogState*>(lparam);
        const auto& settings = state.settings;
        SetWindowLongPtrW(dialog, DWLP_USER, lparam);
        FillThemes(dialog, settings.theme);
        CheckDlgButton(dialog, IDC_HIDE_ON_BLUR, settings.hideOnBlur ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dialog, IDC_CLEAR_ON_HIDE, settings.clearOnHide ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dialog, IDC_SHOW_ICONS, settings.showIcons ? BST_CHECKED : BST_UNCHECKED);
        UINT flags = 0;
        if (settings.hotkeyModifiers & MOD_ALT) flags |= HOTKEYF_ALT;
        if (settings.hotkeyModifiers & MOD_CONTROL) flags |= HOTKEYF_CONTROL;
        if (settings.hotkeyModifiers & MOD_SHIFT) flags |= HOTKEYF_SHIFT;
        SendDlgItemMessageW(dialog, IDC_HOTKEY, HKM_SETHOTKEY, MAKEWORD(settings.hotkeyKey, flags), 0);
        const auto startup = ReadStartup();
        CheckDlgButton(dialog, IDC_START_WITH_WINDOWS, startup == ERROR_SUCCESS ? BST_CHECKED : BST_UNCHECKED);
        EnableWindow(GetDlgItem(dialog, IDC_START_WITH_WINDOWS),
            startup == ERROR_SUCCESS || startup == ERROR_FILE_NOT_FOUND);
        LOGFONTW font{};
        const auto original = reinterpret_cast<HFONT>(SendMessageW(dialog, WM_GETFONT, 0, 0));
        if (original && GetObjectW(original, sizeof(font), &font))
        {
            font.lfWeight = FW_SEMIBOLD;
            font.lfHeight = MulDiv(font.lfHeight, 11, 9);
            state.heading.reset(CreateFontIndirectW(&font));
            if (state.heading)
            {
                for (const int id : { IDC_APPEARANCE_HEADING, IDC_INTERACTION_HEADING })
                    SendDlgItemMessageW(dialog, id, WM_SETFONT, reinterpret_cast<WPARAM>(state.heading.get()), FALSE);
            }
        }
        ApplyDialogTheme(dialog, state);
        SetWindowSubclass(GetDlgItem(dialog, IDC_HOTKEY), DrawHotkeyField, 1, reinterpret_cast<DWORD_PTR>(&state));
        SetWindowSubclass(GetDlgItem(dialog, IDC_THEME), DrawThemeArrow, 1, reinterpret_cast<DWORD_PTR>(&state));
        PostMessageW(dialog, showSettingsDialog, 0, 0);
        return TRUE;
    }
    if (message == showSettingsDialog)
    {
        if (!IsWindowVisible(dialog))
            SetWindowPos(dialog, HWND_TOP, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE);
        return TRUE;
    }
    auto* visual = reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (message == WM_MEASUREITEM && wparam == IDC_THEME)
    {
        auto& item = *reinterpret_cast<MEASUREITEMSTRUCT*>(lparam);
        RECT size{ 0, 0, 0, 16 };
        MapDialogRect(dialog, &size);
        item.itemHeight = static_cast<UINT>(size.bottom);
        return TRUE;
    }
    if (visual)
    {
        switch (message)
        {
        case WM_PAINT:
            PaintSettings(dialog, *visual);
            return TRUE;
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
            ApplyDialogTheme(dialog, *visual);
            break;
        case WM_CTLCOLORDLG:
            return reinterpret_cast<INT_PTR>(visual->surface.get());
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        {
            const HDC dc = reinterpret_cast<HDC>(wparam);
            const auto control = reinterpret_cast<HWND>(lparam);
            const int id = GetDlgCtrlID(control);
            const bool heading = id == IDC_APPEARANCE_HEADING || id == IDC_INTERACTION_HEADING;
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, visual->palette.text);
            SetBkColor(dc, heading ? visual->palette.background : visual->palette.input);
            return reinterpret_cast<INT_PTR>(heading ? visual->surface.get() : visual->field.get());
        }
        case WM_DRAWITEM:
            DrawSettingsItem(*reinterpret_cast<const DRAWITEMSTRUCT*>(lparam), visual->palette);
            return TRUE;
        case WM_NOTIFY:
        {
            const auto& header = *reinterpret_cast<const NMHDR*>(lparam);
            if (header.code == NM_CUSTOMDRAW && (header.idFrom == IDOK ||
                (header.idFrom >= IDC_HIDE_ON_BLUR && header.idFrom <= IDC_SHOW_ICONS) ||
                header.idFrom == IDC_START_WITH_WINDOWS))
            {
                const auto& item = *reinterpret_cast<const NMCUSTOMDRAW*>(lparam);
                SetWindowLongPtrW(dialog, DWLP_MSGRESULT, DrawSettingsButton(item, visual->palette));
                return TRUE;
            }
            break;
        }
        }
    }
    if (message != WM_COMMAND)
        return FALSE;

    switch (LOWORD(wparam))
    {
    case IDOK:
    {
        auto& state = *reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER));
        const auto hotkey = SendDlgItemMessageW(dialog, IDC_HOTKEY, HKM_GETHOTKEY, 0, 0);
        const UINT key = LOBYTE(hotkey);
        const UINT flags = HIBYTE(hotkey);
        const UINT modifiers = ((flags & HOTKEYF_ALT) ? MOD_ALT : 0) |
            ((flags & HOTKEYF_CONTROL) ? MOD_CONTROL : 0) | ((flags & HOTKEYF_SHIFT) ? MOD_SHIFT : 0);
        if (!key || !modifiers || key == VK_F12)
        {
            MessageBoxW(dialog, L"Choose a key with Alt, Ctrl or Shift. Windows reserves F12.",
                L"ShiroLauncher", MB_OK | MB_ICONWARNING);
            return TRUE;
        }
        Settings updated{
            SelectedTheme(dialog),
            IsDlgButtonChecked(dialog, IDC_HIDE_ON_BLUR) == BST_CHECKED,
            IsDlgButtonChecked(dialog, IDC_CLEAR_ON_HIDE) == BST_CHECKED,
            IsDlgButtonChecked(dialog, IDC_SHOW_ICONS) == BST_CHECKED,
            modifiers, key
        };
        if (const auto error = state.apply(updated))
        {
            MessageBoxW(dialog, error, L"ShiroLauncher", MB_OK | MB_ICONERROR);
        }
        else
        {
            const HWND startup = GetDlgItem(dialog, IDC_START_WITH_WINDOWS);
            if (IsWindowEnabled(startup))
            {
                const bool enabled = IsDlgButtonChecked(dialog, IDC_START_WITH_WINDOWS) == BST_CHECKED;
                const auto previous = ReadStartup();
                if ((previous != ERROR_SUCCESS && previous != ERROR_FILE_NOT_FOUND) ||
                    (enabled != (previous == ERROR_SUCCESS) && !SetStartup(enabled)))
                {
                    MessageBoxW(dialog, L"Other settings were saved. Windows startup could not be updated.",
                        L"ShiroLauncher", MB_OK | MB_ICONERROR);
                }
            }
            EndDialog(dialog, IDOK);
        }
        return TRUE;
    }
    case IDCANCEL:
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    case IDC_THEME:
        if (HIWORD(wparam) == CBN_DROPDOWN)
            FillThemes(dialog, SelectedTheme(dialog));
        else if (HIWORD(wparam) == CBN_SELCHANGE)
            ApplyDialogTheme(dialog, *visual);
        return TRUE;
    case IDC_THEMES_FOLDER:
    {
        const auto path = ThemesFolder();
        std::error_code error;
        if (!path.empty())
            std::filesystem::create_directories(path, error);
        if (path.empty() || error || reinterpret_cast<INT_PTR>(
                ShellExecuteW(dialog, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
            MessageBoxW(dialog, L"Could not open the themes folder.", L"ShiroLauncher", MB_OK | MB_ICONERROR);
        return TRUE;
    }
    }
    return FALSE;
}
}

bool EditLauncherSettings(HWND owner, const Settings& settings,
    const std::function<const wchar_t*(const Settings&)>& apply)
{
    DialogState state{ settings, apply, LauncherPalette(settings.theme) };
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner,
        SettingsDialog, reinterpret_cast<LPARAM>(&state)) == IDOK;
}
