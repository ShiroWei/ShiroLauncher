#include "Settings.h"
#include "resource.h"
#include <shellapi.h>

#include <shlobj.h>
#include <commctrl.h>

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
};

INT_PTR CALLBACK SettingsDialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_INITDIALOG)
    {
        const auto& settings = reinterpret_cast<DialogState*>(lparam)->settings;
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
        return TRUE;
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
    DialogState state{ settings, apply };
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner,
        SettingsDialog, reinterpret_cast<LPARAM>(&state)) == IDOK;
}
