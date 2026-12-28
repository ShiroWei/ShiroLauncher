#include "Settings.h"
#include "WindowPlacement.h"
#include "ThemedScrollbar.h"
#include "SettingsMotion.h"
#include "PluginIdentifier.h"
#include "PluginCatalog.h"
#include <windowsx.h>
#include "Drawing.h"
#include "resource.h"
#include <shellapi.h>

#include <shlobj.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <wincrypt.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>

namespace
{
std::wstring SanitizeFontFamily(std::wstring value);

struct NamedPalette
{
    const wchar_t* name;
    Palette palette;
};

constexpr Palette light{ false, RGB(243, 243, 243), RGB(243, 243, 243), RGB(197, 197, 197),
    RGB(27, 27, 27), RGB(97, 97, 97), RGB(243, 243, 243), RGB(27, 27, 27),
    RGB(229, 229, 229), RGB(27, 27, 27), RGB(0, 103, 192), RGB(97, 97, 97), RGB(97, 97, 97),
    RGB(218, 218, 218), RGB(91, 91, 91), RGB(224, 224, 224) };

constexpr Palette dark{ true, RGB(32, 32, 32), RGB(32, 32, 32), RGB(69, 69, 69),
    RGB(249, 249, 249), RGB(173, 173, 173), RGB(32, 32, 32), RGB(249, 249, 249),
    RGB(50, 50, 50), RGB(249, 249, 249), RGB(96, 205, 255), RGB(173, 173, 173), RGB(173, 173, 173),
    RGB(57, 57, 57), RGB(195, 195, 195), RGB(58, 58, 58) };

// Built-in theme palettes are mapped into the launcher's 16-color surface.
// They are inspired by the projects listed in THIRD_PARTY_NOTICES.md.
constexpr Palette nord{ true, RGB(46, 52, 64), RGB(59, 66, 82), RGB(76, 86, 106),
    RGB(236, 239, 244), RGB(136, 192, 208), RGB(46, 52, 64), RGB(216, 222, 233),
    RGB(67, 76, 94), RGB(236, 239, 244), RGB(136, 192, 208), RGB(129, 161, 193),
    RGB(129, 161, 193), RGB(67, 76, 94), RGB(216, 222, 233), RGB(67, 76, 94) };

constexpr Palette mapleDark{ true, RGB(30, 30, 31), RGB(30, 30, 31), RGB(68, 68, 75),
    RGB(203, 213, 225), RGB(143, 199, 255), RGB(30, 30, 31), RGB(203, 213, 225),
    RGB(51, 65, 85), RGB(203, 213, 225), RGB(141, 190, 116), RGB(153, 153, 153),
    RGB(153, 153, 153), RGB(68, 68, 75), RGB(203, 213, 225), RGB(45, 58, 75) };

constexpr Palette mapleLight{ false, RGB(250, 250, 249), RGB(255, 255, 254), RGB(217, 222, 230),
    RGB(71, 85, 105), RGB(5, 133, 168), RGB(255, 255, 254), RGB(71, 85, 105),
    RGB(225, 231, 219), RGB(71, 85, 105), RGB(133, 152, 124), RGB(128, 128, 128),
    RGB(128, 128, 128), RGB(217, 223, 211), RGB(71, 85, 105), RGB(225, 231, 219) };

constexpr Palette atomDark{ true, RGB(40, 44, 52), RGB(40, 44, 52), RGB(62, 68, 81),
    RGB(171, 178, 191), RGB(97, 175, 239), RGB(40, 44, 52), RGB(171, 178, 191),
    RGB(62, 68, 81), RGB(255, 255, 255), RGB(97, 175, 239), RGB(92, 99, 112),
    RGB(127, 132, 142), RGB(62, 68, 81), RGB(171, 178, 191), RGB(62, 68, 81) };

constexpr Palette atomLight{ false, RGB(250, 250, 250), RGB(255, 255, 255), RGB(219, 219, 220),
    RGB(56, 58, 66), RGB(64, 120, 242), RGB(250, 250, 250), RGB(56, 58, 66),
    RGB(229, 229, 230), RGB(56, 58, 66), RGB(64, 120, 242), RGB(160, 161, 167),
    RGB(105, 108, 119), RGB(219, 219, 220), RGB(56, 58, 66), RGB(229, 229, 230) };

constexpr Palette thingsLight{ false, RGB(255, 255, 255), RGB(255, 255, 255), RGB(235, 237, 240),
    RGB(34, 34, 34), RGB(46, 128, 242), RGB(255, 255, 255), RGB(34, 34, 34),
    RGB(226, 229, 233), RGB(34, 34, 34), RGB(46, 128, 242), RGB(112, 112, 112),
    RGB(112, 112, 112), RGB(235, 237, 240), RGB(112, 112, 112), RGB(246, 247, 248) };

constexpr Palette thingsDark{ true, RGB(28, 33, 39), RGB(28, 33, 39), RGB(53, 57, 62),
    RGB(218, 218, 218), RGB(2, 122, 255), RGB(28, 33, 39), RGB(218, 218, 218),
    RGB(44, 49, 60), RGB(218, 218, 218), RGB(2, 122, 255), RGB(102, 102, 102),
    RGB(102, 102, 102), RGB(53, 57, 62), RGB(218, 218, 218), RGB(40, 44, 52) };

constexpr Palette githubLight{ false, RGB(255, 255, 255), RGB(250, 251, 252), RGB(225, 228, 232),
    RGB(36, 41, 46), RGB(33, 136, 255), RGB(255, 255, 255), RGB(36, 41, 46),
    RGB(226, 229, 233), RGB(47, 54, 61), RGB(33, 136, 255), RGB(106, 115, 125),
    RGB(106, 115, 125), RGB(225, 228, 232), RGB(88, 96, 105), RGB(209, 213, 218) };

constexpr Palette githubDark{ true, RGB(36, 41, 46), RGB(47, 54, 61), RGB(68, 77, 86),
    RGB(225, 228, 232), RGB(121, 184, 255), RGB(36, 41, 46), RGB(225, 228, 232),
    RGB(57, 65, 74), RGB(225, 228, 232), RGB(249, 130, 108), RGB(149, 157, 165),
    RGB(149, 157, 165), RGB(68, 77, 86), RGB(209, 213, 218), RGB(47, 54, 61) };

constexpr NamedPalette builtinThemes[]{
    { L"Nord", nord },
    { L"Maple Dark", mapleDark },
    { L"Maple Light", mapleLight },
    { L"Atom One Dark", atomDark },
    { L"Atom One Light", atomLight },
    { L"Things Light", thingsLight },
    { L"Things Dark", thingsDark },
    { L"GitHub Light", githubLight },
    { L"GitHub Dark", githubDark }
};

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
    for (const auto& theme : builtinThemes)
        names.emplace_back(theme.name);
    const auto builtinCount = names.size();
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
    std::sort(names.begin() + static_cast<std::ptrdiff_t>(builtinCount), names.end());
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
    for (const auto& entry : builtinThemes)
        if (SameName(theme, entry.name))
            return entry.palette;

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

bool Settings::PluginOption(std::wstring_view id, std::wstring_view key, bool fallback) const
{
    const auto plugin = pluginOptions.find(id);
    if (plugin == pluginOptions.end())
        return fallback;
    const auto option = plugin->second.find(key);
    return option == plugin->second.end() ? fallback : option->second;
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
    // An existing profile keeps its previous behavior, including an empty DisabledPlugins list.
    std::error_code profileError;
    const bool freshProfile = !std::filesystem::exists(file, profileError) && !profileError;
    if (freshProfile)
    {
        for (const auto& plugin : bundledPlugins)
            if (!plugin.enabledByDefault)
                settings.disabledPlugins.emplace_back(plugin.id);
    }
    settings.useMyMemory = GetPrivateProfileIntW(L"Launcher", L"UseMyMemory", freshProfile ? 1 : 0, file.c_str()) != 0;
    settings.animations = GetPrivateProfileIntW(L"Launcher", L"Animations", 1, file.c_str()) != 0;
    const auto provider = ReadValue(file, L"Launcher", L"HeaderProvider", L"!");
    if (provider != L"!")
        settings.headerProvider = IsPluginIdentifier(provider) ? provider : L"";
    settings.uiFontFamily = SanitizeFontFamily(ReadValue(file, L"Launcher", L"UiFontFamily"));
    settings.uiFontSize = std::clamp<int>(GetPrivateProfileIntW(L"Launcher", L"UiFontSize", 13, file.c_str()), 9, 18);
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
    constexpr wchar_t optionsSection[] = L"PluginOptions";
    std::vector<wchar_t> options(32768);
    GetPrivateProfileStringW(optionsSection, nullptr, L"", options.data(),
        static_cast<DWORD>(options.size()), file.c_str());
    for (const wchar_t* key = options.data(); *key; key += std::char_traits<wchar_t>::length(key) + 1)
    {
        std::wstring_view entry(key);
        const auto dot = entry.find(L'.');
        if (dot == std::wstring_view::npos)
            continue;
        const auto id = entry.substr(0, dot);
        const auto option = entry.substr(dot + 1);
        if (!IsPluginIdentifier(id) || !IsPluginOption(option))
            continue;
        settings.pluginOptions[std::wstring(id)][std::wstring(option)] =
            GetPrivateProfileIntW(optionsSection, key, 1, file.c_str()) != 0;
    }
    if (provider == L"!")
    {
        // Preserve the previous built-in panel's preferences on the first save.
        const auto display = GetPrivateProfileIntW(L"Status", L"Display", 3, file.c_str());
        if (display <= 2)
        {
            if (display == 0)
                settings.headerProvider.clear();
            auto& legacy = settings.pluginOptions[L"header-status"];
            legacy.try_emplace(L"performance", display == 2);
            const std::pair<const wchar_t*, const wchar_t*> keysToMigrate[]{
                { L"Clock24Hour", L"clock24Hour" }, { L"ClockSeconds", L"clockSeconds" },
                { L"ClockYear", L"clockYear" }, { L"ClockMonth", L"clockMonth" },
                { L"ClockDay", L"clockDay" }, { L"ClockWeekday", L"clockWeekday" },
                { L"GpuTemperature", L"gpuTemperature" }
            };
            for (const auto& [oldKey, key] : keysToMigrate)
            {
                const auto value = GetPrivateProfileIntW(L"Status", oldKey, 2, file.c_str());
                if (value <= 1)
                    legacy.try_emplace(key, value == 1);
            }
        }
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
        L"\r\nHotkeyKey=" + std::to_wstring(settings.hotkeyKey) +
        L"\r\nAnimations=" + (settings.animations ? L"1" : L"0") +
        L"\r\nUiFontFamily=" + SanitizeFontFamily(settings.uiFontFamily) +
        L"\r\nUiFontSize=" + std::to_wstring(std::clamp(settings.uiFontSize, 9, 18)) + L"\r\n";
    content += settings.useMyMemory ? L"UseMyMemory=1\r\n" : L"UseMyMemory=0\r\n";
    content += L"HeaderProvider=" + settings.headerProvider + L"\r\n";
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
    content += L"\r\n[PluginOptions]\r\n";
    for (const auto& [id, options] : settings.pluginOptions)
        for (const auto& [option, value] : options)
            content += id + L"." + option + L"=" + (value ? L"1" : L"0") + L"\r\n";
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

enum class StartupValue { Missing, Present, Error };

std::wstring CurrentExecutable()
{
    std::wstring path(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!length || length >= path.size())
        return {};
    path.resize(length);
    return path;
}

StartupValue ReadStartupValue(std::wstring& command)
{
    command.clear();
    DWORD type = 0;
    DWORD size = 0;
    const LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, startupKey, startupName,
        RRF_RT_ANY, &type, nullptr, &size);
    if (status == ERROR_FILE_NOT_FOUND)
        return StartupValue::Missing;
    if (status != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || !size)
        return status == ERROR_SUCCESS ? StartupValue::Present : StartupValue::Error;
    std::vector<wchar_t> value(size / sizeof(wchar_t) + 1);
    DWORD capacity = static_cast<DWORD>(value.size() * sizeof(wchar_t));
    if (RegGetValueW(HKEY_CURRENT_USER, startupKey, startupName, RRF_RT_ANY, &type,
            value.data(), &capacity) != ERROR_SUCCESS)
        return StartupValue::Error;
    value.back() = L'\0';
    command = value.data();
    return StartupValue::Present;
}

std::wstring SanitizeFontFamily(std::wstring value)
{
    value.erase(std::remove_if(value.begin(), value.end(), [](wchar_t c) {
        return c == L'\r' || c == L'\n' || c == L'\0';
    }), value.end());
    const auto first = value.find_first_not_of(L" \t");
    if (first == std::wstring::npos)
        return {};
    value = value.substr(first, value.find_last_not_of(L" \t") - first + 1);
    if (value.size() > 128)
        value.resize(128);
    return value;
}

HWND SettingControl(HWND dialog, int id);

void FillThemes(HWND dialog, const std::wstring& current, I18n::Language language)
{
    const HWND list = SettingControl(dialog, IDC_THEME);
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
    const HWND list = SettingControl(dialog, IDC_THEME);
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
    bool CredentialVisible() const { return credentialRow >= 0; }
    COLORREF sidebar{};
    COLORREF card{};
    COLORREF control{};
    COLORREF surfaceColor{};
    bool glass{};
    bool translationSelected{};
    HWND viewport{};
    int scroll{};
    std::wstring search;
    std::map<int, int> searchOffsets;
    int searchHeight{};
    ThemedScrollbar documentScrollbar;
    std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)> surface{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)> navigation{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)> field{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> heading{ nullptr, DeleteObject };
    std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> labelFont{ nullptr, DeleteObject };
};

constexpr UINT showSettingsDialog = WM_APP + 1;

HWND SettingControl(HWND dialog, int id)
{
    const auto control = GetDlgItem(dialog, id);
    return control ? control : GetDlgItem(GetDlgItem(dialog, IDC_SETTINGS_DOCUMENT), id);
}

LRESULT SendSetting(HWND dialog, int id, UINT message, WPARAM wp, LPARAM lp)
{
    return SendMessageW(SettingControl(dialog, id), message, wp, lp);
}

void SetSettingText(HWND dialog, int id, const wchar_t* text)
{
    SetWindowTextW(SettingControl(dialog, id), text);
}

UINT GetSettingText(HWND dialog, int id, wchar_t* text, int size)
{
    return GetWindowTextW(SettingControl(dialog, id), text, size);
}

void CheckSetting(HWND dialog, int id, UINT value) { SendSetting(dialog, id, BM_SETCHECK, value, 0); }
LRESULT CheckedSetting(HWND dialog, int id) { return SendSetting(dialog, id, BM_GETCHECK, 0, 0); }

void ApplyDialogLanguage(HWND dialog, const DialogState& state, const std::wstring& theme, Settings::Backdrop material)
{
    const auto language = state.language;
    SetWindowTextW(dialog, I18n::settings[language]);
    SendSetting(dialog, IDC_SETTINGS_SEARCH, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(I18n::searchSettings[language]));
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
        SetSettingText(dialog, id, (*text)[language]);
    const HWND pluginList = SettingControl(dialog, IDC_PLUGIN_LIST);
    const auto selected = SendMessageW(pluginList, LB_GETCURSEL, 0, 0);
    SendMessageW(pluginList, LB_RESETCONTENT, 0, 0);
    for (const auto& plugin : state.plugins)
        SendMessageW(pluginList, LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(plugin.names[static_cast<std::size_t>(language)].c_str()));
    SendMessageW(pluginList, LB_SETCURSEL, selected, 0);
    const HWND navigation = SettingControl(dialog, IDC_SETTINGS_NAV);
    SendMessageW(navigation, LB_RESETCONTENT, 0, 0);
    for (const auto* text : { &I18n::appearance, &I18n::interaction, &I18n::plugins })
        SendMessageW(navigation, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>((*text)[language]));
    for (const auto& plugin : state.plugins)
        SendMessageW(navigation, LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(plugin.names[static_cast<std::size_t>(language)].c_str()));
    SendMessageW(navigation, LB_SETCURSEL, state.navigationRow, 0);
    FillThemes(dialog, theme, language);
    const HWND backdrop = SettingControl(dialog, IDC_BACKDROP);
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
        GetSettingText(dialog, IDC_PLUGIN_KEYWORD, value, static_cast<int>(std::size(value)));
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
    GetSettingText(dialog, IDC_PLUGIN_CREDENTIAL_KEY, text, static_cast<int>(std::size(text)));
    const std::wstring_view raw(text);
    const auto first = raw.find_first_not_of(L" \t");
    if (first == raw.npos)
        state.credentials.erase(id);
    else
        state.credentials[id] = raw.substr(first, raw.find_last_not_of(L" \t") - first + 1);
}

void ShowPluginCredential(HWND dialog, DialogState& state)
{
    const auto selected = SendSetting(dialog, IDC_PLUGIN_LIST, LB_GETCURSEL, 0, 0);
    int row = -1;
    if (selected >= 0 && static_cast<std::size_t>(selected) < state.plugins.size() &&
        !state.plugins[selected].credentialLabel.empty())
        row = static_cast<int>(selected);
    const int pluginRow = selected >= 0 && static_cast<std::size_t>(selected) < state.plugins.size() ?
        static_cast<int>(selected) : -1;
    const int keywordRow = pluginRow >= 0 && state.plugins[pluginRow].hasSearch ? pluginRow : -1;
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
            SetSettingText(dialog, IDC_PLUGIN_KEYWORD, keyword.c_str());
        }
        state.credentialRow = row;
        if (row >= 0)
        {
            const auto& plugin = state.plugins[row];
            const auto credential = state.credentials.find(plugin.id);
            SetSettingText(dialog, IDC_PLUGIN_CREDENTIAL_LABEL, plugin.credentialLabel.c_str());
            SetSettingText(dialog, IDC_PLUGIN_CREDENTIAL_KEY, credential == state.credentials.end() ? L"" : credential->second.c_str());
        }
        else
            SetSettingText(dialog, IDC_PLUGIN_CREDENTIAL_KEY, L"");
    }
    for (const int id : { IDC_PLUGIN_CREDENTIAL_LABEL, IDC_PLUGIN_CREDENTIAL_KEY })
        ShowWindow(SettingControl(dialog, id), state.CredentialVisible() ? SW_SHOWNA : SW_HIDE);
    for (const int id : { IDC_PLUGIN_KEYWORD_LABEL, IDC_PLUGIN_KEYWORD })
        ShowWindow(SettingControl(dialog, id), state.keywordRow >= 0 ? SW_SHOWNA : SW_HIDE);
    const auto heading = SettingControl(dialog, IDC_PLUGIN_DETAIL);
    if (pluginRow >= 0)
        SetWindowTextW(heading, state.plugins[pluginRow].names[static_cast<std::size_t>(state.language)].c_str());
    ShowWindow(heading, pluginRow >= 0 ? SW_SHOWNA : SW_HIDE);
    state.translationSelected = pluginRow >= 0 && state.plugins[pluginRow].id == L"translation";
    if (state.translationSelected)
        ShowWindow(SettingControl(dialog, IDC_PLUGIN_CREDENTIAL_LABEL), SW_HIDE);
    for (const int id : { IDC_TRANSLATION_PROVIDER_LABEL, IDC_TRANSLATION_PROVIDER })
        ShowWindow(SettingControl(dialog, id), state.translationSelected ? SW_SHOWNA : SW_HIDE);
    InvalidateRect(dialog, nullptr, FALSE);
}

