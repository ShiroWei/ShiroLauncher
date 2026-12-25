#include "Settings.h"
#include "WindowPlacement.h"
#include "ThemedScrollbar.h"
#include "SettingsMotion.h"
#include "PluginIdentifier.h"
#include <windowsx.h>
#include "Drawing.h"
#include "resource.h"
#include <shellapi.h>

#include <shlobj.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <wincrypt.h>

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

constexpr const wchar_t* backdropNames[]{ L"Solid", L"Mica", L"Acrylic" };
constexpr I18n::Text backdropLabels[]{ I18n::solid, I18n::mica, I18n::acrylic };

I18n::Language DefaultLanguage()
{
    using enum I18n::Language;
    const auto language = GetUserDefaultUILanguage();
    switch (PRIMARYLANGID(language))
    {
    case LANG_CHINESE:
        switch (SUBLANGID(language))
        {
        case SUBLANG_CHINESE_TRADITIONAL:
        case SUBLANG_CHINESE_HONGKONG:
        case SUBLANG_CHINESE_MACAU:
            return TraditionalChinese;
        default:
            return SimplifiedChinese;
        }
    case LANG_JAPANESE: return Japanese;
    case LANG_KOREAN: return Korean;
    default: return English;
    }
}

bool HighContrast()
{
    HIGHCONTRASTW contrast{ sizeof(contrast) };
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
        (contrast.dwFlags & HCF_HIGHCONTRASTON);
}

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

std::wstring ReadCredential(const std::filesystem::path& file, const wchar_t* section, const wchar_t* key)
{
    wchar_t encoded[4096]{};
    GetPrivateProfileStringW(section, key, L"", encoded, static_cast<DWORD>(std::size(encoded)), file.c_str());
    BYTE bytes[3072]{};
    DWORD count = sizeof(bytes);
    DATA_BLOB decoded{};
    if (!*encoded || !CryptStringToBinaryW(encoded, 0, CRYPT_STRING_BASE64, bytes, &count, nullptr, nullptr))
        return {};
    DATA_BLOB protectedKey{ count, bytes };
    if (!CryptUnprotectData(&protectedKey, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &decoded))
        return {};
    const std::unique_ptr<void, decltype(&LocalFree)> released(decoded.pbData, LocalFree);
    if (decoded.cbData % sizeof(wchar_t))
        return {};
    return { reinterpret_cast<const wchar_t*>(decoded.pbData), decoded.cbData / sizeof(wchar_t) };
}

bool ProtectCredential(std::wstring& key)
{
    if (key.empty())
        return true;
    DATA_BLOB data{ static_cast<DWORD>(key.size() * sizeof(wchar_t)), reinterpret_cast<BYTE*>(key.data()) };
    DATA_BLOB encrypted{};
    if (!CryptProtectData(&data, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &encrypted))
        return false;
    const std::unique_ptr<void, decltype(&LocalFree)> released(encrypted.pbData, LocalFree);
    constexpr DWORD format = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    DWORD length = 0;
    if (!CryptBinaryToStringW(encrypted.pbData, encrypted.cbData, format, nullptr, &length))
        return false;
    key.resize(length);
    if (!CryptBinaryToStringW(encrypted.pbData, encrypted.cbData, format, key.data(), &length))
        return false;
    key.resize(length);
    return true;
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
    if (HighContrast())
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

const std::wstring& Settings::PluginCredential(std::wstring_view id) const
{
    static const std::wstring empty;
    const auto found = pluginCredentials.find(id);
    return found == pluginCredentials.end() ? empty : found->second;
}

bool Settings::PluginEnabled(std::wstring_view id) const
{
    return std::ranges::find(disabledPlugins, id) == disabledPlugins.end();
}

std::wstring_view Settings::PluginPrefix(std::wstring_view id, std::wstring_view fallback) const
{
    const auto found = pluginPrefixes.find(id);
    return found == pluginPrefixes.end() ? fallback : found->second;
}

namespace
{
bool ValidPluginKeyword(std::wstring_view text)
{
    return text.empty() || text == L"=" || (text.size() <= 16 && std::ranges::all_of(text, [](wchar_t c) {
        return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'-';
    }));
}

std::wstring KeywordPrefix(std::wstring_view token)
{
    std::wstring prefix(token);
    if (!token.empty() && token != L"=")
        prefix += L' ';
    return prefix;
}
}

LauncherPlacement LoadLauncherPlacement()
{
    const auto folder = DataFolder();
    if (folder.empty())
        return {};
    const auto file = folder / L"Window.ini";
    LauncherPlacement placement;
    const auto read = [&](const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(L"Window", key, fallback, file.c_str()));
    };
    placement.anchor = std::clamp(read(L"Anchor", placement.anchor), LauncherPlacement::Default, 8);
    placement.origin = { read(L"Left", 0), read(L"Top", 0) };
    placement.width = std::clamp(read(L"Width", placement.width),
        LauncherPlacement::MinWidth, LauncherPlacement::MaxWidth);
    return placement;
}

void SaveLauncherPlacement(const LauncherPlacement& placement)
{
    const auto folder = DataFolder();
    if (folder.empty())
        return;
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error)
        return;
    const auto file = folder / L"Window.ini";
    const auto section = L"Anchor=" + std::to_wstring(placement.anchor) + L'\0' +
        L"Left=" + std::to_wstring(placement.origin.x) + L'\0' +
        L"Top=" + std::to_wstring(placement.origin.y) + L'\0' +
        L"Width=" + std::to_wstring(placement.width) + L'\0';
    WritePrivateProfileSectionW(L"Window", section.c_str(), file.c_str());
}

