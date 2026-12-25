#include "PluginApi.h"
#include "FileSearch.h"
#include "Strings.h"

namespace
{
void WINAPI Query(const PluginQuery* query)
{
    const auto language = static_cast<I18n::Language>(query->language);
    if (!*query->text)
    {
        query->status(query->context, I18n::fileHint[language]);
        return;
    }
    for (const auto& file : FindFiles(query->text, { *query }))
    {
        const PluginItem item{ file.name.c_str(), file.path.c_str(), file.path.c_str(), PluginAction::OpenFile };
        query->emit(query->context, &item);
    }
    query->status(query->context, I18n::noFiles[language]);
}

const PluginDescriptor plugin{ pluginApiVersion, L"files",
    { L"File search", L"文件搜索", L"檔案搜尋", L"ファイル検索", L"파일 검색" },
    L"1.0", L"ShiroLauncher", L"2026-12-25", L"f ", 220, Query };
}

extern "C" __declspec(dllexport) const PluginDescriptor* WINAPI ShiroGetPluginV1() { return &plugin; }