struct DocumentControl { int id, x, y, width, height; };

constexpr int appearanceStart = 32;
constexpr int appearanceStride = 44;
constexpr int interactionTop = 221;
constexpr int hotkeyStart = interactionTop + 29;
constexpr int behaviorStart = hotkeyStart + 44;
constexpr int behaviorStride = 29;
constexpr int pluginsTop = behaviorStart + 4 * behaviorStride + 13;
constexpr int pluginDetailTop = pluginsTop + 142;
constexpr int keywordTop = pluginDetailTop + 33;
constexpr int providerTop = pluginDetailTop + 69;

constexpr DocumentControl documentControls[]{
    { IDC_APPEARANCE_HEADING, 20, 7, 313, 20 },
    { IDC_THEME_LABEL, 20, appearanceStart, 292, 11 }, { IDC_THEME, 20, appearanceStart + 22, 118, 86 },
    { IDC_BACKDROP_LABEL, 20, appearanceStart + appearanceStride, 292, 11 },
    { IDC_BACKDROP, 20, appearanceStart + appearanceStride + 22, 118, 86 },
    { IDC_THEME_FOLDER_LABEL, 20, appearanceStart + 2 * appearanceStride, 292, 11 },
    { IDC_THEMES_FOLDER, 20, appearanceStart + 2 * appearanceStride + 22, 84, 15 },
    { IDC_LANGUAGE_LABEL, 20, appearanceStart + 3 * appearanceStride, 292, 11 },
    { IDC_LANGUAGE, 20, appearanceStart + 3 * appearanceStride + 22, 118, 94 },
    { IDC_INTERACTION_HEADING, 20, interactionTop + 7, 313, 20 },
    { IDC_HOTKEY_LABEL, 20, hotkeyStart, 292, 11 }, { IDC_HOTKEY, 20, hotkeyStart + 22, 118, 15 },
    { IDC_RESET_HOTKEY, 144, hotkeyStart + 22, 72, 15 },
    { IDC_HIDE_ON_BLUR, 20, behaviorStart, 304, behaviorStride },
    { IDC_CLEAR_ON_HIDE, 20, behaviorStart + behaviorStride, 304, behaviorStride },
    { IDC_SHOW_ICONS, 20, behaviorStart + 2 * behaviorStride, 304, behaviorStride },
    { IDC_START_WITH_WINDOWS, 20, behaviorStart + 3 * behaviorStride, 304, behaviorStride },
    { IDC_PLUGINS_HEADING, 20, pluginsTop + 7, 313, 20 },
    { IDC_PLUGIN_LIST, 20, pluginsTop + 28, 304, 110 }, { IDC_NO_PLUGINS, 20, pluginsTop + 28, 304, 17 },
    { IDC_PLUGIN_DETAIL, 20, pluginDetailTop + 7, 313, 20 },
    { IDC_PLUGIN_KEYWORD_LABEL, 20, keywordTop, 302, 11 }, { IDC_PLUGIN_KEYWORD, 24, keywordTop + 14, 110, 12 },
    { IDC_TRANSLATION_PROVIDER_LABEL, 20, providerTop, 292, 11 },
    { IDC_TRANSLATION_PROVIDER, 20, providerTop + 13, 118, 48 },
    { IDC_PLUGIN_CREDENTIAL_LABEL, 152, providerTop, 146, 11 },
    { IDC_PLUGIN_CREDENTIAL_KEY, 156, providerTop + 14, 138, 12 }
};

