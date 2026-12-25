#include "PluginApi.h"
#include "WebApps.h"
#include "Drawing.h"
#include <algorithm>

namespace
{
bool Contains(std::wstring_view candidate, std::wstring_view query)
{
    for (std::size_t i = 0; i + query.size() <= candidate.size(); ++i)
        if (CompareStringOrdinal(candidate.data() + i, static_cast<int>(query.size()), query.data(),
                static_cast<int>(query.size()), TRUE) == CSTR_EQUAL)
            return true;
    return false;
}

void WINAPI Query(const PluginQuery* query)
{
    if (!*query->text)
        return;
    const auto language = static_cast<I18n::Language>(query->language);
    const Drawing::Session drawing;
    for (const auto& app : webApps)
    {
        if (query->cancelled(query->context))
            break;
        if (!Contains(app.name, query->text) && !Contains(app.id, query->text) && !Contains(app.keyword, query->text))
            continue;
        const auto icon = query->showIcons ? LoadWebAppIcon(app) : WebIcon{};
        const bool exact = CompareStringOrdinal(app.name, -1, query->text, -1, TRUE) == CSTR_EQUAL;
        const PluginItem item{ app.name, I18n::website[language], app.id, PluginAction::RunInWindow,
            app.url, nullptr, icon.get(), exact ? 1u : 2048u, app.initials, app.accent };
        query->emit(query->context, &item);
    }
}

int WINAPI Run(const wchar_t* value, HINSTANCE instance, unsigned language, const PluginWindowStyle* style)
{
    const auto app = std::ranges::find_if(webApps, [&](const WebApp& entry) { return std::wstring_view(entry.id) == value; });
    if (app == std::end(webApps))
        return 1;
    return RunWebApp(instance, *app, static_cast<I18n::Language>(language), *style);
}

const PluginDescriptor plugin{ pluginApiVersion, L"web",
    { L"Web apps", L"网页应用", L"網頁應用程式", L"ウェブアプリ", L"웹 앱" },
    L"1.0", L"ShiroLauncher", L"2026-12-25", L"", 0, Query, nullptr, Run };
}

extern "C" __declspec(dllexport) const PluginDescriptor* WINAPI ShiroGetPluginV1() { return &plugin; }
