#include "Translation.h"
#include "Strings.h"

namespace
{
std::wstring_view Trim(std::wstring_view query)
{
    constexpr std::wstring_view spaces = L" \t\u3000";
    const auto first = query.find_first_not_of(spaces);
    return first == query.npos ? std::wstring_view{} : query.substr(first, query.find_last_not_of(spaces) - first + 1);
}

std::pair<std::wstring, std::wstring> TranslationInput(std::wstring_view query, bool deepSeek)
{
    const auto arrow = query.rfind(L"->");
    if (arrow != query.npos)
    {
        struct Target { std::wstring_view alias, locale, name; };
        constexpr Target targets[]{
            { L"zhs", L"zh-CN", L"Simplified Chinese" }, { L"zht", L"zh-TW", L"Traditional Chinese" },
            { L"en", L"en", L"English" }, { L"ja", L"ja", L"Japanese" }, { L"ko", L"ko", L"Korean" },
            { L"fr", L"fr", L"French" }, { L"ru", L"ru", L"Russian" }
        };
        const auto code = Trim(query.substr(arrow + 2));
        for (const auto& [alias, locale, name] : targets)
            if (code == alias)
                return { std::wstring(Trim(query.substr(0, arrow))), std::wstring(deepSeek ? name : locale) };
    }
    return { std::wstring(query), deepSeek ? L"Simplified Chinese if the source is not Chinese; otherwise English" : L"" };
}

void WINAPI Query(const PluginQuery* query)
{
    const auto language = static_cast<I18n::Language>(query->language);
    auto [text, target] = TranslationInput(query->text, *query->credential != 0);
    if (text.empty())
    {
        query->status(query->context, I18n::translateHint[language]);
        return;
    }

    static std::wstring previousText, previousTarget, previousCredential, previousResult;
    const std::wstring key(query->credential);
    std::wstring result;
    if (text == previousText && target == previousTarget && key == previousCredential)
        result = previousResult;
    else
    {
        const PluginStop stop{ *query };
        result = key.empty() ? TranslateWithMyMemory(text, target, stop) : TranslateWithDeepSeek(text, target, key, stop);
        if (!result.empty() && !stop.stop_requested())
        {
            previousText = std::move(text);
            previousTarget = std::move(target);
            previousCredential = key;
            previousResult = result;
        }
    }
    if (result.empty())
        query->status(query->context, (key.empty() ? I18n::myMemoryFailed : I18n::translateFailed)[language]);
    else
    {
        const PluginItem item{ result.c_str(), I18n::copyTranslation[language], result.c_str(), PluginAction::Copy };
        query->emit(query->context, &item);
    }
}

const PluginDescriptor plugin{ pluginApiVersion, L"translation",
    { L"Translation", L"翻译", L"翻譯", L"翻訳", L"번역" },
    L"1.0", L"ShiroLauncher", L"2026-12-25", L"w ", 500, Query, nullptr, nullptr, L"DeepSeek API Key" };
}

extern "C" __declspec(dllexport) const PluginDescriptor* WINAPI ShiroGetPluginV1() { return &plugin; }