struct SearchableSetting
{
    int first, last;
    const I18n::Text& title;
    const I18n::Text& description;
    std::wstring_view key;
};

constexpr SearchableSetting searchableSettings[]{
    { appearanceStart, appearanceStart + appearanceStride, I18n::theme, I18n::themeDetail, L"appearance theme dark light 深色 浅色" },
    { appearanceStart + appearanceStride, appearanceStart + 2 * appearanceStride, I18n::material, I18n::backdropDetail, L"appearance backdrop material mica acrylic 透明 毛玻璃" },
    { appearanceStart + 2 * appearanceStride, appearanceStart + 3 * appearanceStride, I18n::customThemes, I18n::themesDetail, L"appearance themes folder 主题" },
    { appearanceStart + 3 * appearanceStride, interactionTop, I18n::languageLabel, I18n::languageDetail, L"appearance language i18n 语言" },
    { hotkeyStart, behaviorStart, I18n::hotkey, I18n::hotkeyDetail, L"interaction hotkey shortcut 热键 快捷键" },
    { behaviorStart, behaviorStart + behaviorStride, I18n::hideOnBlur, I18n::blurDetail, L"interaction hideOnBlur" },
    { behaviorStart + behaviorStride, behaviorStart + 2 * behaviorStride, I18n::clearOnHide, I18n::clearDetail, L"interaction clearOnHide" },
    { behaviorStart + 2 * behaviorStride, behaviorStart + 3 * behaviorStride, I18n::showIcons, I18n::iconsDetail, L"interaction showIcons icons 图标" },
    { behaviorStart + 3 * behaviorStride, pluginsTop, I18n::startup, I18n::startupDetail, L"interaction startup autostart 自启" },
    { pluginsTop, pluginDetailTop, I18n::plugins, I18n::pluginIntro, L"plugins extensions 插件" },
    { pluginDetailTop, providerTop + 33, I18n::pluginKeyword, I18n::translationProvider, L"keyword provider mymemory deepseek 唤醒词 翻译" }
};

