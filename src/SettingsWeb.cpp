#include "Settings.h"
#include "PluginIdentifier.h"
#include "PluginCatalog.h"
#include "resource.h"

#include <windows.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shellapi.h>
#include <unknwn.h>
#include <WebView2.h>
#include <wrl.h>

#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
using JsonObject = winrt::Windows::Data::Json::JsonObject;
using JsonArray = winrt::Windows::Data::Json::JsonArray;
using JsonValue = winrt::Windows::Data::Json::JsonValue;

constexpr wchar_t settingsWindowClass[] = L"ShiroLauncher.SettingsWeb";
constexpr int defaultWidth = 1100;
constexpr int defaultHeight = 780;
constexpr int minimumWidth = 860;
constexpr int minimumHeight = 560;

struct WebSettingsState;
std::shared_ptr<WebSettingsState> activeSettings;

winrt::hstring H(std::wstring_view value)
{
    return winrt::hstring(value);
}

winrt::hstring H(const wchar_t* value)
{
    return winrt::hstring(value);
}

std::wstring Ws(const winrt::hstring& value)
{
    return std::wstring(value.c_str());
}

JsonValue JsString(std::wstring_view value)
{
    return JsonValue::CreateStringValue(H(value));
}

JsonValue JsBool(bool value)
{
    return JsonValue::CreateBooleanValue(value);
}

JsonValue JsNumber(double value)
{
    return JsonValue::CreateNumberValue(value);
}

std::wstring TrimSpaces(std::wstring_view value)
{
    const auto first = value.find_first_not_of(L" \t\u3000");
    if (first == std::wstring_view::npos)
        return {};
    return std::wstring(value.substr(first, value.find_last_not_of(L" \t\u3000") - first + 1));
}

bool ValidPluginKeyword(std::wstring_view text)
{
    return text.empty() || text == L"=" || (text.size() <= 16 && std::ranges::all_of(text, [](wchar_t c) {
        return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
            (c >= L'0' && c <= L'9') || c == L'-';
    }));
}

std::wstring KeywordPrefix(std::wstring_view token)
{
    std::wstring prefix(token);
    if (!token.empty() && token != L"=")
        prefix += L' ';
    return prefix;
}

std::wstring SanitizeUiFont(std::wstring value)
{
    value.erase(std::remove_if(value.begin(), value.end(), [](wchar_t c) {
        return c == L'\r' || c == L'\n' || c == L'\0';
    }), value.end());
    value = TrimSpaces(value);
    if (value.size() > 128)
        value.resize(128);
    return value;
}

std::filesystem::path DataFolder()
{
    PWSTR raw = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, CoTaskMemFree);
    return SUCCEEDED(result) && path ? std::filesystem::path(path.get()) / L"ShiroLauncher" : std::filesystem::path{};
}

std::wstring ReadResourceText(int id)
{
    const auto instance = GetModuleHandleW(nullptr);
    const HRSRC resource = FindResourceW(instance, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!resource)
        return {};
    const HGLOBAL loaded = LoadResource(instance, resource);
    const void* data = loaded ? LockResource(loaded) : nullptr;
    const DWORD size = SizeofResource(instance, resource);
    if (!data || !size)
        return {};

    std::string_view bytes(static_cast<const char*>(data), size);
    if (bytes.starts_with("\xEF\xBB\xBF"))
        bytes.remove_prefix(3);
    if (bytes.empty())
        return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
    if (length <= 0)
        return {};
    std::wstring text(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, bytes.data(), static_cast<int>(bytes.size()), text.data(), length);
    return text;
}

void ReplaceAll(std::wstring& text, std::wstring_view token, std::wstring_view replacement)
{
    for (std::size_t position = 0; (position = text.find(token, position)) != std::wstring::npos;
         position += replacement.size())
        text.replace(position, token.size(), replacement);
}

std::wstring ColorHex(COLORREF color)
{
    wchar_t value[8]{};
    swprintf_s(value, L"#%02x%02x%02x", GetRValue(color), GetGValue(color), GetBValue(color));
    return value;
}

bool WebViewAvailable()
{
    LPWSTR version = nullptr;
    const HRESULT result = GetAvailableCoreWebView2BrowserVersionString(nullptr, &version);
    const bool available = SUCCEEDED(result) && version && *version;
    if (version)
        CoTaskMemFree(version);
    return available;
}

int CALLBACK CollectFont(const LOGFONTW* font, const TEXTMETRICW*, DWORD, LPARAM data)
{
    auto& fonts = *reinterpret_cast<std::vector<std::wstring>*>(data);
    if (!font || !font->lfFaceName[0] || font->lfFaceName[0] == L'@')
        return 1;
    std::wstring name(font->lfFaceName);
    if (std::ranges::any_of(fonts, [&](const std::wstring& existing) {
            return CompareStringOrdinal(existing.c_str(), -1, name.c_str(), -1, TRUE) == CSTR_EQUAL;
        }))
        return 1;
    fonts.push_back(std::move(name));
    return 1;
}

std::vector<std::wstring> EnumerateFonts()
{
    std::vector<std::wstring> fonts;
    const HDC dc = GetDC(nullptr);
    if (!dc)
        return fonts;
    LOGFONTW filter{};
    filter.lfCharSet = DEFAULT_CHARSET;
    EnumFontFamiliesExW(dc, &filter, CollectFont, reinterpret_cast<LPARAM>(&fonts), 0);
    ReleaseDC(nullptr, dc);
    std::sort(fonts.begin(), fonts.end(), [](const std::wstring& left, const std::wstring& right) {
        return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    });
    return fonts;
}

std::wstring JsonString(const JsonObject& object, const wchar_t* key, std::wstring_view fallback = {})
{
    try
    {
        const auto value = object.GetNamedString(H(key));
        return Ws(value);
    }
    catch (...)
    {
        return std::wstring(fallback);
    }
}

