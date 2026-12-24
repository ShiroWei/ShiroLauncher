#include "SearchCommands.h"

#include <atlbase.h>
#include <atldbcli.h>
#include <shlwapi.h>

#include <algorithm>

namespace
{
struct IndexedFile
{
    wchar_t url[32768]{};
    DBSTATUS status{};

    BEGIN_COLUMN_MAP(IndexedFile)
        COLUMN_ENTRY_STATUS(1, url, status)
    END_COLUMN_MAP()
};

std::wstring NamePattern(std::wstring_view query)
{
    std::wstring pattern = L"%";
    for (const wchar_t c : query)
    {
        switch (c)
        {
        case L'\'': pattern += L"''"; break;
        case L'%': pattern += L"[%]"; break;
        case L'_': pattern += L"[_]"; break;
        case L'[': pattern += L"[[]"; break;
        default: pattern += c; break;
        }
    }
    pattern += L'%';
    return pattern;
}
}

std::vector<FileResult> FindIndexedFiles(std::wstring_view query, std::stop_token stop)
{
    if (query.empty() || stop.stop_requested())
        return {};
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
        return {};
    struct Apartment { ~Apartment() { CoUninitialize(); } } apartment;

    CDataSource source;
    if (FAILED(source.OpenFromInitializationString(
        L"Provider=Search.CollatorDSO.1;Extended Properties=\"Application=Windows\"")))
        return {};
    CSession session;
    if (FAILED(session.Open(source)) || stop.stop_requested())
        return {};

    // Limit matches at the provider and query file-system items, including directories.
    const auto sql = L"SELECT TOP 80 System.ItemUrl FROM SystemIndex "
        L"WHERE System.ItemUrl LIKE 'file:%' AND System.FileName LIKE '" + NamePattern(query) + L"' "
        L"ORDER BY System.FileName";
    CCommand<CAccessor<IndexedFile>> command;
    if (FAILED(command.Open(session, sql.c_str())))
        return {};

    std::vector<FileResult> results;
    while (!stop.stop_requested() && command.MoveNext() == S_OK)
    {
        if (command.status != DBSTATUS_S_OK || !command.url[0])
            continue;
        wchar_t buffer[32768]{};
        DWORD length = static_cast<DWORD>(std::size(buffer));
        if (FAILED(PathCreateFromUrlW(command.url, buffer, &length, 0)))
            continue;
        const std::filesystem::path path(buffer);
        if (!path.is_absolute() || path.filename().empty() ||
            GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
            continue;
        if (std::ranges::none_of(results, [&](const FileResult& item) {
                return CompareStringOrdinal(item.path.c_str(), -1, path.c_str(), -1, TRUE) == CSTR_EQUAL;
            }))
            results.push_back({ path.filename().native(), path });
    }
    return results;
}