bool IncludesSetting(std::wstring_view text, std::wstring_view query)
{
    for (std::size_t i = 0; i + query.size() <= text.size(); ++i)
        if (CompareStringOrdinal(text.data() + i, static_cast<int>(query.size()), query.data(),
            static_cast<int>(query.size()), TRUE) == CSTR_EQUAL)
            return true;
    return false;
}

const SearchableSetting* SearchGroup(int y)
{
    const auto item = std::ranges::find_if(searchableSettings,
        [y](const SearchableSetting& row) { return y >= row.first && y < row.last; });
    return item == std::end(searchableSettings) ? nullptr : item;
}

int SectionTop(HWND dialog, int section)
{
    constexpr int positions[]{ 0, interactionTop, pluginsTop, pluginDetailTop };
    RECT coordinates{ 0, 0, 0, positions[std::clamp(section, 0, 3)] };
    MapDialogRect(dialog, &coordinates);
    return coordinates.bottom;
}

void PaintDocument(HWND viewport, HWND dialog, const DialogState& state, HDC dc);

void ScrollDocument(HWND dialog, DialogState& state, int value)
{
    if (!state.viewport)
        return;
    RECT client{};
    GetClientRect(state.viewport, &client);
    RECT searchSize{ 0, 0, 0, state.searchHeight };
    MapDialogRect(dialog, &searchSize);
    const int limit = state.search.empty() ? SectionTop(dialog, state.keywordRow >= 0 ? 3 : 2) :
        std::max<LONG>(0, searchSize.bottom - client.bottom);
    state.scroll = std::clamp(value, 0, limit);
    SCROLLINFO info{ sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS, 0, limit + client.bottom - 1,
        static_cast<UINT>(client.bottom), state.scroll };
    constexpr UINT moveFlags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_NOREDRAW;
    auto batch = BeginDeferWindowPos(static_cast<int>(std::size(documentControls)));
    for (const auto& layout : documentControls)
    {
        int y = layout.y;
        if (!state.search.empty())
        {
            const auto group = SearchGroup(y);
            const auto offset = group ? state.searchOffsets.find(group->first) : state.searchOffsets.end();
            if (offset == state.searchOffsets.end())
                continue;
            y += offset->second;
        }
        RECT size{ layout.x, y, layout.width, layout.height };
        MapDialogRect(dialog, &size);
        const auto hwnd = SettingControl(dialog, layout.id);
        if (batch)
            batch = DeferWindowPos(batch, hwnd, nullptr, size.left, size.top - state.scroll,
                size.right, size.bottom, moveFlags);
        else
            SetWindowPos(hwnd, nullptr, size.left, size.top - state.scroll, size.right, size.bottom,
                moveFlags);
    }
    if (batch)
        EndDeferWindowPos(batch);
    state.documentScrollbar.SetDocumentRange(info);
    state.pluginScrollbar.Refresh();
    RedrawWindow(state.viewport, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

LRESULT CALLBACK SettingsDocumentProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
{
    auto& state = *reinterpret_cast<DialogState*>(data);
    const HWND dialog = GetParent(hwnd);
    switch (message)
    {
    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, SettingsDocumentProc, id);
        break;
    case WM_COMMAND: case WM_NOTIFY: case WM_DRAWITEM: case WM_MEASUREITEM:
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN:
        return SendMessageW(dialog, message, wp, lp);
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint{};
        const auto dc = BeginPaint(hwnd, &paint);
        PaintDocument(hwnd, dialog, state, dc);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_PRINTCLIENT:
        PaintDocument(hwnd, dialog, state, reinterpret_cast<HDC>(wp));
        return 0;
    case WM_MOUSEWHEEL:
        ScrollDocument(dialog, state, state.scroll - MulDiv(GET_WHEEL_DELTA_WPARAM(wp), 64, WHEEL_DELTA));
        break;
    case WM_VSCROLL:
    {
        RECT rect{};
        GetClientRect(hwnd, &rect);
        int target = state.scroll;
        switch (LOWORD(wp))
        {
        case SB_LINEUP: target -= 32; break;
        case SB_LINEDOWN: target += 32; break;
        case SB_PAGEUP: target -= rect.bottom; break;
        case SB_PAGEDOWN: target += rect.bottom; break;
        case SB_THUMBPOSITION: case SB_THUMBTRACK: target = HIWORD(wp); break;
        case SB_TOP: target = 0; break;
        case SB_BOTTOM: target = INT_MAX; break;
        }
        ScrollDocument(dialog, state, target);
        break;
    }
    default:
        return DefSubclassProc(hwnd, message, wp, lp);
    }
    if ((message == WM_MOUSEWHEEL || message == WM_VSCROLL) && state.search.empty())
    {
        int section = 0;
        while (section < 2 && state.scroll >= SectionTop(dialog, section + 1) - 8)
            ++section;
        if (state.scroll >= SectionTop(dialog, 3) - 12 && state.keywordRow >= 0)
            section = state.keywordRow + 3;
        state.motion.Stop();
        state.navigationRow = section;
        SendSetting(dialog, IDC_SETTINGS_NAV, LB_SETCURSEL, section, 0);
        InvalidateRect(SettingControl(dialog, IDC_SETTINGS_NAV), nullptr, FALSE);
        return 0;
    }
    if (message == WM_MOUSEWHEEL || message == WM_VSCROLL)
        return 0;
    return DefSubclassProc(hwnd, message, wp, lp);
}

void InitializeSettingsDocument(HWND dialog, DialogState& state)
{
    RECT bounds{ 120, 31, 481, 254 };
    MapDialogRect(dialog, &bounds);
    const auto instance = GetModuleHandleW(nullptr);
    WNDCLASSW content{};
    content.hInstance = instance;
    content.lpszClassName = L"ShiroLauncher.SettingsDocument";
    content.lpfnWndProc = DefWindowProcW;
    content.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&content) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return;
    state.viewport = CreateWindowExW(WS_EX_CONTROLPARENT | WS_EX_COMPOSITED, content.lpszClassName, nullptr,
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, bounds.left, bounds.top,
        bounds.right - bounds.left, bounds.bottom - bounds.top, dialog,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SETTINGS_DOCUMENT)), instance, nullptr);
    if (!state.viewport)
        return;
    SetWindowSubclass(state.viewport, SettingsDocumentProc, 10, reinterpret_cast<DWORD_PTR>(&state));
    for (const auto& item : documentControls)
    {
        const auto control = SettingControl(dialog, item.id);
        SetParent(control, state.viewport);
        SetWindowLongPtrW(control, GWL_STYLE, GetWindowLongPtrW(control, GWL_STYLE) | WS_CLIPSIBLINGS);
    }
    state.documentScrollbar.Attach(state.viewport, true);
    ScrollDocument(dialog, state, 0);
}