bool JsonBool(const JsonObject& object, const wchar_t* key, bool fallback)
{
    try
    {
        return object.GetNamedBoolean(H(key));
    }
    catch (...)
    {
        return fallback;
    }
}

double JsonNumber(const JsonObject& object, const wchar_t* key, double fallback)
{
    try
    {
        return object.GetNamedNumber(H(key));
    }
    catch (...)
    {
        return fallback;
    }
}

bool SameTheme(const std::wstring& left, const std::wstring& right)
{
    return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_EQUAL;
}

struct TextEntry
{
    const wchar_t* key;
    const I18n::Text* text;
};

const TextEntry settingsTexts[]{
    { L"settings", &I18n::settings },
    { L"common", &I18n::common },
    { L"commonIntro", &I18n::commonIntro },
    { L"appearance", &I18n::appearance },
    { L"appearanceIntro", &I18n::appearanceIntro },
    { L"launcher", &I18n::launcher },
    { L"interactionIntro", &I18n::interactionIntro },
    { L"fonts", &I18n::fonts },
    { L"fontsIntro", &I18n::fontsIntro },
    { L"plugins", &I18n::plugins },
    { L"pluginCategoryLaunch", &I18n::pluginCategoryLaunch },
    { L"pluginCategoryTools", &I18n::pluginCategoryTools },
    { L"pluginCategoryWeb", &I18n::pluginCategoryWeb },
    { L"pluginCategoryInterface", &I18n::pluginCategoryInterface },
    { L"pluginCategoryOther", &I18n::pluginCategoryOther },
    { L"pluginIntro", &I18n::pluginIntro },
    { L"pluginAppsDescription", &I18n::pluginAppsDescription },
    { L"pluginPackagedDescription", &I18n::pluginPackagedDescription },
    { L"pluginFilesDescription", &I18n::pluginFilesDescription },
    { L"pluginWebDescription", &I18n::pluginWebDescription },
    { L"pluginTranslationDescription", &I18n::pluginTranslationDescription },
    { L"pluginCalculatorDescription", &I18n::pluginCalculatorDescription },
    { L"pluginSteamDescription", &I18n::pluginSteamDescription },
    { L"pluginWeGameDescription", &I18n::pluginWeGameDescription },
    { L"searchSettings", &I18n::searchSettings },
    { L"noSettingsFound", &I18n::noSettingsFound },
    { L"clearSearch", &I18n::clearSearch },
    { L"autoSaved", &I18n::autoSaved },
    { L"settingsCount", &I18n::settingsCount },
    { L"theme", &I18n::theme },
    { L"themeDetail", &I18n::themeDetail },
    { L"material", &I18n::material },
    { L"backdropDetail", &I18n::backdropDetail },
    { L"languageLabel", &I18n::languageLabel },
    { L"languageDetail", &I18n::languageDetail },
    { L"animations", &I18n::animations },
    { L"animationsDetail", &I18n::animationsDetail },
    { L"statusDisplay", &I18n::statusDisplay },
    { L"headerStatusMode", &I18n::headerStatusMode },
    { L"primaryMetric", &I18n::primaryMetric },
    { L"secondaryMetric", &I18n::secondaryMetric },
    { L"metricNone", &I18n::metricNone },
    { L"metricCpu", &I18n::metricCpu },
    { L"metricCpuClock", &I18n::metricCpuClock },
    { L"metricMemory", &I18n::metricMemory },
    { L"metricGpu", &I18n::metricGpu },
    { L"metricGpuTemp", &I18n::metricGpuTemp },
    { L"metricGpuClock", &I18n::metricGpuClock },
    { L"metricVram", &I18n::metricVram },
    { L"metricVramClock", &I18n::metricVramClock },
    { L"metricGpuFan", &I18n::metricGpuFan },
    { L"metricDisk", &I18n::metricDisk },
    { L"metricNetwork", &I18n::metricNetwork },
    { L"metricBattery", &I18n::metricBattery },
    { L"meters", &I18n::metricBars },
    { L"background", &I18n::metricBackground },
    { L"backgroundDetail", &I18n::metricBackgroundDetail },
    { L"headerStatusDescription", &I18n::headerStatusDescription },
    { L"statusDetail", &I18n::statusDetail },
    { L"statusButtons", &I18n::statusButtons },
    { L"statusClock", &I18n::statusClock },
    { L"statusPerformance", &I18n::statusPerformance },
    { L"clock24Hour", &I18n::clock24Hour },
    { L"clockSeconds", &I18n::clockSeconds },
    { L"clockYear", &I18n::clockYear },
    { L"clockMonth", &I18n::clockMonth },
    { L"clockDay", &I18n::clockDay },
    { L"clockWeekday", &I18n::clockWeekday },
    { L"gpuTemperature", &I18n::gpuTemperature },
    { L"customThemes", &I18n::customThemes },
    { L"themesDetail", &I18n::themesDetail },
    { L"openFolder", &I18n::openFolder },
    { L"hotkey", &I18n::hotkey },
    { L"hotkeyDetail", &I18n::hotkeyDetail },
    { L"hideOnBlur", &I18n::hideOnBlur },
    { L"blurDetail", &I18n::blurDetail },
    { L"clearOnHide", &I18n::clearOnHide },
    { L"clearDetail", &I18n::clearDetail },
    { L"showIcons", &I18n::showIcons },
    { L"iconsDetail", &I18n::iconsDetail },
    { L"startup", &I18n::startup },
    { L"startupDetail", &I18n::startupDetail },
    { L"uiFont", &I18n::uiFont },
    { L"uiFontDetail", &I18n::uiFontDetail },
    { L"uiFontSize", &I18n::uiFontSize },
    { L"uiFontSizeDetail", &I18n::uiFontSizeDetail },
    { L"fontPreview", &I18n::fontPreview },
    { L"fontPreviewText", &I18n::fontPreviewText },
    { L"systemDefault", &I18n::systemDefault },
    { L"pluginKeyword", &I18n::pluginKeyword },
    { L"pluginKeywordTitle", &I18n::pluginKeywordTitle },
    { L"pluginKeywordHelpDefault", &I18n::pluginKeywordHelpDefault },
    { L"pluginKeywordHelpNoDefault", &I18n::pluginKeywordHelpNoDefault },
    { L"defaultKeywordPrefix", &I18n::defaultKeywordPrefix },
    { L"noKeyword", &I18n::noKeyword },
    { L"pluginEnabled", &I18n::pluginEnabled },
    { L"pluginEnabledDetail", &I18n::pluginEnabledDetail },
    { L"pluginLaunchFeedback", &I18n::pluginLaunchFeedback },
    { L"pluginLaunchFeedbackDetail", &I18n::pluginLaunchFeedbackDetail },
    { L"translationProvider", &I18n::translationProvider },
    { L"translationProviderDetail", &I18n::translationProviderDetail },
    { L"deepSeekKey", &I18n::deepSeekKey },
    { L"deepSeekDetail", &I18n::deepSeekDetail },
    { L"credentialDetail", &I18n::credentialDetail },
    { L"apiKeyPlaceholder", &I18n::apiKeyPlaceholder },
    { L"invalidKeyword", &I18n::invalidKeyword },
    { L"keywordInUse", &I18n::keywordInUse },
    { L"enterTranslationKey", &I18n::enterTranslationKey },
    { L"noPlugins", &I18n::noPlugins },
    { L"pluginConfiguration", &I18n::pluginConfiguration },
    { L"pluginInstalled", &I18n::pluginInstalled },
    { L"pluginNoSelection", &I18n::pluginNoSelection },
    { L"pluginOn", &I18n::pluginOn },
    { L"pluginOff", &I18n::pluginOff },
    { L"pressHotkey", &I18n::pressHotkey },
    { L"resetHotkey", &I18n::resetHotkey },
    { L"invalidHotkey", &I18n::invalidHotkey },
    { L"hotkeyUnavailable", &I18n::hotkeyUnavailable },
    { L"saveFailed", &I18n::saveFailed },
    { L"space", &I18n::space },
    { L"light", &I18n::light },
    { L"dark", &I18n::dark },
    { L"solid", &I18n::solid },
    { L"mica", &I18n::mica },
    { L"acrylic", &I18n::acrylic }
};

