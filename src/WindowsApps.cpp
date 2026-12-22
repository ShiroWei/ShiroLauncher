#include "WindowsApps.h"

#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <array>
#include <memory>
#include <optional>

namespace
{
std::filesystem::path ProgramsFolder(REFKNOWNFOLDERID id)
{
    PWSTR raw = nullptr;
    const HRESULT result = SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, CoTaskMemFree);
    return SUCCEEDED(result) && path ? std::filesystem::path(path.get()) : std::filesystem::path{};
}

bool Equals(std::wstring_view left, std::wstring_view right)
{
    if (left.size() != right.size())
        return false;
    return left.empty() || CompareStringOrdinal(left.data(), static_cast<int>(left.size()),
        right.data(), static_cast<int>(right.size()), TRUE) == CSTR_EQUAL;
}

struct Match
{
    int tier;
    std::size_t offset;
};

std::optional<Match> Rank(std::wstring_view name, std::wstring_view query)
{
    if (query.empty() || Equals(name, query))
        return Match{ 0, 0 };
    if (query.size() > name.size())
        return std::nullopt;

    std::optional<Match> substring;
    for (std::size_t i = 0; i <= name.size() - query.size(); ++i)
    {
        if (!Equals(name.substr(i, query.size()), query))
            continue;
        if (i == 0)
            return Match{ 1, 0 };
        if (std::wstring_view(L" _-.(（").find(name[i - 1]) != std::wstring_view::npos)
            return Match{ 2, i };
        if (!substring)
            substring = Match{ 3, i };
    }
    if (substring)
        return substring;

    // Compare complete UTF-16 characters so a surrogate pair is never split.
    const auto characterWidth = [](std::wstring_view text, std::size_t pos) -> std::size_t {
        const auto first = text[pos];
        return first >= 0xD800 && first <= 0xDBFF && pos + 1 < text.size() &&
            text[pos + 1] >= 0xDC00 && text[pos + 1] <= 0xDFFF ? 2 : 1;
    };
    std::size_t next = 0;
    for (std::size_t i = 0; i < name.size();)
    {
        const auto width = characterWidth(name, i);
        const auto queryWidth = characterWidth(query, next);
        if (Equals(name.substr(i, width), query.substr(next, queryWidth)))
        {
            next += queryWidth;
            if (next == query.size())
                return Match{ 4, i + width - query.size() };
        }
        i += width;
    }
    return std::nullopt;
}
}

std::vector<WindowsApp> IndexWindowsApps(std::stop_token stop)
{
    std::vector<WindowsApp> apps;
    for (const auto* id : std::array{ &FOLDERID_Programs, &FOLDERID_CommonPrograms })
    {
        if (stop.stop_requested())
            break;
        const auto root = ProgramsFolder(*id);
        if (root.empty())
            continue;

        std::error_code error;
        auto iterator = std::filesystem::recursive_directory_iterator(
            root, std::filesystem::directory_options::skip_permission_denied, error);
        const std::filesystem::recursive_directory_iterator end;
        while (iterator != end && !stop.stop_requested())
        {
            const auto& entry = *iterator;
            if (Equals(entry.path().extension().native(), L".lnk") && entry.is_regular_file(error))
                apps.push_back({ entry.path().stem().native(), entry.path() });
            iterator.increment(error);
        }
    }

    std::ranges::sort(apps, [](const WindowsApp& left, const WindowsApp& right) {
        const int order = CompareStringOrdinal(left.name.c_str(), -1, right.name.c_str(), -1, TRUE);
        return order == CSTR_EQUAL ? left.shortcut.native() < right.shortcut.native() : order == CSTR_LESS_THAN;
    });
    apps.erase(std::unique(apps.begin(), apps.end(), [](const WindowsApp& left, const WindowsApp& right) {
        return Equals(left.shortcut.native(), right.shortcut.native());
    }), apps.end());
    return apps;
}

std::vector<std::size_t> SearchWindowsApps(const std::vector<WindowsApp>& apps, std::wstring_view query)
{
    const auto start = query.find_first_not_of(L" \t\u3000");
    query = start == std::wstring_view::npos ? std::wstring_view{} :
        query.substr(start, query.find_last_not_of(L" \t\u3000") - start + 1);

    struct Result
    {
        Match match;
        std::size_t index;
    };
    std::vector<Result> ranked;
    for (std::size_t i = 0; i < apps.size(); ++i)
    {
        if (const auto match = Rank(apps[i].name, query))
            ranked.push_back({ *match, i });
    }

    const auto limit = (std::min)(ranked.size(), std::size_t{ 100 });
    std::partial_sort(ranked.begin(), ranked.begin() + limit, ranked.end(), [](const Result& left, const Result& right) {
        if (left.match.tier != right.match.tier)
            return left.match.tier < right.match.tier;
        if (left.match.offset != right.match.offset)
            return left.match.offset < right.match.offset;
        return left.index < right.index;
    });

    std::vector<std::size_t> results;
    results.reserve(limit);
    for (std::size_t i = 0; i < limit; ++i)
        results.push_back(ranked[i].index);
    return results;
}