void ShowSettingsPage(HWND dialog, DialogState& state)
{
    state.navigationRow = std::max(0, static_cast<int>(SendSetting(dialog, IDC_SETTINGS_NAV, LB_GETCURSEL, 0, 0)));
    if (state.navigationRow >= 3)
        SendSetting(dialog, IDC_PLUGIN_LIST, LB_SETCURSEL, state.navigationRow - 3, 0);
    ShowWindow(SettingControl(dialog, IDC_PLUGIN_LIST), state.plugins.empty() ? SW_HIDE : SW_SHOWNA);
    ShowWindow(SettingControl(dialog, IDC_NO_PLUGINS), state.plugins.empty() ? SW_SHOWNA : SW_HIDE);
    ShowPluginCredential(dialog, state);
    ScrollDocument(dialog, state, SectionTop(dialog, state.navigationRow));
}

void UpdateSettingsFilter(HWND dialog, DialogState& state)
{
    wchar_t query[129]{};
    GetSettingText(dialog, IDC_SETTINGS_SEARCH, query, static_cast<int>(std::size(query)));
    std::wstring_view text(query);
    const auto first = text.find_first_not_of(L" \t\u3000");
    state.search = first == text.npos ? std::wstring_view{} :
        text.substr(first, text.find_last_not_of(L" \t\u3000") - first + 1);
    state.searchOffsets.clear();
    state.searchHeight = 0;
    if (!state.viewport)
        return;
    if (state.search.empty())
    {
        for (const auto& control : documentControls)
            ShowWindow(SettingControl(dialog, control.id), SW_SHOWNA);
        ShowSettingsPage(dialog, state);
        return;
    }

    int nextRow = 16;
    const auto lang = state.language;
    const auto plugin = std::ranges::find_if(state.plugins, [&](const PluginInfo& item) {
        return IncludesSetting(item.id, state.search) ||
            IncludesSetting(item.names[static_cast<std::size_t>(lang)], state.search);
    });
    if (plugin != state.plugins.end())
        SendSetting(dialog, IDC_PLUGIN_LIST, LB_SETCURSEL, plugin - state.plugins.begin(), 0);
    for (const auto& row : searchableSettings)
    {
        if (IncludesSetting(row.title[lang], state.search) || IncludesSetting(row.description[lang], state.search) ||
            IncludesSetting(row.key, state.search) || (row.first == pluginDetailTop && plugin != state.plugins.end()))
        {
            if (row.first == pluginDetailTop && SendSetting(dialog, IDC_PLUGIN_LIST, LB_GETCURSEL, 0, 0) == LB_ERR && !state.plugins.empty())
            {
                const auto translation = std::ranges::find(state.plugins, std::wstring(L"translation"), &PluginInfo::id);
                SendSetting(dialog, IDC_PLUGIN_LIST, LB_SETCURSEL,
                    translation == state.plugins.end() ? 0 : translation - state.plugins.begin(), 0);
            }
            if (row.first != pluginDetailTop || !state.plugins.empty())
            {
                state.searchOffsets.emplace(row.first, nextRow - row.first);
                nextRow += row.last - row.first;
            }
        }
    }
    ShowPluginCredential(dialog, state);
    for (const auto& control : documentControls)
    {
        const auto group = SearchGroup(control.y);
        bool visible = group && state.searchOffsets.contains(group->first);
        switch (control.id)
        {
        case IDC_PLUGIN_LIST: visible = visible && !state.plugins.empty(); break;
        case IDC_NO_PLUGINS: visible = visible && state.plugins.empty(); break;
        case IDC_PLUGIN_CREDENTIAL_KEY: visible = visible && state.CredentialVisible(); break;
        case IDC_PLUGIN_CREDENTIAL_LABEL: visible = visible && state.CredentialVisible() && !state.translationSelected; break;
        case IDC_TRANSLATION_PROVIDER_LABEL: case IDC_TRANSLATION_PROVIDER:
            visible = visible && state.translationSelected;
            break;
        }
        ShowWindow(SettingControl(dialog, control.id), visible ? SW_SHOWNA : SW_HIDE);
    }
    state.searchHeight = nextRow + 16;
    ScrollDocument(dialog, state, 0);
}

Settings::Backdrop SelectedBackdrop(HWND dialog)
{
    const auto index = SendSetting(dialog, IDC_BACKDROP, CB_GETCURSEL, 0, 0);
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
        Blend(state.palette.background, RGB(0, 0, 0), state.palette.dark ? 9 : 3);
    state.card = state.palette.background;
    state.control = highContrast ? state.palette.input :
        Blend(state.card, tint, state.palette.dark ? 5 : 50);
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
    state.documentScrollbar.SetColors(state.surfaceColor, Drawing::Mix(state.surfaceColor, state.palette.text, 42));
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
        MulDiv(4, GetDpiForWindow(control), 96));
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
    FillRect(dc, &paint.rcPaint, state.navigation.get());
    const int saved = SaveDC(dc);
    if (const auto font = SendMessageW(dialog, WM_GETFONT, 0, 0))
        SelectObject(dc, reinterpret_cast<HFONT>(font));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, state.palette.text);
    RECT search{ 11, 8, 481, 26 };
    MapDialogRect(dialog, &search);
    const UINT dpi = GetDpiForWindow(dialog);
    DrawSurface(dc, search, state.control, GetFocus() == SettingControl(dialog, IDC_SETTINGS_SEARCH) ?
        state.palette.selectionIndicator : state.palette.divider, MulDiv(4, dpi, 96));
    {
        Gdiplus::Graphics graphics(dc);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const float scale = static_cast<float>(dpi) / 96.f;
        const float x = static_cast<float>(search.left) + 9.f * scale;
        const float y = static_cast<float>(search.top + search.bottom) / 2.f - 5.f * scale;
        Gdiplus::Pen pen(Drawing::Color(state.palette.subtitle), 1.4f * scale);
        graphics.DrawEllipse(&pen, x, y, 7.f * scale, 7.f * scale);
        graphics.DrawLine(&pen, x + 6.f * scale, y + 6.f * scale, x + 10.f * scale, y + 10.f * scale);
    }
    RECT line{ 114, 31, 114, 254 };
    MapDialogRect(dialog, &line);
    ++line.right;
    FillSurface(dc, line, state.palette.divider);
    RECT footer{ 121, 257, 478, 257 };
    MapDialogRect(dialog, &footer);
    ++footer.bottom;
    FillSurface(dc, footer, state.palette.divider);
    RestoreDC(dc, saved);
    EndPaint(dialog, &paint);
}