struct WebSettingsState : std::enable_shared_from_this<WebSettingsState>
{
    Settings settings;
    std::vector<PluginInfo> plugins;
    std::function<const wchar_t*(const Settings&)> apply;
    Palette palette;
    I18n::Language language = I18n::Language::English;
    std::vector<std::wstring> fonts;
    std::vector<std::wstring> themes;
    bool startup{};
    HWND window{};
    ComPtr<ICoreWebView2Controller> view;
    ComPtr<ICoreWebView2> page;
    int pendingPage{-1};
    bool ready{};
    bool closed{};
    std::string failureStage;
    HRESULT failureCode = S_OK;

    void SetFailure(std::string stage, HRESULT code = S_OK)
    {
        failureStage = std::move(stage);
        failureCode = code;
    }

    void LogFailure() const
    {
        const auto folder = DataFolder();
        if (folder.empty())
            return;
        std::error_code error;
        std::filesystem::create_directories(folder, error);
        std::ofstream stream(folder / L"settings-web.log", std::ios::binary | std::ios::app);
        stream << failureStage << " hr=0x" << std::hex << static_cast<unsigned long>(failureCode) << "\n";
    }

    int Dip(int value) const
    {
        const UINT dpi = window ? GetDpiForWindow(window) : GetDpiForSystem();
        return MulDiv(value, static_cast<int>(dpi ? dpi : 96), 96);
    }

    void FitView() const
    {
        if (!view || !window)
            return;
        RECT client{};
        GetClientRect(window, &client);
        view->put_Bounds(client);
    }

    void UpdateWindowTheme()
    {
        if (!window)
            return;
        palette = LauncherPalette(settings.theme);
        const BOOL dark = palette.dark;
        DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        COLORREF caption = palette.background;
        COLORREF captionText = palette.text;
        COLORREF border = palette.line;
        if (SameTheme(settings.theme, L"Dark"))
        {
            caption = RGB(24, 24, 24);
            captionText = RGB(204, 204, 204);
            border = RGB(43, 43, 43);
        }
        else if (SameTheme(settings.theme, L"Light"))
        {
            caption = RGB(221, 221, 221);
            captionText = RGB(51, 51, 51);
            border = RGB(229, 229, 229);
        }
        DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
        DwmSetWindowAttribute(window, DWMWA_TEXT_COLOR, &captionText, sizeof(captionText));
        DwmSetWindowAttribute(window, DWMWA_BORDER_COLOR, &border, sizeof(border));
        const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
        DwmSetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
        SetWindowTextW(window, I18n::settings[language]);
        if (view)
        {
            ComPtr<ICoreWebView2Controller2> controller;
            if (SUCCEEDED(view.As(&controller)))
            {
                COREWEBVIEW2_COLOR color{};
                color.A = 255;
                color.R = GetRValue(palette.background);
                color.G = GetGValue(palette.background);
                color.B = GetBValue(palette.background);
                controller->put_DefaultBackgroundColor(color);
            }
        }
        InvalidateRect(window, nullptr, FALSE);
    }

