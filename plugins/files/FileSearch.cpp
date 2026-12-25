#include "FileSearch.h"

#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <chrono>
#include <deque>
#include <memory>

namespace
{
bool Equals(std::wstring_view left, std::wstring_view right)
{
    return left.size() == right.size() && CompareStringOrdinal(left.data(), static_cast<int>(left.size()),
        right.data(), static_cast<int>(right.size()), TRUE) == CSTR_EQUAL;
}

int RankFile(std::wstring_view name, std::wstring_view query)
{
    for (std::size_t offset = 0; offset + query.size() <= name.size(); ++offset)
        if (Equals(name.substr(offset, query.size()), query))
            return offset != 0 ? 2 : name.size() == query.size() ? 0 : 1;
    return 3;
}
std::filesystem::path ProfileFolder()
{
    PWSTR path = nullptr;
    const auto status = SHGetKnownFolderPath(FOLDERID_Profile, KF_FLAG_DEFAULT, nullptr, &path);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> root(path, CoTaskMemFree);
    return SUCCEEDED(status) && root ? std::filesystem::path(root.get()) : std::filesystem::path{};
}

std::vector<FileResult> FindProfileFiles(const std::filesystem::path& root, std::wstring_view query, PluginStop stop)
{
    if (root.empty())
        return {};
    std::deque<std::filesystem::path> directories{ root };
    std::vector<FileResult> buckets[3];
    constexpr std::size_t limit = 40;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1200);
    std::size_t visited = 0;
    const auto scanning = [&] {
        return !stop.stop_requested() && visited < 100000 && std::chrono::steady_clock::now() < deadline;
    };
    while (!directories.empty() && scanning())
    {
        auto parent = std::move(directories.front());
        directories.pop_front();
        WIN32_FIND_DATAW entry{};
        const HANDLE handle = FindFirstFileExW((parent / L"*").c_str(), FindExInfoBasic, &entry,
            FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (handle == INVALID_HANDLE_VALUE)
            continue;
        const std::unique_ptr<void, decltype(&FindClose)> release(handle, FindClose);
        do
        {
            if (!scanning())
                break;
            const std::wstring_view name = entry.cFileName;
            if (name == L"." || name == L"..")
                continue;
            ++visited;
            const int rank = RankFile(name, query);
            if (rank < 3 && buckets[rank].size() < limit)
                buckets[rank].push_back({ std::wstring(name), parent / name });
            if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                directories.push_back(parent / name);
        } while (FindNextFileW(handle, &entry));
        if (buckets[0].size() >= limit)
            break;
    }
    std::vector<FileResult> results;
    for (auto& bucket : buckets)
        for (auto& result : bucket)
        {
            if (results.size() == limit)
                return results;
            results.push_back(std::move(result));
        }
    return results;
}

}

std::vector<FileResult> FindFiles(std::wstring_view query, PluginStop stop)
{
    if (query.empty())
        return {};
    auto results = FindIndexedFiles(query, stop);
    if (stop.stop_requested())
        return {};
    std::erase_if(results, [&](const FileResult& item) { return RankFile(item.name, query) == 3; });
    const auto root = ProfileFolder();
    if (results.empty())
        return FindProfileFiles(root, query, stop);
    std::ranges::stable_sort(results, {}, [&](const FileResult& item) { return RankFile(item.name, query); });

    // An indexed partial match can otherwise hide an exact name directly in the user folder.
    if (!root.empty() && query != L"." && query != L".." && query.back() != L'.' &&
        query.find_first_of(L"\\/:*?\"<>|") == query.npos)
    {
        auto exact = root / query;
        if (GetFileAttributesW(exact.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            std::erase_if(results, [&](const FileResult& item) { return Equals(item.path.native(), exact.native()); });
            results.insert(results.begin(), FileResult{ std::wstring(query), std::move(exact) });
        }
    }
    if (results.size() > 40)
        results.resize(40);
    return results;
}