void PaintDocument(HWND viewport, HWND dialog, const DialogState& state, HDC dc)
{
    RECT bounds{};
    GetClientRect(viewport, &bounds);
    FillRect(dc, &bounds, state.surface.get());
    const int saved = SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    if (const auto font = SendMessageW(dialog, WM_GETFONT, 0, 0))
        SelectObject(dc, reinterpret_cast<HFONT>(font));
    if (!state.search.empty() && state.searchOffsets.empty())
    {
        RECT message{ 20, 16, 330, 36 };
        MapDialogRect(dialog, &message);
        SetTextColor(dc, state.palette.subtitle);
        DrawTextW(dc, I18n::noSettingsFound[state.language], -1, &message, DT_SINGLELINE | DT_NOPREFIX);
        RestoreDC(dc, saved);
        return;
    }
    const auto scale = [&](RECT rect) {
        MapDialogRect(dialog, &rect);
        OffsetRect(&rect, 0, -state.scroll);
        return rect;
    };
    const auto write = [&](const I18n::Text& text, int y) {
        if (!state.search.empty())
        {
            const auto group = SearchGroup(y);
            const auto offset = group ? state.searchOffsets.find(group->first) : state.searchOffsets.end();
            if (offset == state.searchOffsets.end())
                return;
            y += offset->second;
        }
        auto rect = scale({ 20, y, 324, y + 13 });
        SetTextColor(dc, state.palette.subtitle);
        DrawTextW(dc, text[state.language], -1, &rect, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    };
    write(I18n::themeDetail, appearanceStart + 12);
    write(I18n::backdropDetail, appearanceStart + appearanceStride + 12);
    write(I18n::themesDetail, appearanceStart + 2 * appearanceStride + 12);
    write(I18n::languageDetail, appearanceStart + 3 * appearanceStride + 12);
    write(I18n::hotkeyDetail, hotkeyStart + 12);
    const auto detail = state.searchOffsets.find(pluginDetailTop);
    if (state.keywordRow >= 0 && (state.search.empty() || detail != state.searchOffsets.end()))
    {
        const int y = state.search.empty() ? 0 : detail->second;
        const int radius = MulDiv(4, GetDpiForWindow(dialog), 96);
        DrawSurface(dc, scale({ 20, keywordTop + 11 + y, 138, keywordTop + 28 + y }), state.control,
            GetFocus() == SettingControl(dialog, IDC_PLUGIN_KEYWORD) ? state.palette.selectionIndicator : state.palette.line, radius);
        if (state.CredentialVisible())
            DrawSurface(dc, scale({ 152, providerTop + 11 + y, 298, providerTop + 28 + y }), state.control,
                GetFocus() == SettingControl(dialog, IDC_PLUGIN_CREDENTIAL_KEY) ? state.palette.selectionIndicator : state.palette.line, radius);
    }
    RestoreDC(dc, saved);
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
        const auto fill = Drawing::Mix(state.sidebar, palette.text, 7);
        DrawSurface(dc, indicator, fill, focused && active ? palette.selectionIndicator : fill, dip(4));
        RestoreDC(dc, clip);
        if (focused && !active)
            DrawSurface(dc, row, state.sidebar, palette.line, dip(4));
    }
    if (item.itemID < 3 + state.plugins.size())
    {
        RECT text = row;
        text.left += dip(item.itemID < 3 ? 10 : 23);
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
    const RECT track{ right - dip(30), center - dip(7), right, center + dip(7) };
    const auto fill = enabled ? palette.selectionIndicator : palette.results;
    DrawSurface(dc, track, fill, enabled ? fill : palette.line, dip(14));
    const int x = enabled ? track.right - dip(7) : track.left + dip(7);
    const RECT thumb{ x - dip(4), center - dip(4), x + dip(4), center + dip(4) };
    const auto luminance = 299 * GetRValue(fill) + 587 * GetGValue(fill) + 114 * GetBValue(fill);
    const auto ink = enabled ? (luminance > 145000 ? RGB(20, 20, 20) : RGB(255, 255, 255)) : palette.buttonText;
    DrawSurface(dc, thumb, ink, ink, dip(8));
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
        DrawSurface(item.hDC, card, fill, focused ? palette.line : fill, dip(4));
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
    const int radius = MulDiv(4, GetDpiForWindow(item.hwndItem), 96);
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
        DrawSurface(dc, item.rc, fill, focused ? palette.text : fill, dip(4));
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
            DrawSurface(dc, focus, palette.selection, palette.selectionIndicator, dip(4));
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
        description.bottom = std::min<LONG>(item.rc.bottom, center + dip(17));
        const auto titleColor = GetTextColor(dc);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, palette.subtitle);
        DrawTextW(dc, (*detail)[state.language], -1, &description, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        SetTextColor(dc, titleColor);
        label.top = std::max<LONG>(item.rc.top, center - dip(17));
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
        InitializeSettingsDocument(dialog, state);
        SendSetting(dialog, IDC_SETTINGS_SEARCH, EM_SETLIMITTEXT, 128, 0);
        SendSetting(dialog, IDC_SETTINGS_SEARCH, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
        SendSetting(dialog, IDC_PLUGIN_CREDENTIAL_KEY, EM_SETLIMITTEXT, 256, 0);
        SendSetting(dialog, IDC_PLUGIN_KEYWORD, EM_SETLIMITTEXT, 16, 0);
        for (const auto* option : { L"MyMemory", L"DeepSeek" })
            SendSetting(dialog, IDC_TRANSLATION_PROVIDER, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(option));
        SendSetting(dialog, IDC_TRANSLATION_PROVIDER, CB_SETCURSEL,
            !settings.useMyMemory && !settings.PluginCredential(L"translation").empty() ? 1 : 0, 0);
        SendSetting(dialog, IDC_PLUGIN_CREDENTIAL_KEY, EM_SETCUEBANNER, FALSE,
            reinterpret_cast<LPARAM>(L"DeepSeek API key"));
        for (const auto& option : I18n::languages)
            SendSetting(dialog, IDC_LANGUAGE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(option.name));
        SendSetting(dialog, IDC_LANGUAGE, CB_SETCURSEL, static_cast<WPARAM>(state.language), 0);
        ApplyDialogLanguage(dialog, state, settings.theme, settings.backdrop);
        CheckSetting(dialog, IDC_HIDE_ON_BLUR, settings.hideOnBlur ? BST_CHECKED : BST_UNCHECKED);
        CheckSetting(dialog, IDC_CLEAR_ON_HIDE, settings.clearOnHide ? BST_CHECKED : BST_UNCHECKED);
        CheckSetting(dialog, IDC_SHOW_ICONS, settings.showIcons ? BST_CHECKED : BST_UNCHECKED);
        UINT flags = 0;
        if (settings.hotkeyModifiers & MOD_ALT) flags |= HOTKEYF_ALT;
        if (settings.hotkeyModifiers & MOD_CONTROL) flags |= HOTKEYF_CONTROL;
        if (settings.hotkeyModifiers & MOD_SHIFT) flags |= HOTKEYF_SHIFT;
        SendSetting(dialog, IDC_HOTKEY, HKM_SETHOTKEY, MAKEWORD(settings.hotkeyKey, flags), 0);
        CheckSetting(dialog, IDC_START_WITH_WINDOWS,
            IsLauncherStartupRegistered() ? BST_CHECKED : BST_UNCHECKED);
        EnableWindow(SettingControl(dialog, IDC_START_WITH_WINDOWS), TRUE);
        LOGFONTW font{};
        const auto original = reinterpret_cast<HFONT>(SendMessageW(dialog, WM_GETFONT, 0, 0));
        if (original && GetObjectW(original, sizeof(font), &font))
        {
            font.lfWeight = FW_SEMIBOLD;
            font.lfQuality = CLEARTYPE_QUALITY;
            state.labelFont.reset(CreateFontIndirectW(&font));
            if (state.labelFont)
                for (const int id : { IDC_THEME_LABEL, IDC_BACKDROP_LABEL, IDC_THEME_FOLDER_LABEL,
                    IDC_LANGUAGE_LABEL, IDC_HOTKEY_LABEL, IDC_PLUGIN_KEYWORD_LABEL,
                    IDC_PLUGIN_CREDENTIAL_LABEL, IDC_TRANSLATION_PROVIDER_LABEL })
                    SendSetting(dialog, id, WM_SETFONT, reinterpret_cast<WPARAM>(state.labelFont.get()), FALSE);
            font.lfHeight = MulDiv(font.lfHeight, 16, 9);
            state.heading.reset(CreateFontIndirectW(&font));
            if (state.heading)
            {
                for (const int id : { IDC_APPEARANCE_HEADING, IDC_INTERACTION_HEADING, IDC_PLUGINS_HEADING, IDC_PLUGIN_DETAIL })
                    SendSetting(dialog, id, WM_SETFONT, reinterpret_cast<WPARAM>(state.heading.get()), FALSE);
            }
        }
        ApplyDialogTheme(dialog, state);
        state.pluginScrollbar.Attach(SettingControl(dialog, IDC_PLUGIN_LIST));
        state.pluginScrollbar.SetColors(state.surfaceColor, Drawing::Mix(state.surfaceColor, state.palette.text, 42));
        const HWND hotkey = SettingControl(dialog, IDC_HOTKEY);
        SetWindowSubclass(hotkey, DrawHotkeyField, 1, reinterpret_cast<DWORD_PTR>(&state));
        SetWindowLongPtrW(hotkey, GWL_EXSTYLE, GetWindowLongPtrW(hotkey, GWL_EXSTYLE) &
            ~(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
        SetWindowPos(hotkey, nullptr, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        for (const int id : { IDC_LANGUAGE, IDC_THEME, IDC_BACKDROP, IDC_TRANSLATION_PROVIDER })
            SetWindowSubclass(SettingControl(dialog, id), DrawComboField, 1, reinterpret_cast<DWORD_PTR>(&state));
        SetWindowSubclass(SettingControl(dialog, IDC_PLUGIN_LIST), PluginListProc, 1,
            reinterpret_cast<DWORD_PTR>(&state));
        ShowSettingsPage(dialog, state);
        PostMessageW(dialog, showSettingsDialog, 0, 0);
        return TRUE;
    }
    if (message == showSettingsDialog)
    {
        if (!IsWindowVisible(dialog))
            SetWindowPos(dialog, HWND_TOP, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE);
        if (const auto state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER)))
            state->documentScrollbar.Refresh();
        return TRUE;
    }
    auto* visual = reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (message == WM_MEASUREITEM &&
        (wparam == IDC_LANGUAGE || wparam == IDC_THEME || wparam == IDC_BACKDROP || wparam == IDC_TRANSLATION_PROVIDER ||
            wparam == IDC_SETTINGS_NAV || wparam == IDC_PLUGIN_LIST))
    {
        auto& item = *reinterpret_cast<MEASUREITEMSTRUCT*>(lparam);
        RECT size{ 0, 0, 0, wparam == IDC_PLUGIN_LIST ? 18 : wparam == IDC_SETTINGS_NAV ? 16 : 12 };
        MapDialogRect(dialog, &size);
        item.itemHeight = static_cast<UINT>(size.bottom);
        return TRUE;
    }
    if (visual)
    {
        switch (message)
        {
        case WM_MOUSEWHEEL:
            SendMessageW(visual->viewport, WM_MOUSEWHEEL, wparam, lparam);
            return TRUE;
        case WM_PAINT:
            PaintSettings(dialog, *visual);
            return TRUE;
        case WM_ERASEBKGND:
            return TRUE;
        case WM_TIMER:
            if (wparam == SettingsMotion::Timer)
            {
                visual->motion.Tick();
                InvalidateRect(SettingControl(dialog, IDC_SETTINGS_NAV), nullptr, FALSE);
                return TRUE;
            }
            break;
        case WM_ACTIVATE:
            if (LOWORD(wparam) == WA_INACTIVE)
            {
                visual->motion.Stop();
                InvalidateRect(SettingControl(dialog, IDC_SETTINGS_NAV), nullptr, FALSE);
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
            if (id == IDC_SETTINGS_ERROR)
            {
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, visual->palette.selectionIndicator);
                return reinterpret_cast<INT_PTR>(visual->navigation.get());
            }
            const bool keyEdit = id == IDC_PLUGIN_CREDENTIAL_KEY || id == IDC_PLUGIN_KEYWORD || id == IDC_SETTINGS_SEARCH;
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, visual->palette.text);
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
    case IDC_SETTINGS_SEARCH:
        if (HIWORD(wparam) == EN_CHANGE)
            UpdateSettingsFilter(dialog, *visual);
        if (HIWORD(wparam) == EN_SETFOCUS || HIWORD(wparam) == EN_KILLFOCUS)
            InvalidateRect(dialog, nullptr, FALSE);
        return TRUE;
    case IDC_RESET_HOTKEY:
        if (HIWORD(wparam) == BN_CLICKED)
            SendSetting(dialog, IDC_HOTKEY, HKM_SETHOTKEY, MAKEWORD(VK_SPACE, HOTKEYF_ALT), 0);
        return TRUE;
    case IDC_PLUGIN_CREDENTIAL_KEY:
    case IDC_PLUGIN_KEYWORD:
        if (HIWORD(wparam) == EN_CHANGE)
            SetSettingText(dialog, IDC_SETTINGS_ERROR, L"");
        if (HIWORD(wparam) == EN_SETFOCUS || HIWORD(wparam) == EN_KILLFOCUS)
            InvalidateRect(visual->viewport, nullptr, FALSE);
        return TRUE;
    case IDOK:
    {
        auto& state = *reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER));
        if (!state.search.empty())
            SetSettingText(dialog, IDC_SETTINGS_SEARCH, L"");
        const auto hotkey = SendSetting(dialog, IDC_HOTKEY, HKM_GETHOTKEY, 0, 0);
        const UINT key = LOBYTE(hotkey);
        const UINT flags = HIBYTE(hotkey);
        const UINT modifiers = ((flags & HOTKEYF_ALT) ? MOD_ALT : 0) |
            ((flags & HOTKEYF_CONTROL) ? MOD_CONTROL : 0) | ((flags & HOTKEYF_SHIFT) ? MOD_SHIFT : 0);
        if (!key || !modifiers || key == VK_F12)
        {
            SendSetting(dialog, IDC_SETTINGS_NAV, LB_SETCURSEL, 1, 0);
            ShowSettingsPage(dialog, state);
            MessageBoxW(dialog, I18n::invalidHotkey[state.language],
                L"ShiroLauncher", MB_OK | MB_ICONWARNING);
            SetFocus(SettingControl(dialog, IDC_HOTKEY));
            return TRUE;
        }
        SavePluginCredential(dialog, state);
        Settings updated{
            SelectedTheme(dialog),
            CheckedSetting(dialog, IDC_HIDE_ON_BLUR) == BST_CHECKED,
            CheckedSetting(dialog, IDC_CLEAR_ON_HIDE) == BST_CHECKED,
            CheckedSetting(dialog, IDC_SHOW_ICONS) == BST_CHECKED,
            modifiers, key, SelectedBackdrop(dialog), state.language, state.credentials, state.disabled, state.keywords,
            state.settings.pluginOptions,
            SendSetting(dialog, IDC_TRANSLATION_PROVIDER, CB_GETCURSEL, 0, 0) == 0,
            state.settings.animations, state.settings.uiFontFamily, state.settings.uiFontSize,
            state.settings.headerProvider
        };
        const auto translation = std::ranges::find(state.plugins, std::wstring(L"translation"), &PluginInfo::id);
        if (translation != state.plugins.end() && updated.PluginEnabled(L"translation") &&
            !updated.useMyMemory && updated.PluginCredential(L"translation").empty())
        {
            SendSetting(dialog, IDC_SETTINGS_NAV, LB_SETCURSEL, 2, 0);
            SendSetting(dialog, IDC_PLUGIN_LIST, LB_SETCURSEL, translation - state.plugins.begin(), 0);
            ShowSettingsPage(dialog, state);
            SetSettingText(dialog, IDC_SETTINGS_ERROR, I18n::enterTranslationKey[state.language]);
            return TRUE;
        }
        for (std::size_t index = 0; index < state.plugins.size(); ++index)
        {
            const auto& plugin = state.plugins[index];
            if (!plugin.hasSearch)
                continue;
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
                    if (!other.hasSearch)
                        continue;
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
                SendSetting(dialog, IDC_SETTINGS_NAV, LB_SETCURSEL, 2, 0);
                SendSetting(dialog, IDC_PLUGIN_LIST, LB_SETCURSEL, index, 0);
                ShowSettingsPage(dialog, state);
                SetFocus(SettingControl(dialog, IDC_PLUGIN_KEYWORD));
                SetSettingText(dialog, IDC_SETTINGS_ERROR, warning.c_str());
                return TRUE;
            }
        }
        if (const auto error = state.apply(updated))
        {
            MessageBoxW(dialog, error, L"ShiroLauncher", MB_OK | MB_ICONERROR);
        }
        else
        {
            const HWND startup = SettingControl(dialog, IDC_START_WITH_WINDOWS);
            if (IsWindowEnabled(startup))
            {
                const bool enabled = CheckedSetting(dialog, IDC_START_WITH_WINDOWS) == BST_CHECKED;
                if (!SetLauncherStartup(enabled))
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
        {
            ShowPluginCredential(dialog, *visual);
            ScrollDocument(dialog, *visual, SectionTop(dialog, 3));
        }
        return TRUE;
    case IDC_SETTINGS_NAV:
        if (HIWORD(wparam) == LBN_SELCHANGE)
        {
            if (!visual->search.empty())
                SetSettingText(dialog, IDC_SETTINGS_SEARCH, L"");
            const auto next = SendSetting(dialog, IDC_SETTINGS_NAV, LB_GETCURSEL, 0, 0);
            if (next >= 0 && next != visual->navigationRow)
            {
                visual->motion.Start(dialog, visual->navigationRow, static_cast<int>(next));
            }
            ShowSettingsPage(dialog, *visual);
            visual->pluginScrollbar.Refresh();
            InvalidateRect(SettingControl(dialog, IDC_SETTINGS_NAV), nullptr, FALSE);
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
            const auto choice = SendSetting(dialog, IDC_LANGUAGE, CB_GETCURSEL, 0, 0);
            if (choice >= 0 && choice < static_cast<LRESULT>(I18n::languages.size()))
            {
                visual->language = static_cast<I18n::Language>(choice);
                ApplyDialogLanguage(dialog, *visual, SelectedTheme(dialog), SelectedBackdrop(dialog));
                if (!visual->search.empty())
                    UpdateSettingsFilter(dialog, *visual);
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

std::wstring LauncherStartupCommand()
{
    const auto executable = CurrentExecutable();
    return executable.empty() ? std::wstring{} : L"\"" + executable + L"\"";
}

bool IsLauncherStartupRegistered()
{
    std::wstring command;
    return ReadStartupValue(command) == StartupValue::Present;
}

bool SetLauncherStartup(bool enabled)
{
    if (!enabled)
    {
        const LSTATUS result = RegDeleteKeyValueW(HKEY_CURRENT_USER, startupKey, startupName);
        return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND;
    }
    const auto command = LauncherStartupCommand();
    if (command.empty())
        return false;
    return RegSetKeyValueW(HKEY_CURRENT_USER, startupKey, startupName, REG_SZ,
        command.c_str(), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool RepairLauncherStartup()
{
    std::wstring command;
    const auto state = ReadStartupValue(command);
    if (state == StartupValue::Missing)
        return true;
    if (state != StartupValue::Present)
        return false;
    if (command == LauncherStartupCommand())
        return true;
    return SetLauncherStartup(true);
}

HWND OpenNativeLauncherSettings(const Settings& settings, std::vector<PluginInfo> plugins,
    std::function<const wchar_t*(const Settings&)> apply)
{
    const auto state = new DialogState{ settings, std::move(apply), LauncherPalette(settings.theme),
        settings.language, std::move(plugins), settings.disabledPlugins, settings.pluginCredentials };
    state->keywords = settings.pluginPrefixes;
    const HWND dialog = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), nullptr,
        SettingsDialog, reinterpret_cast<LPARAM>(state));
    if (dialog)
        state->owned = true;
    else
        delete state;
    return dialog;
}

void SelectNativeLauncherSettingsTheme(HWND dialog, const std::wstring& theme)
{
    const auto state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!state)
        return;
    FillThemes(dialog, theme, state->language);
    ApplyDialogTheme(dialog, *state);
}

bool HandleNativeLauncherSettingsInput(HWND dialog, MSG& message)
{
    if (message.hwnd != dialog && !IsChild(dialog, message.hwnd))
        return false;
    const auto state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!state)
        return false;
    if (message.message == WM_KEYDOWN && message.wParam == 'F' && (GetKeyState(VK_CONTROL) < 0))
    {
        const auto field = SettingControl(dialog, IDC_SETTINGS_SEARCH);
        SetFocus(field);
        SendMessageW(field, EM_SETSEL, 0, -1);
        return true;
    }
    if (message.message == WM_KEYDOWN && GetFocus() == SettingControl(dialog, IDC_SETTINGS_SEARCH) &&
        (message.wParam == VK_RETURN || (message.wParam == VK_ESCAPE && !state->search.empty())))
    {
        if (message.wParam == VK_ESCAPE)
            SetSettingText(dialog, IDC_SETTINGS_SEARCH, L"");
        return true;
    }
    if (message.message == WM_MOUSEWHEEL && state->viewport)
    {
        const POINT point{ GET_X_LPARAM(message.lParam), GET_Y_LPARAM(message.lParam) };
        RECT bounds{};
        GetWindowRect(state->viewport, &bounds);
        const auto target = GetFocus();
        const bool dropdown = target && SendMessageW(target, CB_GETDROPPEDSTATE, 0, 0) == TRUE;
        if (PtInRect(&bounds, point) && !dropdown)
        {
            SendMessageW(state->viewport, message.message, message.wParam, message.lParam);
            return true;
        }
    }
    const bool tab = message.message == WM_KEYDOWN && message.wParam == VK_TAB;
    if (!IsDialogMessageW(dialog, &message))
        return false;
    if (tab && IsWindow(dialog))
    {
        const auto target = GetFocus();
        if (IsChild(state->viewport, target))
        {
            RECT bounds{}, visible{};
            GetWindowRect(target, &bounds);
            GetWindowRect(state->viewport, &visible);
            if (bounds.top < visible.top)
                ScrollDocument(dialog, *state, state->scroll + bounds.top - visible.top);
            else if (bounds.bottom > visible.bottom)
                ScrollDocument(dialog, *state, state->scroll + bounds.bottom - visible.bottom);
        }
    }
    return true;
}