    JsonObject SettingsJson() const
    {
        JsonObject object;
        object.SetNamedValue(H(L"theme"), JsString(settings.theme));
        object.SetNamedValue(H(L"hideOnBlur"), JsBool(settings.hideOnBlur));
        object.SetNamedValue(H(L"clearOnHide"), JsBool(settings.clearOnHide));
        object.SetNamedValue(H(L"showIcons"), JsBool(settings.showIcons));
        object.SetNamedValue(H(L"hotkeyModifiers"), JsNumber(settings.hotkeyModifiers));
        object.SetNamedValue(H(L"hotkeyKey"), JsNumber(settings.hotkeyKey));
        object.SetNamedValue(H(L"backdrop"), JsNumber(static_cast<int>(settings.backdrop)));
        object.SetNamedValue(H(L"language"), JsNumber(static_cast<int>(settings.language)));
        object.SetNamedValue(H(L"useMyMemory"), JsBool(settings.useMyMemory));
        object.SetNamedValue(H(L"animations"), JsBool(settings.animations));
        object.SetNamedValue(H(L"headerProvider"), JsString(settings.headerProvider));
        object.SetNamedValue(H(L"uiFontFamily"), JsString(settings.uiFontFamily));
        object.SetNamedValue(H(L"uiFontSize"), JsNumber(settings.uiFontSize));

        JsonArray disabled;
        for (const auto& id : settings.disabledPlugins)
            disabled.Append(JsString(id));
        object.SetNamedValue(H(L"disabledPlugins"), disabled);

        JsonObject prefixes;
        for (const auto& [id, prefix] : settings.pluginPrefixes)
        {
            auto value = prefix;
            if (value.ends_with(L' ') && value != L" ")
                value.pop_back();
            prefixes.SetNamedValue(H(id), JsString(value));
        }
        object.SetNamedValue(H(L"pluginPrefixes"), prefixes);

        JsonObject credentials;
        for (const auto& [id, credential] : settings.pluginCredentials)
            credentials.SetNamedValue(H(id), JsString(credential));
        object.SetNamedValue(H(L"pluginCredentials"), credentials);

        JsonObject pluginOptions;
        for (const auto& [id, options] : settings.pluginOptions)
        {
            JsonObject values;
            for (const auto& [option, value] : options)
                values.SetNamedValue(H(option), JsBool(value));
            pluginOptions.SetNamedValue(H(id), values);
        }
        object.SetNamedValue(H(L"pluginOptions"), pluginOptions);
        return object;
    }

    JsonObject PaletteJson() const
    {
        JsonObject object;
        object.SetNamedValue(H(L"dark"), JsBool(palette.dark));
        object.SetNamedValue(H(L"background"), JsString(ColorHex(palette.background)));
        object.SetNamedValue(H(L"input"), JsString(ColorHex(palette.input)));
        object.SetNamedValue(H(L"line"), JsString(ColorHex(palette.line)));
        object.SetNamedValue(H(L"text"), JsString(ColorHex(palette.text)));
        object.SetNamedValue(H(L"subtitle"), JsString(ColorHex(palette.subtitle)));
        object.SetNamedValue(H(L"selection"), JsString(ColorHex(palette.selection)));
        object.SetNamedValue(H(L"selectedText"), JsString(ColorHex(palette.selectedText)));
        object.SetNamedValue(H(L"selectionIndicator"), JsString(ColorHex(palette.selectionIndicator)));
        object.SetNamedValue(H(L"accent"), JsString(ColorHex(palette.accent)));
        object.SetNamedValue(H(L"divider"), JsString(ColorHex(palette.divider)));
        object.SetNamedValue(H(L"results"), JsString(ColorHex(palette.results)));
        object.SetNamedValue(H(L"buttonText"), JsString(ColorHex(palette.buttonText)));
        return object;
    }

    JsonArray PluginsJson() const
    {
        JsonArray array;
        for (const auto& plugin : plugins)
        {
            JsonObject object;
            object.SetNamedValue(H(L"id"), JsString(plugin.id));
            object.SetNamedValue(H(L"category"), JsString(PluginCategory(plugin.id)));
            object.SetNamedValue(H(L"version"), JsString(plugin.version));
            object.SetNamedValue(H(L"author"), JsString(plugin.author));
            object.SetNamedValue(H(L"date"), JsString(plugin.date));
            object.SetNamedValue(H(L"credentialLabel"), JsString(plugin.credentialLabel));
            object.SetNamedValue(H(L"defaultPrefix"), JsString(plugin.defaultPrefix));
            object.SetNamedValue(H(L"hasHeader"), JsBool(plugin.hasHeader));
            object.SetNamedValue(H(L"hasSearch"), JsBool(plugin.hasSearch));
            JsonArray names;
            for (const auto& name : plugin.names)
                names.Append(JsString(name));
            object.SetNamedValue(H(L"names"), names);
            array.Append(object);
        }
        return array;
    }

    JsonArray StringsArray(const std::vector<std::wstring>& values) const
    {
        JsonArray array;
        for (const auto& value : values)
            array.Append(JsString(value));
        return array;
    }

    JsonObject StringsJson() const
    {
        JsonObject all;
        for (std::size_t index = 0; index < I18n::languages.size(); ++index)
        {
            const auto current = static_cast<I18n::Language>(index);
            JsonObject localized;
            for (const auto& entry : settingsTexts)
                localized.SetNamedValue(H(entry.key), JsString((*entry.text)[current]));
            all.SetNamedValue(H(I18n::languages[index].tag), localized);
        }
        return all;
    }

    JsonArray LanguagesJson() const
    {
        JsonArray array;
        for (const auto& option : I18n::languages)
        {
            JsonObject object;
            object.SetNamedValue(H(L"tag"), JsString(option.tag));
            object.SetNamedValue(H(L"name"), JsString(option.name));
            array.Append(object);
        }
        return array;
    }

    std::wstring InitJson(int initialPage) const
    {
        JsonObject root;
        root.SetNamedValue(H(L"settings"), SettingsJson());
        root.SetNamedValue(H(L"startup"), JsBool(startup));
        root.SetNamedValue(H(L"page"), JsNumber(initialPage));
        root.SetNamedValue(H(L"plugins"), PluginsJson());
        root.SetNamedValue(H(L"fonts"), StringsArray(fonts));
        root.SetNamedValue(H(L"themes"), StringsArray(themes));
        root.SetNamedValue(H(L"languages"), LanguagesJson());
        root.SetNamedValue(H(L"strings"), StringsJson());
        root.SetNamedValue(H(L"palette"), PaletteJson());
        root.SetNamedValue(H(L"dark"), JsBool(palette.dark));
        return Ws(root.Stringify());
    }