Settings LoadSettings()
{
    Settings settings;
    settings.language = DefaultLanguage();
    const auto folder = DataFolder();
    if (folder.empty())
        return settings;
    const auto file = folder / L"Settings.ini";
    settings.useMyMemory = GetPrivateProfileIntW(L"Launcher", L"UseMyMemory", 0, file.c_str()) != 0;
    std::vector<wchar_t> prefixKeys(32768);
    GetPrivateProfileStringW(L"PluginKeywords", nullptr, L"", prefixKeys.data(),
        static_cast<DWORD>(prefixKeys.size()), file.c_str());
    for (const wchar_t* id = prefixKeys.data(); *id; id += std::char_traits<wchar_t>::length(id) + 1)
    {
        const auto value = ReadValue(file, L"PluginKeywords", id);
        if (IsPluginIdentifier(id) && ValidPluginKeyword(value))
            settings.pluginPrefixes.emplace(id, KeywordPrefix(value));
    }
    constexpr wchar_t credentialsSection[] = L"PluginCredentials";
    std::vector<wchar_t> keys(32768);
    GetPrivateProfileStringW(credentialsSection, nullptr, L"", keys.data(), static_cast<DWORD>(keys.size()), file.c_str());
    for (const wchar_t* id = keys.data(); *id; id += std::char_traits<wchar_t>::length(id) + 1)
    {
        if (IsPluginIdentifier(id))
            settings.pluginCredentials.emplace(id, ReadCredential(file, credentialsSection, id));
    }
    // Migrate the credential saved by versions that had built-in translation.
    if (!settings.pluginCredentials.contains(L"translation"))
    {
        auto previous = ReadCredential(file, L"Launcher", L"DeepSeekKey");
        if (!previous.empty())
            settings.pluginCredentials.emplace(L"translation", std::move(previous));
    }
    std::vector<wchar_t> disabled(32768);
    GetPrivateProfileStringW(L"Launcher", L"DisabledPlugins", L"", disabled.data(),
        static_cast<DWORD>(disabled.size()), file.c_str());
    std::wstring_view remaining(disabled.data());
    while (!remaining.empty())
    {
        const auto comma = remaining.find(L',');
        const auto id = remaining.substr(0, comma);
        if (IsPluginIdentifier(id))
            settings.disabledPlugins.emplace_back(id);
        if (comma == remaining.npos)
            break;
        remaining.remove_prefix(comma + 1);
    }
    const auto language = ReadValue(file, L"Launcher", L"Language");
    for (std::size_t i = 0; i < I18n::languages.size(); ++i)
        if (SameName(language, I18n::languages[i].tag))
            settings.language = static_cast<I18n::Language>(i);
    const auto material = ReadValue(file, L"Launcher", L"Backdrop");
    for (std::size_t i = 0; i < std::size(backdropNames); ++i)
        if (SameName(material, backdropNames[i]))
            settings.backdrop = static_cast<Settings::Backdrop>(i);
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
    std::wstring disabled;
    for (const auto& id : settings.disabledPlugins)
    {
        if (!disabled.empty())
            disabled += L',';
        disabled += id;
    }
    std::wstring content = L"\uFEFF[Launcher]\r\nTheme=" + settings.theme +
        L"\r\nDisabledPlugins=" + disabled +
        L"\r\nLanguage=" + I18n::languages[static_cast<std::size_t>(settings.language)].tag +
        L"\r\nBackdrop=" + backdropNames[static_cast<int>(settings.backdrop)] +
        L"\r\nHideOnBlur=" + (settings.hideOnBlur ? L"1" : L"0") +
        L"\r\nClearOnHide=" + (settings.clearOnHide ? L"1" : L"0") +
        L"\r\nShowIcons=" + (settings.showIcons ? L"1" : L"0") +
        L"\r\nHotkeyModifiers=" + std::to_wstring(settings.hotkeyModifiers) +
        L"\r\nHotkeyKey=" + std::to_wstring(settings.hotkeyKey) + L"\r\n";
    content += settings.useMyMemory ? L"UseMyMemory=1\r\n" : L"UseMyMemory=0\r\n";
    content += L"\r\n[PluginKeywords]\r\n";
    for (const auto& [id, prefix] : settings.pluginPrefixes)
        content += id + L"=" + (prefix.ends_with(L' ') ? prefix.substr(0, prefix.size() - 1) : prefix) + L"\r\n";
    content += L"\r\n[PluginCredentials]\r\n";
    for (const auto& [id, credential] : settings.pluginCredentials)
    {
        auto protectedValue = credential;
        if (!ProtectCredential(protectedValue))
            return false;
        content += id + L"=" + protectedValue + L"\r\n";
    }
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

void FillThemes(HWND dialog, const std::wstring& current, I18n::Language language)
{
    const HWND list = GetDlgItem(dialog, IDC_THEME);
    SendMessageW(list, CB_RESETCONTENT, 0, 0);
    int selected = 0;
    for (const auto& name : ListThemes())
    {
        const auto label = name == L"Light" ? I18n::light[language] :
            name == L"Dark" ? I18n::dark[language] : name.c_str();
        const auto index = SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
        if (index >= 0 && name == L"Light")
            SendMessageW(list, CB_SETITEMDATA, index, 1);
        else if (index >= 0 && name == L"Dark")
            SendMessageW(list, CB_SETITEMDATA, index, 2);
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
    const auto builtin = SendMessageW(list, CB_GETITEMDATA, index, 0);
    if (builtin == 1 || builtin == 2)
        return builtin == 1 ? L"Light" : L"Dark";
    if (index == CB_ERR || SendMessageW(list, CB_GETLBTEXTLEN, index, 0) >= static_cast<LRESULT>(std::size(name)))
        return L"Light";
    SendMessageW(list, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(name));
    return name;
}

struct DialogState
{
    Settings settings;
    std::function<const wchar_t*(const Settings&)> apply;
    Palette palette;
    I18n::Language language = I18n::Language::English;
    int page{};
    std::vector<PluginInfo> plugins;
    std::vector<std::wstring> disabled;
    std::map<std::wstring, std::wstring, std::less<>> credentials;
    int credentialRow = -1;
    ThemedScrollbar pluginScrollbar;
    SettingsMotion motion;
    bool owned{};
    std::map<std::wstring, std::wstring, std::less<>> keywords;
    int keywordRow = -1;
    int navigationRow{};
    bool CredentialVisible() const { return page == 2 && credentialRow >= 0; }
    COLORREF sidebar{};
    COLORREF card{};
    COLORREF control{};
    COLORREF surfaceColor{};
    bool glass{};
    bool translationSelected{};
    std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)> surface{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)> navigation{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)> field{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> heading{ nullptr, DeleteObject };
};

constexpr UINT showSettingsDialog = WM_APP + 1;

void ApplyDialogLanguage(HWND dialog, const DialogState& state, const std::wstring& theme, Settings::Backdrop material)
{
    const auto language = state.language;
    SetWindowTextW(dialog, I18n::settings[language]);
    const std::pair<int, const I18n::Text*> captions[]{
        { IDC_APPEARANCE_HEADING, &I18n::appearance }, { IDC_INTERACTION_HEADING, &I18n::interaction },
        { IDC_LANGUAGE_LABEL, &I18n::languageLabel }, { IDC_THEME_LABEL, &I18n::theme },
        { IDC_BACKDROP_LABEL, &I18n::material }, { IDC_THEME_FOLDER_LABEL, &I18n::customThemes },
        { IDC_THEMES_FOLDER, &I18n::openFolder }, { IDC_HOTKEY_LABEL, &I18n::hotkey },
        { IDC_RESET_HOTKEY, &I18n::resetHotkey },
        { IDC_PLUGIN_KEYWORD_LABEL, &I18n::pluginKeyword },
        { IDC_TRANSLATION_PROVIDER_LABEL, &I18n::translationProvider },
        { IDC_PLUGINS_HEADING, &I18n::plugins }, { IDC_NO_PLUGINS, &I18n::noPlugins },
        { IDC_HIDE_ON_BLUR, &I18n::hideOnBlur }, { IDC_CLEAR_ON_HIDE, &I18n::clearOnHide },
        { IDC_SHOW_ICONS, &I18n::showIcons }, { IDC_START_WITH_WINDOWS, &I18n::startup },
        { IDCANCEL, &I18n::cancel }, { IDOK, &I18n::save }
    };
    for (const auto& [id, text] : captions)
        SetDlgItemTextW(dialog, id, (*text)[language]);
    const HWND pluginList = GetDlgItem(dialog, IDC_PLUGIN_LIST);
    const auto selected = SendMessageW(pluginList, LB_GETCURSEL, 0, 0);
    SendMessageW(pluginList, LB_RESETCONTENT, 0, 0);
    for (const auto& plugin : state.plugins)
        SendMessageW(pluginList, LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(plugin.names[static_cast<std::size_t>(language)].c_str()));
    SendMessageW(pluginList, LB_SETCURSEL, selected, 0);
    const HWND navigation = GetDlgItem(dialog, IDC_SETTINGS_NAV);
    SendMessageW(navigation, LB_RESETCONTENT, 0, 0);
    for (const auto* text : { &I18n::appearance, &I18n::interaction, &I18n::plugins })
        SendMessageW(navigation, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>((*text)[language]));
    for (const auto& plugin : state.plugins)
        SendMessageW(navigation, LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(plugin.names[static_cast<std::size_t>(language)].c_str()));
    SendMessageW(navigation, LB_SETCURSEL, state.navigationRow, 0);
    FillThemes(dialog, theme, language);
    const HWND backdrop = GetDlgItem(dialog, IDC_BACKDROP);
    SendMessageW(backdrop, CB_RESETCONTENT, 0, 0);
    for (const auto& text : backdropLabels)
        SendMessageW(backdrop, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text[language]));
    SendMessageW(backdrop, CB_SETCURSEL, static_cast<WPARAM>(material), 0);
    RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void SavePluginCredential(HWND dialog, DialogState& state)
{
    if (state.keywordRow >= 0)
    {
        wchar_t value[17]{};
        GetDlgItemTextW(dialog, IDC_PLUGIN_KEYWORD, value, static_cast<int>(std::size(value)));
        const auto& plugin = state.plugins[state.keywordRow];
        if (!*value)
            state.keywords.erase(plugin.id);
        else
            state.keywords[plugin.id] = KeywordPrefix(value);
    }
    if (state.credentialRow < 0)
        return;
    const auto& id = state.plugins[state.credentialRow].id;
    wchar_t text[257]{};
    GetDlgItemTextW(dialog, IDC_PLUGIN_CREDENTIAL_KEY, text, static_cast<int>(std::size(text)));
    const std::wstring_view raw(text);
    const auto first = raw.find_first_not_of(L" \t");
    if (first == raw.npos)
        state.credentials.erase(id);
    else
        state.credentials[id] = raw.substr(first, raw.find_last_not_of(L" \t") - first + 1);
}

void ShowPluginCredential(HWND dialog, DialogState& state)
{
    const auto selected = SendDlgItemMessageW(dialog, IDC_PLUGIN_LIST, LB_GETCURSEL, 0, 0);
    int row = -1;
    if (state.page == 2 && selected >= 0 && static_cast<std::size_t>(selected) < state.plugins.size() &&
        !state.plugins[selected].credentialLabel.empty())
        row = static_cast<int>(selected);
    const int keywordRow = state.page == 2 && selected >= 0 &&
        static_cast<std::size_t>(selected) < state.plugins.size() ? static_cast<int>(selected) : -1;
    if (row != state.credentialRow || keywordRow != state.keywordRow)
    {
        SavePluginCredential(dialog, state);
        state.keywordRow = keywordRow;
        if (keywordRow >= 0)
        {
            const auto& plugin = state.plugins[keywordRow];
            const auto saved = state.keywords.find(plugin.id);
            auto keyword = saved == state.keywords.end() ? plugin.defaultPrefix : saved->second;
            if (keyword.ends_with(L' '))
                keyword.pop_back();
            SetDlgItemTextW(dialog, IDC_PLUGIN_KEYWORD, keyword.c_str());
        }
        state.credentialRow = row;
        if (row >= 0)
        {
            const auto& plugin = state.plugins[row];
            const auto credential = state.credentials.find(plugin.id);
            SetDlgItemTextW(dialog, IDC_PLUGIN_CREDENTIAL_LABEL, plugin.credentialLabel.c_str());
            SetDlgItemTextW(dialog, IDC_PLUGIN_CREDENTIAL_KEY, credential == state.credentials.end() ? L"" : credential->second.c_str());
        }
        else
            SetDlgItemTextW(dialog, IDC_PLUGIN_CREDENTIAL_KEY, L"");
    }
    for (const int id : { IDC_PLUGIN_CREDENTIAL_LABEL, IDC_PLUGIN_CREDENTIAL_KEY })
        ShowWindow(GetDlgItem(dialog, id), state.CredentialVisible() ? SW_SHOWNA : SW_HIDE);
    for (const int id : { IDC_PLUGIN_KEYWORD_LABEL, IDC_PLUGIN_KEYWORD })
        ShowWindow(GetDlgItem(dialog, id), state.keywordRow >= 0 ? SW_SHOWNA : SW_HIDE);
    state.translationSelected = state.keywordRow >= 0 && state.plugins[state.keywordRow].id == L"translation";
    if (state.translationSelected)
        ShowWindow(GetDlgItem(dialog, IDC_PLUGIN_CREDENTIAL_LABEL), SW_HIDE);
    for (const int id : { IDC_TRANSLATION_PROVIDER_LABEL, IDC_TRANSLATION_PROVIDER })
        ShowWindow(GetDlgItem(dialog, id), state.translationSelected ? SW_SHOWNA : SW_HIDE);
    InvalidateRect(dialog, nullptr, FALSE);
}

void ShowSettingsPage(HWND dialog, DialogState& state)
{
    state.navigationRow = std::max(0, static_cast<int>(SendDlgItemMessageW(dialog, IDC_SETTINGS_NAV, LB_GETCURSEL, 0, 0)));
    state.page = std::min(2, state.navigationRow);
    if (state.navigationRow >= 3)
    {
        const auto list = GetDlgItem(dialog, IDC_PLUGIN_LIST);
        SendMessageW(list, LB_SETCURSEL, state.navigationRow - 3, 0);
    }
    for (const int id : { IDC_APPEARANCE_HEADING, IDC_LANGUAGE_LABEL, IDC_THEME_LABEL, IDC_BACKDROP_LABEL,
             IDC_THEME_FOLDER_LABEL, IDC_LANGUAGE, IDC_THEME, IDC_BACKDROP, IDC_THEMES_FOLDER })
        ShowWindow(GetDlgItem(dialog, id), state.page == 0 ? SW_SHOWNA : SW_HIDE);
    for (const int id : { IDC_INTERACTION_HEADING, IDC_HOTKEY_LABEL, IDC_HOTKEY, IDC_RESET_HOTKEY,
             IDC_HIDE_ON_BLUR, IDC_CLEAR_ON_HIDE, IDC_SHOW_ICONS, IDC_START_WITH_WINDOWS })
        ShowWindow(GetDlgItem(dialog, id), state.page == 1 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(dialog, IDC_PLUGINS_HEADING), state.page == 2 ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(dialog, IDC_PLUGIN_LIST), state.page == 2 && !state.plugins.empty() ? SW_SHOWNA : SW_HIDE);
    ShowWindow(GetDlgItem(dialog, IDC_NO_PLUGINS), state.page == 2 && state.plugins.empty() ? SW_SHOWNA : SW_HIDE);
    ShowPluginCredential(dialog, state);
    state.pluginScrollbar.Refresh();
}

Settings::Backdrop SelectedBackdrop(HWND dialog)
{
    const auto index = SendDlgItemMessageW(dialog, IDC_BACKDROP, CB_GETCURSEL, 0, 0);
    return index >= 0 && index < static_cast<LRESULT>(std::size(backdropNames))
        ? static_cast<Settings::Backdrop>(index) : Settings::Backdrop::Solid;
}

COLORREF Blend(COLORREF color, COLORREF tint, int percent)
{
    const auto mix = [percent](int a, int b) { return (a * (100 - percent) + b * percent) / 100; };
    return RGB(mix(GetRValue(color), GetRValue(tint)), mix(GetGValue(color), GetGValue(tint)),
        mix(GetBValue(color), GetBValue(tint)));
}

void ApplyDialogTheme(HWND dialog, DialogState& state)
{
    state.palette = LauncherPalette(SelectedTheme(dialog));
    const bool highContrast = HighContrast();
    const auto material = highContrast ? Settings::Backdrop::Solid : SelectedBackdrop(dialog);
    const DWM_SYSTEMBACKDROP_TYPE type = material == Settings::Backdrop::Mica ? DWMSBT_MAINWINDOW :
        material == Settings::Backdrop::Acrylic ? DWMSBT_TRANSIENTWINDOW : DWMSBT_NONE;
    const auto tint = RGB(255, 255, 255);
    state.sidebar = highContrast ? state.palette.background :
        Blend(state.palette.background, RGB(0, 0, 0), state.palette.dark ? 16 : 4);
    state.card = state.palette.background;
    state.control = highContrast ? state.palette.input :
        Blend(state.card, tint, state.palette.dark ? 8 : 65);
    const BOOL useDark = state.palette.dark;
    DwmSetWindowAttribute(dialog, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
    const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
    DwmSetWindowAttribute(dialog, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
    state.glass = Drawing::SetBackdrop(dialog, type, MulDiv(2, GetDpiForWindow(dialog), 96));
    state.surfaceColor = state.palette.background;
    state.surface.reset(CreateSolidBrush(state.surfaceColor));
    state.navigation.reset(CreateSolidBrush(state.sidebar));
    state.field.reset(CreateSolidBrush(state.control));
    state.pluginScrollbar.SetColors(state.surfaceColor, Drawing::Mix(state.surfaceColor, state.palette.text, 42));
    const COLORREF caption = state.glass ? DWMWA_COLOR_DEFAULT : state.sidebar;
    DwmSetWindowAttribute(dialog, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
    DwmSetWindowAttribute(dialog, DWMWA_TEXT_COLOR, &state.palette.text, sizeof(COLORREF));
    DwmSetWindowAttribute(dialog, DWMWA_BORDER_COLOR, &state.palette.line, sizeof(COLORREF));
    RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void DrawSurface(HDC dc, const RECT& bounds, COLORREF fill, COLORREF line, int radius)
{
    Drawing::RoundedRect(dc, bounds, fill, line, radius);
}

void FillSurface(HDC dc, const RECT& rect, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void DrawField(HDC dc, HWND control, const RECT& rect, const DialogState& state)
{
    FillSurface(dc, rect, state.card);
    DrawSurface(dc, rect, state.control, GetFocus() == control ? state.palette.selectionIndicator : state.palette.line,
        MulDiv(8, GetDpiForWindow(control), 96));
}

LRESULT CALLBACK DrawHotkeyField(HWND control, UINT message, WPARAM wparam, LPARAM lparam,
    UINT_PTR id, DWORD_PTR reference)
{
    if (message == WM_GETDLGCODE && lparam)
    {
        const auto& key = *reinterpret_cast<const MSG*>(lparam);
        if (key.message == WM_SYSKEYDOWN && key.wParam == VK_SPACE)
            return DLGC_WANTMESSAGE;
    }
    if (message == WM_SYSKEYDOWN && wparam == VK_SPACE && (GetKeyState(VK_MENU) < 0))
    {
        UINT flags = HOTKEYF_ALT;
        if (GetKeyState(VK_CONTROL) < 0) flags |= HOTKEYF_CONTROL;
        if (GetKeyState(VK_SHIFT) < 0) flags |= HOTKEYF_SHIFT;
        SendMessageW(control, HKM_SETHOTKEY, MAKEWORD(VK_SPACE, flags), 0);
        return 0;
    }
    if (message == WM_SYSCHAR && wparam == L' ')
        return 0;
    if (message == WM_NCDESTROY)
        RemoveWindowSubclass(control, DrawHotkeyField, id);
    if (message == WM_NCPAINT)
        return 0;
    if (message != WM_PAINT && message != WM_PRINTCLIENT)
    {
        const LRESULT result = DefSubclassProc(control, message, wparam, lparam);
        if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == HKM_SETHOTKEY ||
            message == WM_SETFOCUS || message == WM_KILLFOCUS)
            InvalidateRect(control, nullptr, FALSE);
        return result;
    }

    const auto& state = *reinterpret_cast<const DialogState*>(reference);
    const auto& palette = state.palette;
    PAINTSTRUCT paint{};
    const HDC dc = message == WM_PAINT ? BeginPaint(control, &paint) : reinterpret_cast<HDC>(wparam);
    RECT rect{};
    GetClientRect(control, &rect);
    const int saved = SaveDC(dc);
    DrawField(dc, control, rect, state);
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
    label += LOBYTE(keys) == VK_SPACE ? I18n::space[state.language] : name;
    if (label.empty())
        label = I18n::pressHotkey[state.language];
    const auto font = SendMessageW(control, WM_GETFONT, 0, 0);
    if (font)
        SelectObject(dc, reinterpret_cast<HFONT>(font));
    SetTextColor(dc, LOBYTE(keys) ? palette.searchText : palette.subtitle);
    SetBkMode(dc, TRANSPARENT);
    rect.left += MulDiv(8, GetDpiForWindow(control), 96);
    rect.right -= MulDiv(8, GetDpiForWindow(control), 96);
    DrawTextW(dc, label.c_str(), -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    RestoreDC(dc, saved);
    if (message == WM_PAINT)
        EndPaint(control, &paint);
    return 0;
}

LRESULT CALLBACK DrawComboField(HWND control, UINT message, WPARAM wparam, LPARAM lparam,
    UINT_PTR id, DWORD_PTR reference)
{
    if (message == WM_NCDESTROY)
        RemoveWindowSubclass(control, DrawComboField, id);
    if (message != WM_PAINT && message != WM_PRINTCLIENT)
    {
        const auto result = DefSubclassProc(control, message, wparam, lparam);
        if (message == WM_SETFOCUS || message == WM_KILLFOCUS || message == CB_SETCURSEL ||
            message == WM_KEYDOWN || message == WM_LBUTTONUP)
            InvalidateRect(control, nullptr, FALSE);
        return result;
    }
    const auto& state = *reinterpret_cast<const DialogState*>(reference);
    PAINTSTRUCT paint{};
    const HDC dc = message == WM_PAINT ? BeginPaint(control, &paint) : reinterpret_cast<HDC>(wparam);
    RECT rect{};
    GetClientRect(control, &rect);
    const int saved = SaveDC(dc);
    DrawField(dc, control, rect, state);
    const auto dpi = GetDpiForWindow(control);
    const int inset = MulDiv(8, dpi, 96);
    const int x = rect.right - MulDiv(13, dpi, 96);
    const int y = (rect.top + rect.bottom) / 2;
    const int size = MulDiv(4, dpi, 96);
    wchar_t label[256]{};
    GetWindowTextW(control, label, static_cast<int>(std::size(label)));
    const auto font = SendMessageW(control, WM_GETFONT, 0, 0);
    if (font)
        SelectObject(dc, reinterpret_cast<HFONT>(font));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, state.palette.text);
    RECT text{ rect.left + inset, rect.top, x - inset, rect.bottom };
    DrawTextW(dc, label, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCPenColor(dc, state.palette.buttonText);
    MoveToEx(dc, x - size, y - size / 2, nullptr);
    LineTo(dc, x, y + size / 2);
    LineTo(dc, x + size, y - size / 2);
    RestoreDC(dc, saved);
    if (message == WM_PAINT)
        EndPaint(control, &paint);
    return 0;
}

void PaintSettings(HWND dialog, const DialogState& state)
{
    PAINTSTRUCT paint{};
    const HDC dc = BeginPaint(dialog, &paint);
    RECT content{};
    GetClientRect(dialog, &content);
    if (state.glass)
    {
        FillRect(dc, &content, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        const int edge = MulDiv(2, GetDpiForWindow(dialog), 96);
        InflateRect(&content, -edge, -edge);
    }
    FillRect(dc, &content, state.navigation.get());
    const auto scale = [dialog](RECT bounds) { MapDialogRect(dialog, &bounds); return bounds; };
    const auto dip = [dialog](int size) { return MulDiv(size, GetDpiForWindow(dialog), 96); };
    const RECT panel = scale({ 125, 3, 491, 293 });
    DrawSurface(dc, panel, state.surfaceColor, state.palette.divider, dip(20));

    const int saved = SaveDC(dc);
    if (const auto font = SendMessageW(dialog, WM_GETFONT, 0, 0))
        SelectObject(dc, reinterpret_cast<HFONT>(font));
    SetBkMode(dc, TRANSPARENT);
    const auto write = [&](const I18n::Text& text, RECT bounds, COLORREF color) {
        bounds = scale(bounds);
        SetTextColor(dc, color);
        DrawTextW(dc, text[state.language], -1, &bounds, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    };
    write(I18n::settingsNavLabel, { 18, 28, 112, 44 }, state.palette.subtitle);
    const auto divider = state.palette.divider;
    if (state.page == 2)
    {
        write(I18n::pluginIntro, { 152, 52, 466, 65 }, state.palette.subtitle);
        if (state.keywordRow >= 0)
            DrawSurface(dc, scale({ 358, 216, 466, 234 }), state.control,
                GetFocus() == GetDlgItem(dialog, IDC_PLUGIN_KEYWORD) ? state.palette.selectionIndicator : state.palette.line, dip(8));
        if (state.CredentialVisible())
        {
            const auto border = GetFocus() == GetDlgItem(dialog, IDC_PLUGIN_CREDENTIAL_KEY) ?
                state.palette.selectionIndicator : state.palette.line;
            DrawSurface(dc, scale({ 358, 236, 466, 254 }), state.control, border, dip(8));
        }
    }
    else
    {
        const bool appearance = state.page == 0;
        write(appearance ? I18n::appearanceIntro : I18n::interactionIntro,
            { 152, 52, 466, 65 }, state.palette.subtitle);
        write(appearance ? I18n::visualStyle : I18n::launcherBehavior,
            { 152, 73, 466, 84 }, state.palette.text);
        for (const int y : { 84, 118, 152, 186 })
        {
            if (!appearance && y != 84)
                break;
            auto line = scale({ 152, y, 466, y });
            ++line.bottom;
            FillSurface(dc, line, divider);
        }
        if (appearance)
        {
            const I18n::Text* descriptions[]{ &I18n::themeDetail, &I18n::backdropDetail, &I18n::themesDetail,
                &I18n::languageDetail };
            for (int row = 0; row < static_cast<int>(std::size(descriptions)); ++row)
                write(*descriptions[row], { 152, 104 + row * 34, 351, 117 + row * 34 }, state.palette.subtitle);
        }
        else
            write(I18n::hotkeyDetail, { 152, 104, 303, 117 }, state.palette.subtitle);
    }
    auto footer = scale({ 152, 257, 466, 257 });
    ++footer.bottom;
    FillSurface(dc, footer, divider);
    RestoreDC(dc, saved);
    EndPaint(dialog, &paint);
}

void DrawNavigationItem(const DRAWITEMSTRUCT& item, const DialogState& state)
{
    const HDC dc = item.hDC;
    const int saved = SaveDC(dc);
    const UINT dpi = GetDpiForWindow(item.hwndItem);
    const auto dip = [dpi](int size) { return MulDiv(size, dpi, 96); };
    const bool active = (item.itemState & ODS_SELECTED) != 0;
    const bool focused = (item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT);
    const auto& palette = state.palette;
    FillSurface(dc, item.rcItem, state.sidebar);
    RECT row = item.rcItem;
    InflateRect(&row, -dip(1), -dip(2));
    if (item.itemID < 3 + state.plugins.size())
    {
        const double position = state.motion.Active() ? state.motion.Position() : state.navigationRow;
        RECT indicator = row;
        OffsetRect(&indicator, 0, static_cast<int>((position - item.itemID) * (item.rcItem.bottom - item.rcItem.top)));
        const int clip = SaveDC(dc);
        IntersectClipRect(dc, item.rcItem.left, item.rcItem.top, item.rcItem.right, item.rcItem.bottom);
        DrawSurface(dc, indicator, palette.selection, palette.selection, dip(10));
        const int center = (indicator.top + indicator.bottom) / 2;
        const RECT marker{ indicator.left + dip(5), center - dip(7), indicator.left + dip(8), center + dip(7) };
        DrawSurface(dc, marker, palette.selectionIndicator, palette.selectionIndicator, dip(3));
        RestoreDC(dc, clip);
        if (focused && !active)
            DrawSurface(dc, row, state.sidebar, palette.line, dip(10));
    }
    if (item.itemID < 3 + state.plugins.size())
    {
        RECT text = row;
        text.left += dip(item.itemID < 3 ? 15 : 28);
        text.right -= dip(5);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, active ? palette.selectedText : palette.text);
        const auto* label = item.itemID >= 3 ? state.plugins[item.itemID - 3].names[static_cast<std::size_t>(state.language)].c_str() :
            (item.itemID == 0 ? I18n::appearance : item.itemID == 1 ? I18n::interaction : I18n::plugins)[state.language];
        DrawTextW(dc, label, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    RestoreDC(dc, saved);
}

void TogglePlugin(HWND list, int row, DialogState& state)
{
    if (row < 0 || static_cast<std::size_t>(row) >= state.plugins.size())
        return;
    const auto& id = state.plugins[row].id;
    const auto disabled = std::ranges::find(state.disabled, id);
    if (disabled == state.disabled.end())
        state.disabled.push_back(id);
    else
        state.disabled.erase(disabled);
    InvalidateRect(list, nullptr, FALSE);
}

LRESULT CALLBACK PluginListProc(HWND list, UINT message, WPARAM wparam, LPARAM lparam,
    UINT_PTR subclass, DWORD_PTR reference)
{
    auto& state = *reinterpret_cast<DialogState*>(reference);
    if (message == WM_KEYDOWN && wparam == VK_SPACE)
    {
        if (!(lparam & (1L << 30)))
            TogglePlugin(list, static_cast<int>(SendMessageW(list, LB_GETCURSEL, 0, 0)), state);
        return 0;
    }
    if (message == WM_CHAR && wparam == VK_SPACE)
        return 0;
    if (message == WM_LBUTTONUP)
    {
        RECT client{};
        GetClientRect(list, &client);
        const auto hit = SendMessageW(list, LB_ITEMFROMPOINT, 0, lparam);
        if (!HIWORD(hit) && GET_X_LPARAM(lparam) >= client.right - MulDiv(86, GetDpiForWindow(list), 96))
            TogglePlugin(list, LOWORD(hit), state);
    }
    if (message == WM_NCDESTROY)
        RemoveWindowSubclass(list, PluginListProc, subclass);
    return DefSubclassProc(list, message, wparam, lparam);
}

RECT DrawToggle(HDC dc, LONG right, int center, UINT dpi, const Palette& palette, bool enabled)
{
    const auto dip = [dpi](int n) { return MulDiv(n, dpi, 96); };
    const RECT track{ right - dip(38), center - dip(9), right, center + dip(9) };
    const auto fill = enabled ? palette.selectionIndicator : palette.results;
    DrawSurface(dc, track, fill, enabled ? fill : palette.line, dip(18));
    const int x = enabled ? track.right - dip(9) : track.left + dip(9);
    const RECT thumb{ x - dip(5), center - dip(5), x + dip(5), center + dip(5) };
    const auto luminance = 299 * GetRValue(fill) + 587 * GetGValue(fill) + 114 * GetBValue(fill);
    const auto ink = enabled ? (luminance > 145000 ? RGB(20, 20, 20) : RGB(255, 255, 255)) : palette.buttonText;
    DrawSurface(dc, thumb, ink, ink, dip(10));
    return track;
}

void DrawPluginRow(const DRAWITEMSTRUCT& item, const DialogState& state)
{
    FillSurface(item.hDC, item.rcItem, state.surfaceColor);
    if (item.itemID >= state.plugins.size())
        return;
    const auto& plugin = state.plugins[item.itemID];
    const auto& name = plugin.names[static_cast<std::size_t>(state.language)];
    const bool enabled = std::ranges::find(state.disabled, plugin.id) == state.disabled.end();
    const bool selected = (item.itemState & ODS_SELECTED) != 0;
    const bool focused = (item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT);
    const auto& palette = state.palette;
    const UINT dpi = GetDpiForWindow(item.hwndItem);
    const auto dip = [dpi](int size) { return MulDiv(size, dpi, 96); };
    const int saved = SaveDC(item.hDC);
    RECT card = item.rcItem;
    InflateRect(&card, -dip(2), -dip(2));
    const auto fill = selected ? palette.selection : state.surfaceColor;
    if (selected || focused)
        DrawSurface(item.hDC, card, fill, focused ? palette.line : fill, dip(10));
    else
    {
        RECT divider{ card.left + dip(12), card.bottom, card.right - dip(12), card.bottom + 1 };
        FillSurface(item.hDC, divider, palette.divider);
    }
    SetBkMode(item.hDC, TRANSPARENT);
    const int center = (card.top + card.bottom) / 2;
    RECT title{ card.left + dip(12), card.top + dip(3), card.right - dip(97), center + dip(2) };
    RECT meta{ title.left, center + dip(2), title.right, card.bottom - dip(3) };
    constexpr UINT flags = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX;
    SetTextColor(item.hDC, selected ? palette.selectedText : palette.text);
    DrawTextW(item.hDC, name.c_str(), -1, &title, flags);
    SetTextColor(item.hDC, palette.subtitle);
    const auto details = L"v" + plugin.version + L"   " + plugin.author + L"   " + plugin.date;
    DrawTextW(item.hDC, details.c_str(), -1, &meta, flags);
    DrawToggle(item.hDC, item.rcItem.right - dip(1), center, dpi, palette, enabled);
    RestoreDC(item.hDC, saved);
}

void DrawSettingsItem(const DRAWITEMSTRUCT& item, const DialogState& state)
{
    if (item.CtlID == IDC_SETTINGS_NAV)
    {
        DrawNavigationItem(item, state);
        return;
    }
    const auto& palette = state.palette;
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
    const auto fill = selected ? palette.selection : state.control;
    if (combo)
        FillSurface(dc, rect, fill);
    else
        Drawing::ButtonSurface(dc, rect, state.surfaceColor, fill, palette.line, radius);
    if (combo)
        rect.left += radius;
    if (!combo && (item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT))
    {
        DrawSurface(dc, item.rcItem, fill, palette.selectionIndicator, radius);
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, selected ? palette.selectedText : palette.text);
    DrawTextW(dc, text, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS |
        (combo ? DT_LEFT | DT_NOPREFIX : DT_CENTER));
    RestoreDC(dc, saved);
}

LRESULT DrawSettingsButton(const NMCUSTOMDRAW& item, const DialogState& state)
{
    if (item.dwDrawStage != CDDS_PREPAINT)
        return CDRF_DODEFAULT;
    const HDC dc = item.hdc;
    const auto& palette = state.palette;
    const HWND button = item.hdr.hwndFrom;
    const UINT dpi = GetDpiForWindow(button);
    const auto dip = [dpi](int size) { return MulDiv(size, dpi, 96); };
    const bool primary = item.hdr.idFrom == IDOK;
    const bool checked = SendMessageW(button, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const bool enabled = IsWindowEnabled(button);
    const bool focused = GetFocus() == button &&
        !(SendMessageW(button, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
    const int saved = SaveDC(dc);
    RECT label = item.rc;

    if (primary)
    {
        const auto fill = item.uItemState & (CDIS_HOT | CDIS_SELECTED) ? palette.selection : palette.selectionIndicator;
        const auto luminance = 299 * GetRValue(fill) + 587 * GetGValue(fill) + 114 * GetBValue(fill);
        FillSurface(dc, item.rc, state.surfaceColor);
        DrawSurface(dc, item.rc, fill, focused ? palette.text : fill, dip(8));
        SetTextColor(dc, luminance > 145000 ? RGB(0, 0, 0) : RGB(255, 255, 255));
    }
    else
    {
        FillSurface(dc, item.rc, state.surfaceColor);
        const RECT line{ label.left, label.top, label.right, label.top + 1 };
        FillSurface(dc, line, palette.divider);
        if (focused)
        {
            RECT focus = label;
            focus.top += dip(3);
            focus.bottom -= dip(3);
            DrawSurface(dc, focus, palette.selection, palette.selectionIndicator, dip(10));
        }
        const int center = (label.top + label.bottom) / 2;
        const auto track = DrawToggle(dc, label.right - dip(1), center, dpi, palette, checked && enabled);
        label.left += focused ? dip(7) : 0;
        label.right = track.left - dip(10);
        SetTextColor(dc, enabled ? palette.text : palette.subtitle);
        const I18n::Text* detail = &I18n::startupDetail;
        switch (item.hdr.idFrom)
        {
        case IDC_HIDE_ON_BLUR: detail = &I18n::blurDetail; break;
        case IDC_CLEAR_ON_HIDE: detail = &I18n::clearDetail; break;
        case IDC_SHOW_ICONS: detail = &I18n::iconsDetail; break;
        }
        RECT description = label;
        description.top = center;
        description.bottom = center + dip(21);
        const auto titleColor = GetTextColor(dc);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, palette.subtitle);
        DrawTextW(dc, (*detail)[state.language], -1, &description, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        SetTextColor(dc, titleColor);
        label.top = center - dip(21);
        label.bottom = center;
    }

    wchar_t text[128]{};
    GetWindowTextW(button, text, static_cast<int>(std::size(text)));
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, text, -1, &label, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS |
        (primary ? DT_CENTER : DT_LEFT));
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
        SetWindowLongPtrW(dialog, GWL_STYLE, GetWindowLongPtrW(dialog, GWL_STYLE) | WS_CLIPCHILDREN);
        state.language = settings.language;
        SendDlgItemMessageW(dialog, IDC_PLUGIN_CREDENTIAL_KEY, EM_SETLIMITTEXT, 256, 0);
        SendDlgItemMessageW(dialog, IDC_PLUGIN_KEYWORD, EM_SETLIMITTEXT, 16, 0);
        for (const auto* option : { L"MyMemory", L"DeepSeek" })
            SendDlgItemMessageW(dialog, IDC_TRANSLATION_PROVIDER, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(option));
        SendDlgItemMessageW(dialog, IDC_TRANSLATION_PROVIDER, CB_SETCURSEL,
            !settings.useMyMemory && !settings.PluginCredential(L"translation").empty() ? 1 : 0, 0);
        SendDlgItemMessageW(dialog, IDC_PLUGIN_CREDENTIAL_KEY, EM_SETCUEBANNER, FALSE,
            reinterpret_cast<LPARAM>(L"DeepSeek API key"));
        for (const auto& option : I18n::languages)
            SendDlgItemMessageW(dialog, IDC_LANGUAGE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(option.name));
        SendDlgItemMessageW(dialog, IDC_LANGUAGE, CB_SETCURSEL, static_cast<WPARAM>(state.language), 0);
        ApplyDialogLanguage(dialog, state, settings.theme, settings.backdrop);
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
            font.lfHeight = MulDiv(font.lfHeight, 20, 9);
            font.lfQuality = CLEARTYPE_QUALITY;
            state.heading.reset(CreateFontIndirectW(&font));
            if (state.heading)
            {
                for (const int id : { IDC_APPEARANCE_HEADING, IDC_INTERACTION_HEADING, IDC_PLUGINS_HEADING })
                    SendDlgItemMessageW(dialog, id, WM_SETFONT, reinterpret_cast<WPARAM>(state.heading.get()), FALSE);
            }
        }
        ApplyDialogTheme(dialog, state);
        state.pluginScrollbar.Attach(GetDlgItem(dialog, IDC_PLUGIN_LIST));
        state.pluginScrollbar.SetColors(state.surfaceColor, Drawing::Mix(state.surfaceColor, state.palette.text, 42));
        const HWND hotkey = GetDlgItem(dialog, IDC_HOTKEY);
        SetWindowSubclass(hotkey, DrawHotkeyField, 1, reinterpret_cast<DWORD_PTR>(&state));
        SetWindowLongPtrW(hotkey, GWL_EXSTYLE, GetWindowLongPtrW(hotkey, GWL_EXSTYLE) &
            ~(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
        SetWindowPos(hotkey, nullptr, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        for (const int id : { IDC_LANGUAGE, IDC_THEME, IDC_BACKDROP, IDC_TRANSLATION_PROVIDER })
            SetWindowSubclass(GetDlgItem(dialog, id), DrawComboField, 1, reinterpret_cast<DWORD_PTR>(&state));
        SetWindowSubclass(GetDlgItem(dialog, IDC_PLUGIN_LIST), PluginListProc, 1,
            reinterpret_cast<DWORD_PTR>(&state));
        ShowSettingsPage(dialog, state);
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
    if (message == WM_MEASUREITEM &&
        (wparam == IDC_LANGUAGE || wparam == IDC_THEME || wparam == IDC_BACKDROP || wparam == IDC_TRANSLATION_PROVIDER ||
            wparam == IDC_SETTINGS_NAV || wparam == IDC_PLUGIN_LIST))
    {
        auto& item = *reinterpret_cast<MEASUREITEMSTRUCT*>(lparam);
        RECT size{ 0, 0, 0, wparam == IDC_PLUGIN_LIST ? 24 : wparam == IDC_SETTINGS_NAV ? 21 : 16 };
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
        case WM_ERASEBKGND:
            return TRUE;
        case WM_TIMER:
            if (wparam == SettingsMotion::Timer)
            {
                visual->motion.Tick();
                InvalidateRect(GetDlgItem(dialog, IDC_SETTINGS_NAV), nullptr, FALSE);
                return TRUE;
            }
            break;
        case WM_ACTIVATE:
            if (LOWORD(wparam) == WA_INACTIVE)
            {
                visual->motion.Stop();
                InvalidateRect(GetDlgItem(dialog, IDC_SETTINGS_NAV), nullptr, FALSE);
            }
            break;
        case WM_DESTROY:
            visual->motion.Stop();
            break;
        case WM_CLOSE:
            DestroyWindow(dialog);
            return TRUE;
        case WM_NCDESTROY:
            SetWindowLongPtrW(dialog, DWLP_USER, 0);
            if (visual->owned)
                delete visual;
            break;
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
        case WM_DWMCOMPOSITIONCHANGED:
        case WM_DPICHANGED:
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
            if (id == IDC_SETTINGS_NAV)
                return reinterpret_cast<INT_PTR>(visual->navigation.get());
            const bool keyEdit = id == IDC_PLUGIN_CREDENTIAL_KEY || id == IDC_PLUGIN_KEYWORD;
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, id == IDC_SETTINGS_ERROR ? visual->palette.selectionIndicator : visual->palette.text);
            SetBkColor(dc, keyEdit ? visual->control : visual->surfaceColor);
            return reinterpret_cast<INT_PTR>(keyEdit ? visual->field.get() : visual->surface.get());
        }
        case WM_DRAWITEM:
        {
            const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lparam);
            if (item.CtlID == IDC_PLUGIN_LIST)
                DrawPluginRow(item, *visual);
            else
                DrawSettingsItem(item, *visual);
            return TRUE;
        }
        case WM_NOTIFY:
        {
            const auto& header = *reinterpret_cast<const NMHDR*>(lparam);
            if (header.code == NM_CUSTOMDRAW && (header.idFrom == IDOK ||
                (header.idFrom >= IDC_HIDE_ON_BLUR && header.idFrom <= IDC_SHOW_ICONS) ||
                header.idFrom == IDC_START_WITH_WINDOWS))
            {
                const auto& item = *reinterpret_cast<const NMCUSTOMDRAW*>(lparam);
                SetWindowLongPtrW(dialog, DWLP_MSGRESULT, DrawSettingsButton(item, *visual));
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
    case IDC_RESET_HOTKEY:
        if (HIWORD(wparam) == BN_CLICKED)
            SendDlgItemMessageW(dialog, IDC_HOTKEY, HKM_SETHOTKEY, MAKEWORD(VK_SPACE, HOTKEYF_ALT), 0);
        return TRUE;
    case IDC_PLUGIN_CREDENTIAL_KEY:
    case IDC_PLUGIN_KEYWORD:
        if (HIWORD(wparam) == EN_CHANGE)
            SetDlgItemTextW(dialog, IDC_SETTINGS_ERROR, L"");
        if (HIWORD(wparam) == EN_SETFOCUS || HIWORD(wparam) == EN_KILLFOCUS)
            InvalidateRect(dialog, nullptr, FALSE);
        return TRUE;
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
            SendDlgItemMessageW(dialog, IDC_SETTINGS_NAV, LB_SETCURSEL, 1, 0);
            ShowSettingsPage(dialog, state);
            MessageBoxW(dialog, I18n::invalidHotkey[state.language],
                L"ShiroLauncher", MB_OK | MB_ICONWARNING);
            SetFocus(GetDlgItem(dialog, IDC_HOTKEY));
            return TRUE;
        }
        SavePluginCredential(dialog, state);
        Settings updated{
            SelectedTheme(dialog),
            IsDlgButtonChecked(dialog, IDC_HIDE_ON_BLUR) == BST_CHECKED,
            IsDlgButtonChecked(dialog, IDC_CLEAR_ON_HIDE) == BST_CHECKED,
            IsDlgButtonChecked(dialog, IDC_SHOW_ICONS) == BST_CHECKED,
            modifiers, key, SelectedBackdrop(dialog), state.language, state.credentials, state.disabled, state.keywords,
            SendDlgItemMessageW(dialog, IDC_TRANSLATION_PROVIDER, CB_GETCURSEL, 0, 0) == 0
        };
        if (!updated.useMyMemory && updated.PluginCredential(L"translation").empty())
        {
            SendDlgItemMessageW(dialog, IDC_SETTINGS_NAV, LB_SETCURSEL, 2, 0);
            const auto translation = std::ranges::find(state.plugins, std::wstring(L"translation"), &PluginInfo::id);
            if (translation != state.plugins.end())
                SendDlgItemMessageW(dialog, IDC_PLUGIN_LIST, LB_SETCURSEL, translation - state.plugins.begin(), 0);
            ShowSettingsPage(dialog, state);
            SetDlgItemTextW(dialog, IDC_SETTINGS_ERROR, I18n::enterTranslationKey[state.language]);
            return TRUE;
        }
        for (std::size_t index = 0; index < state.plugins.size(); ++index)
        {
            const auto& plugin = state.plugins[index];
            const auto prefix = updated.PluginPrefix(plugin.id, plugin.defaultPrefix);
            auto token = prefix;
            if (token.ends_with(L' '))
                token.remove_suffix(1);
            std::wstring warning;
            if (!ValidPluginKeyword(token))
                warning = I18n::invalidKeyword[state.language];
            else if (!prefix.empty())
            {
                for (std::size_t peer = 0; peer < index; ++peer)
                {
                    const auto& other = state.plugins[peer];
                    const auto otherPrefix = updated.PluginPrefix(other.id, other.defaultPrefix);
                    if (otherPrefix.size() == prefix.size() && CompareStringOrdinal(prefix.data(),
                        static_cast<int>(prefix.size()), otherPrefix.data(), static_cast<int>(prefix.size()), TRUE) == CSTR_EQUAL)
                    {
                        warning = std::wstring(I18n::keywordInUse[state.language]) + L" · " + std::wstring(token) +
                            L" (" + other.names[static_cast<std::size_t>(state.language)] + L" / " +
                            plugin.names[static_cast<std::size_t>(state.language)] + L")";
                        break;
                    }
                }
            }
            if (!warning.empty())
            {
                SendDlgItemMessageW(dialog, IDC_SETTINGS_NAV, LB_SETCURSEL, 2, 0);
                SendDlgItemMessageW(dialog, IDC_PLUGIN_LIST, LB_SETCURSEL, index, 0);
                ShowSettingsPage(dialog, state);
                SetFocus(GetDlgItem(dialog, IDC_PLUGIN_KEYWORD));
                SetDlgItemTextW(dialog, IDC_SETTINGS_ERROR, warning.c_str());
                return TRUE;
            }
        }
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
                    MessageBoxW(dialog, I18n::startupFailed[state.language],
                        L"ShiroLauncher", MB_OK | MB_ICONERROR);
                }
            }
            DestroyWindow(dialog);
        }
        return TRUE;
    }
    case IDCANCEL:
        DestroyWindow(dialog);
        return TRUE;
    case IDC_PLUGIN_LIST:
        if (HIWORD(wparam) == LBN_SELCHANGE)
            ShowPluginCredential(dialog, *visual);
        return TRUE;
    case IDC_SETTINGS_NAV:
        if (HIWORD(wparam) == LBN_SELCHANGE)
        {
            const auto next = SendDlgItemMessageW(dialog, IDC_SETTINGS_NAV, LB_GETCURSEL, 0, 0);
            if (next >= 0 && next != visual->navigationRow)
            {
                visual->motion.Start(dialog, visual->navigationRow, static_cast<int>(next));
            }
            SendMessageW(dialog, WM_SETREDRAW, FALSE, 0);
            ShowSettingsPage(dialog, *visual);
            SendMessageW(dialog, WM_SETREDRAW, TRUE, 0);
            visual->pluginScrollbar.Refresh();
            RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        }
        return TRUE;
    case IDC_THEME:
        if (HIWORD(wparam) == CBN_DROPDOWN)
            FillThemes(dialog, SelectedTheme(dialog), visual->language);
        else if (HIWORD(wparam) == CBN_SELCHANGE)
            ApplyDialogTheme(dialog, *visual);
        return TRUE;
    case IDC_LANGUAGE:
        if (HIWORD(wparam) == CBN_SELCHANGE)
        {
            const auto choice = SendDlgItemMessageW(dialog, IDC_LANGUAGE, CB_GETCURSEL, 0, 0);
            if (choice >= 0 && choice < static_cast<LRESULT>(I18n::languages.size()))
            {
                visual->language = static_cast<I18n::Language>(choice);
                ApplyDialogLanguage(dialog, *visual, SelectedTheme(dialog), SelectedBackdrop(dialog));
            }
        }
        return TRUE;
    case IDC_BACKDROP:
        if (HIWORD(wparam) == CBN_SELCHANGE)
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
            MessageBoxW(dialog, I18n::themesFolderFailed[visual->language], L"ShiroLauncher", MB_OK | MB_ICONERROR);
        return TRUE;
    }
    }
    return FALSE;
}
}

HWND OpenLauncherSettings(const Settings& settings, std::vector<PluginInfo> plugins,
    std::function<const wchar_t*(const Settings&)> apply)
{
    const auto state = new DialogState{ settings, std::move(apply), LauncherPalette(settings.theme),
        settings.language, 0, std::move(plugins), settings.disabledPlugins, settings.pluginCredentials };
    state->keywords = settings.pluginPrefixes;
    const HWND dialog = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), nullptr,
        SettingsDialog, reinterpret_cast<LPARAM>(state));
    if (dialog)
        state->owned = true;
    else
        delete state;
    return dialog;
}

void SelectLauncherSettingsTheme(HWND dialog, const std::wstring& theme)
{
    const auto state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!state)
        return;
    FillThemes(dialog, theme, state->language);
    ApplyDialogTheme(dialog, *state);
}