    std::wstring BuildHtml(int initialPage) const
    {
        auto html = ReadResourceText(IDR_SETTINGS_HTML);
        auto css = ReadResourceText(IDR_SETTINGS_CSS);
        auto script = ReadResourceText(IDR_SETTINGS_JS);
        auto init = InitJson(initialPage);
        for (std::size_t position = init.find(L"</"); position != std::wstring::npos;
             position = init.find(L"</", position + 3))
            init.replace(position, 2, L"<\\/");
        ReplaceAll(html, L"/*__CSS__*/", css);
        ReplaceAll(html, L"/*__JS__*/", script);
        ReplaceAll(html, L"/*__INIT__*/", init);
        return html;
    }

    void PostJson(const JsonObject& object) const
    {
        if (page)
            page->PostWebMessageAsJson(object.Stringify().c_str());
    }

    void PostToast(std::wstring_view text) const
    {
        if (!page)
            return;
        JsonObject message;
        message.SetNamedValue(H(L"type"), JsString(L"toast"));
        message.SetNamedValue(H(L"text"), JsString(text));
        PostJson(message);
    }

    void SendSync() const
    {
        if (!page || !ready)
            return;
        JsonObject message;
        message.SetNamedValue(H(L"type"), JsString(L"sync"));
        message.SetNamedValue(H(L"settings"), SettingsJson());
        message.SetNamedValue(H(L"palette"), PaletteJson());
        message.SetNamedValue(H(L"dark"), JsBool(palette.dark));
        message.SetNamedValue(H(L"startup"), JsBool(startup));
        PostJson(message);
    }

    void NavigateToPage(int index)
    {
        if (index < 0 || index > 4)
            return;
        if (!ready)
        {
            pendingPage = index;
            return;
        }
        JsonObject message;
        message.SetNamedValue(H(L"type"), JsString(L"navigate"));
        message.SetNamedValue(H(L"page"), JsNumber(index));
        PostJson(message);
    }

    void ReplyApplied(int requestId, bool ok, std::wstring_view error, bool warning)
    {
        JsonObject message;
        message.SetNamedValue(H(L"type"), JsString(L"applied"));
        message.SetNamedValue(H(L"requestId"), JsNumber(requestId));
        message.SetNamedValue(H(L"ok"), JsBool(ok));
        if (!ok)
        {
            message.SetNamedValue(H(L"error"), JsString(error));
        }
        else
        {
            message.SetNamedValue(H(L"palette"), PaletteJson());
            message.SetNamedValue(H(L"dark"), JsBool(palette.dark));
            message.SetNamedValue(H(L"startup"), JsBool(startup));
            if (warning)
                message.SetNamedValue(H(L"warning"), JsString(I18n::startupFailed[language]));
        }
        PostJson(message);
    }

    bool ParseChange(const JsonObject& message, Settings& parsed, bool& requestedStartup,
        int& requestId, std::wstring& error) const
    {
        requestId = static_cast<int>(JsonNumber(message, L"requestId", 0));
        requestedStartup = JsonBool(message, L"startup", startup);
        try
        {
            const auto object = message.GetNamedObject(H(L"settings"));
            parsed = settings;
            parsed.theme = JsonString(object, L"theme", parsed.theme);
            if (std::ranges::none_of(themes, [&](const std::wstring& theme) { return SameTheme(theme, parsed.theme); }))
            {
                error = I18n::saveFailed[language];
                return false;
            }
            parsed.hideOnBlur = JsonBool(object, L"hideOnBlur", parsed.hideOnBlur);
            parsed.clearOnHide = JsonBool(object, L"clearOnHide", parsed.clearOnHide);
            parsed.showIcons = JsonBool(object, L"showIcons", parsed.showIcons);
            parsed.hotkeyModifiers = static_cast<UINT>(JsonNumber(object, L"hotkeyModifiers", parsed.hotkeyModifiers));
            parsed.hotkeyKey = static_cast<UINT>(JsonNumber(object, L"hotkeyKey", parsed.hotkeyKey));
            parsed.backdrop = static_cast<Settings::Backdrop>(std::clamp(
                static_cast<int>(JsonNumber(object, L"backdrop", static_cast<int>(parsed.backdrop))), 0, 2));
            const int languageIndex = std::clamp(
                static_cast<int>(JsonNumber(object, L"language", static_cast<int>(parsed.language))), 0,
                static_cast<int>(I18n::languages.size()) - 1);
            parsed.language = static_cast<I18n::Language>(languageIndex);
            parsed.useMyMemory = JsonBool(object, L"useMyMemory", parsed.useMyMemory);
            parsed.animations = JsonBool(object, L"animations", parsed.animations);
            const auto provider = JsonString(object, L"headerProvider", parsed.headerProvider);
            if (provider.empty() || IsPluginIdentifier(provider))
                parsed.headerProvider = provider;
            parsed.uiFontFamily = SanitizeUiFont(JsonString(object, L"uiFontFamily", parsed.uiFontFamily));
            parsed.uiFontSize = std::clamp(static_cast<int>(JsonNumber(object, L"uiFontSize", parsed.uiFontSize)), 9, 18);

            parsed.disabledPlugins.clear();
            const auto disabled = object.GetNamedArray(H(L"disabledPlugins"));
            for (const auto& value : disabled)
            {
                const auto id = Ws(value.GetString());
                if (IsPluginIdentifier(id) &&
                    std::ranges::find(parsed.disabledPlugins, id) == parsed.disabledPlugins.end())
                    parsed.disabledPlugins.push_back(id);
            }

            parsed.pluginPrefixes.clear();
            const auto prefixes = object.GetNamedObject(H(L"pluginPrefixes"));
            for (const auto& pair : prefixes)
            {
                const auto id = Ws(pair.Key());
                const auto raw = TrimSpaces(pair.Value().GetString().c_str());
                if (!IsPluginIdentifier(id) || raw.empty())
                    continue;
                if (!ValidPluginKeyword(raw))
                {
                    error = I18n::invalidKeyword[language];
                    return false;
                }
                const auto plugin = std::ranges::find(plugins, id, &PluginInfo::id);
                if (plugin != plugins.end() && SameTheme(TrimSpaces(plugin->defaultPrefix), raw))
                    continue;
                parsed.pluginPrefixes.emplace(id, KeywordPrefix(raw));
            }

            parsed.pluginCredentials.clear();
            const auto credentials = object.GetNamedObject(H(L"pluginCredentials"));
            for (const auto& pair : credentials)
            {
                const auto id = Ws(pair.Key());
                const auto raw = TrimSpaces(pair.Value().GetString().c_str());
                if (IsPluginIdentifier(id) && !raw.empty())
                    parsed.pluginCredentials.emplace(id, raw.substr(0, 1024));
            }

            parsed.pluginOptions.clear();
            const auto options = object.GetNamedObject(H(L"pluginOptions"));
            for (const auto& pluginPair : options)
            {
                const auto id = Ws(pluginPair.Key());
                if (!IsPluginIdentifier(id))
                    continue;
                const auto values = pluginPair.Value().GetObject();
                for (const auto& optionPair : values)
                {
                    const auto option = Ws(optionPair.Key());
                    if (!IsPluginOption(option))
                        continue;
                    try
                    {
                        parsed.pluginOptions[id][option] = optionPair.Value().GetBoolean();
                    }
                    catch (...) {}
                }
            }
            return true;
        }
        catch (...)
        {
            error = I18n::saveFailed[language];
            return false;
        }
    }

    bool Validate(const Settings& parsed, std::wstring& error) const
    {
        if (!parsed.hotkeyModifiers || (parsed.hotkeyModifiers & ~(MOD_ALT | MOD_CONTROL | MOD_SHIFT)) ||
            !parsed.hotkeyKey || parsed.hotkeyKey > 0xFE || parsed.hotkeyKey == VK_SHIFT ||
            parsed.hotkeyKey == VK_CONTROL || parsed.hotkeyKey == VK_MENU || parsed.hotkeyKey == VK_F12)
        {
            error = I18n::invalidHotkey[language];
            return false;
        }
        const bool translationPresent = std::ranges::any_of(plugins, [](const PluginInfo& plugin) {
            return plugin.id == L"translation";
        });
        if (translationPresent && parsed.PluginEnabled(L"translation") &&
            !parsed.useMyMemory && parsed.PluginCredential(L"translation").empty())
        {
            error = I18n::enterTranslationKey[language];
            return false;
        }
        for (std::size_t index = 0; index < plugins.size(); ++index)
        {
            const auto& plugin = plugins[index];
            if (!plugin.hasSearch)
                continue;
            auto token = TrimSpaces(parsed.PluginPrefix(plugin.id, plugin.defaultPrefix));
            if (!ValidPluginKeyword(token))
            {
                error = I18n::invalidKeyword[language];
                return false;
            }
            if (token.empty())
                continue;
            for (std::size_t peerIndex = 0; peerIndex < index; ++peerIndex)
            {
                const auto& peer = plugins[peerIndex];
                if (!peer.hasSearch)
                    continue;
                const auto other = TrimSpaces(parsed.PluginPrefix(peer.id, peer.defaultPrefix));
                if (!other.empty() && CompareStringOrdinal(token.c_str(), -1, other.c_str(), -1, TRUE) == CSTR_EQUAL)
                {
                    error = I18n::keywordInUse[language] + std::wstring(L" · ") + token + L" (" +
                        peer.names[static_cast<std::size_t>(language)] + L" / " +
                        plugin.names[static_cast<std::size_t>(language)] + L")";
                    return false;
                }
            }
        }
        return true;
    }

    void OnChange(const JsonObject& message)
    {
        Settings parsed;
        bool requestedStartup = startup;
        int requestId = 0;
        std::wstring error;
        if (!ParseChange(message, parsed, requestedStartup, requestId, error))
        {
            ReplyApplied(requestId, false, error, false);
            return;
        }
        if (!Validate(parsed, error))
        {
            ReplyApplied(requestId, false, error, false);
            return;
        }
        if (apply)
        {
            if (const wchar_t* applyError = apply(parsed))
            {
                ReplyApplied(requestId, false, applyError, false);
                return;
            }
        }
        settings = parsed;
        language = parsed.language;
        palette = LauncherPalette(parsed.theme);
        bool warning = false;
        if (!SetLauncherStartup(requestedStartup))
            warning = true;
        startup = IsLauncherStartupRegistered();
        UpdateWindowTheme();
        ReplyApplied(requestId, true, {}, warning);
    }

    void OnOpenFolder(const JsonObject& message)
    {
        const auto kind = JsonString(message, L"kind");
        if (kind != L"themes")
            return;
        const auto path = ThemesFolder();
        std::error_code folderError;
        if (!path.empty())
            std::filesystem::create_directories(path, folderError);
        if (path.empty() || folderError ||
            reinterpret_cast<INT_PTR>(ShellExecuteW(window, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
            PostToast(I18n::themesFolderFailed[language]);
    }

    void OnWebMessage(const std::wstring& json)
    {
        try
        {
            const auto message = JsonObject::Parse(H(json));
            const auto type = Ws(message.GetNamedString(H(L"type")));
            if (type == L"change")
                OnChange(message);
            else if (type == L"openFolder")
                OnOpenFolder(message);
        }
        catch (...)
        {
        }
    }

    void Fail()
    {
        if (!window || closed)
            return;
        LogFailure();
        MessageBoxW(window, I18n::settingsViewFailed[language], L"ShiroLauncher", MB_OK | MB_ICONERROR);
        DestroyWindow(window);
    }

    void OnNavigationCompleted(ICoreWebView2NavigationCompletedEventArgs* args)
    {
        if (closed || !window)
            return;
        BOOL success = FALSE;
        if (args)
            args->get_IsSuccess(&success);
        if (!success)
        {
            Fail();
            return;
        }
        ready = true;
        if (pendingPage >= 0)
        {
            const int pageIndex = pendingPage;
            pendingPage = -1;
            NavigateToPage(pageIndex);
        }
        ShowWindow(window, SW_SHOW);
        SetForegroundWindow(window);
        if (view)
            view->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    }

    bool Attach(ICoreWebView2Controller* controller)
    {
        if (!controller || !window)
            return false;
        view = controller;
        const HRESULT coreResult = view->get_CoreWebView2(&page);
        if (FAILED(coreResult) || !page)
        {
            SetFailure("core-webview", coreResult);
            return false;
        }
        view->put_IsVisible(TRUE);
        FitView();
        ComPtr<ICoreWebView2Settings> preferences;
        if (SUCCEEDED(page->get_Settings(&preferences)) && preferences)
        {
            preferences->put_AreDefaultContextMenusEnabled(FALSE);
            preferences->put_IsStatusBarEnabled(FALSE);
            preferences->put_AreDevToolsEnabled(FALSE);
            preferences->put_IsZoomControlEnabled(FALSE);
        }
        ComPtr<ICoreWebView2Controller2> controller2;
        if (SUCCEEDED(view.As(&controller2)))
        {
            COREWEBVIEW2_COLOR color{};
            color.A = 255;
            color.R = GetRValue(palette.background);
            color.G = GetGValue(palette.background);
            color.B = GetBValue(palette.background);
            controller2->put_DefaultBackgroundColor(color);
        }
        EventRegistrationToken token{};
        const auto weak = weak_from_this();
        const HRESULT messageResult = page->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                const auto self = weak.lock();
                if (!self || !args)
                    return S_OK;
                LPWSTR raw = nullptr;
                if (SUCCEEDED(args->get_WebMessageAsJson(&raw)) && raw)
                {
                    const std::wstring message(raw);
                    CoTaskMemFree(raw);
                    self->OnWebMessage(message);
                }
                else if (raw)
                {
                    CoTaskMemFree(raw);
                }
                return S_OK;
            }).Get(), &token);
        if (FAILED(messageResult))
        {
            SetFailure("web-message", messageResult);
            return false;
        }
        const HRESULT navigationResult = page->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                const auto self = weak.lock();
                if (self)
                    self->OnNavigationCompleted(args);
                return S_OK;
            }).Get(), &token);
        if (FAILED(navigationResult))
        {
            SetFailure("navigation-event", navigationResult);
            return false;
        }
        const int initialPage = pendingPage >= 0 ? pendingPage : 0;
        pendingPage = -1;
        const auto html = BuildHtml(initialPage);
        const HRESULT navigateResult = page->NavigateToString(html.c_str());
        if (FAILED(navigateResult))
        {
            SetFailure("navigate-to-string", navigateResult);
            return false;
        }
        return true;
    }

    void StartWebView()
    {
        const auto folder = DataFolder();
        if (folder.empty())
        {
            SetFailure("data-folder");
            Fail();
            return;
        }
        const auto data = folder / L"WebView2Settings";
        std::error_code folderError;
        std::filesystem::create_directories(data, folderError);
        const auto weak = weak_from_this();
        const HRESULT status = CreateCoreWebView2EnvironmentWithOptions(nullptr, data.c_str(), nullptr,
            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
                [weak](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                    const auto self = weak.lock();
                    if (!self || !self->window || self->closed)
                        return S_OK;
                    if (FAILED(result) || !environment)
                    {
                        self->SetFailure("environment", result);
                        self->Fail();
                        return S_OK;
                    }
                    const HRESULT create = environment->CreateCoreWebView2Controller(self->window,
                        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                            [weak](HRESULT readyResult, ICoreWebView2Controller* controller) -> HRESULT {
                                const auto state = weak.lock();
                                if (!state || !state->window || state->closed)
                                {
                                    if (controller)
                                        controller->Close();
                                    return S_OK;
                                }
                                if (FAILED(readyResult) || !controller)
                                {
                                    if (controller)
                                        controller->Close();
                                    state->SetFailure("controller", readyResult);
                                    state->Fail();
                                    return S_OK;
                                }
                                if (!state->Attach(controller))
                                {
                                    controller->Close();
                                    state->Fail();
                                }
                                return S_OK;
                            }).Get());
                    if (FAILED(create))
                    {
                        self->SetFailure("controller-create-call", create);
                        self->Fail();
                    }
                    return S_OK;
                }).Get());
        if (FAILED(status))
        {
            SetFailure("environment-call", status);
            Fail();
        }
    }
};

void OnSettingsWindowMessage(LRESULT& result, HWND window, UINT message, WPARAM wparam, LPARAM lparam,
    WebSettingsState& state)
{
    switch (message)
    {
    case WM_SIZE:
        if (state.view)
        {
            state.view->put_IsVisible(wparam != SIZE_MINIMIZED);
            state.FitView();
        }
        result = 0;
        break;
    case WM_MOVE:
        if (state.view)
            state.view->NotifyParentWindowPositionChanged();
        result = 0;
        break;
    case WM_SETFOCUS:
        if (state.view)
            state.view->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        result = 0;
        break;
    case WM_DPICHANGED:
    {
        const auto* bounds = reinterpret_cast<const RECT*>(lparam);
        SetWindowPos(window, nullptr, bounds->left, bounds->top, bounds->right - bounds->left,
            bounds->bottom - bounds->top, SWP_NOZORDER | SWP_NOACTIVATE);
        result = 0;
        break;
    }
    case WM_GETMINMAXINFO:
    {
        auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
        const UINT dpi = GetDpiForWindow(window);
        info->ptMinTrackSize.x = MulDiv(minimumWidth, static_cast<int>(dpi ? dpi : 96), 96);
        info->ptMinTrackSize.y = MulDiv(minimumHeight, static_cast<int>(dpi ? dpi : 96), 96);
        result = 0;
        break;
    }
    case WM_KEYDOWN:
        if (wparam == 'F' && (GetKeyState(VK_CONTROL) < 0))
        {
            JsonObject messageObject;
            messageObject.SetNamedValue(H(L"type"), JsString(L"focusSearch"));
            state.PostJson(messageObject);
            result = 0;
        }
        break;
    default:
        break;
    }
}

LRESULT CALLBACK SettingsWebProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCCREATE)
    {
        const auto& create = *reinterpret_cast<const CREATESTRUCTW*>(lparam);
        auto* state = reinterpret_cast<WebSettingsState*>(create.lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        if (state)
            state->window = window;
    }
    auto* state = reinterpret_cast<WebSettingsState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!state)
        return DefWindowProcW(window, message, wparam, lparam);

    LRESULT handled = 0;
    OnSettingsWindowMessage(handled, window, message, wparam, lparam, *state);
    switch (message)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint{};
        const HDC dc = BeginPaint(window, &paint);
        SetDCBrushColor(dc, state->palette.background);
        FillRect(dc, &paint.rcPaint, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        EndPaint(window, &paint);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        state->closed = true;
        state->ready = false;
        if (state->view)
        {
            state->view->Close();
            state->view.Reset();
        }
        state->page.Reset();
        state->window = nullptr;
        return 0;
    case WM_NCDESTROY:
    {
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        if (activeSettings.get() == state)
            activeSettings.reset();
        return 0;
    }
    default:
        break;
    }
    if (message == WM_SIZE || message == WM_MOVE || message == WM_SETFOCUS || message == WM_DPICHANGED ||
        message == WM_GETMINMAXINFO || (message == WM_KEYDOWN && wparam == 'F' && (GetKeyState(VK_CONTROL) < 0)))
        return handled;
    return DefWindowProcW(window, message, wparam, lparam);
}

bool RegisterSettingsWindow(HINSTANCE instance)
{
    WNDCLASSEXW type{ sizeof(type) };
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_SHIROLAUNCHER));
    type.hIconSm = type.hIcon;
    type.lpfnWndProc = SettingsWebProc;
    type.lpszClassName = settingsWindowClass;
    if (RegisterClassExW(&type))
        return true;
    return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

HWND OpenWebSettings(const Settings& settings, const std::vector<PluginInfo>& plugins,
    const std::function<const wchar_t*(const Settings&)>& apply)
{
    const auto state = std::make_shared<WebSettingsState>();
    state->settings = settings;
    state->plugins = plugins;
    state->apply = apply;
    state->language = settings.language;
    state->palette = LauncherPalette(settings.theme);
    state->startup = IsLauncherStartupRegistered();
    state->themes = ListThemes();
    state->fonts = EnumerateFonts();
    activeSettings = state;

    const HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!RegisterSettingsWindow(instance))
    {
        activeSettings.reset();
        return nullptr;
    }

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int dpi = static_cast<int>(GetDpiForSystem());
    const int width = std::min(MulDiv(defaultWidth, dpi, 96), static_cast<int>(work.right - work.left));
    const int height = std::min(MulDiv(defaultHeight, dpi, 96), static_cast<int>(work.bottom - work.top));
    const int x = work.left + (work.right - work.left - width) / 2;
    const int y = work.top + (work.bottom - work.top - height) / 2;
    const HWND window = CreateWindowExW(WS_EX_APPWINDOW, settingsWindowClass, I18n::settings[state->language],
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, width, height, nullptr, nullptr, instance, state.get());
    if (!window)
    {
        activeSettings.reset();
        return nullptr;
    }
    state->window = window;
    state->UpdateWindowTheme();
    ShowWindow(window, SW_SHOW);
    state->StartWebView();
    if (!IsWindow(window))
    {
        activeSettings.reset();
        return nullptr;
    }
    return window;
}
}

HWND OpenLauncherSettings(const Settings& settings, std::vector<PluginInfo> plugins,
    std::function<const wchar_t*(const Settings&)> apply)
{
    if (WebViewAvailable())
    {
        if (const HWND window = OpenWebSettings(settings, plugins, apply))
            return window;
    }
    return OpenNativeLauncherSettings(settings, std::move(plugins), std::move(apply));
}

void SelectLauncherSettingsPage(HWND dialog, int page)
{
    if (activeSettings && activeSettings->window == dialog)
    {
        activeSettings->NavigateToPage(page);
        return;
    }
    const int nativePage = page == static_cast<int>(SettingsSection::Plugins) ? 2 :
        page == static_cast<int>(SettingsSection::Launcher) ? 1 : 0;
    const HWND navigation = GetDlgItem(dialog, IDC_SETTINGS_NAV);
    if (!navigation)
        return;
    SendMessageW(navigation, LB_SETCURSEL, nativePage, 0);
    SendMessageW(dialog, WM_COMMAND, MAKEWPARAM(IDC_SETTINGS_NAV, LBN_SELCHANGE),
        reinterpret_cast<LPARAM>(navigation));
}

void SelectLauncherSettingsTheme(HWND dialog, const std::wstring& theme)
{
    if (activeSettings && activeSettings->window == dialog)
    {
        activeSettings->settings.theme = theme;
        activeSettings->UpdateWindowTheme();
        activeSettings->SendSync();
        return;
    }
    SelectNativeLauncherSettingsTheme(dialog, theme);
}

bool HandleLauncherSettingsInput(HWND dialog, MSG& message)
{
    if (activeSettings && activeSettings->window == dialog)
        return false;
    return HandleNativeLauncherSettingsInput(dialog, message);
}
