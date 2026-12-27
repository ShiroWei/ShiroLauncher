#include "PluginApi.h"
#include "SteamLibrary.h"

#include <shellapi.h>

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace
{
std::wstring_view Trim(std::wstring_view text)
{
    constexpr std::wstring_view spaces = L" \t\u3000";
    const auto first = text.find_first_not_of(spaces);
    return first == text.npos ? std::wstring_view{} :
        text.substr(first, text.find_last_not_of(spaces) - first + 1);
}

bool Equals(std::wstring_view left, std::wstring_view right)
{
    if (left.size() != right.size())
        return false;
    return left.empty() || CompareStringOrdinal(left.data(), static_cast<int>(left.size()),
        right.data(), static_cast<int>(right.size()), TRUE) == CSTR_EQUAL;
}

bool IsDigits(std::wstring_view value)
{
    return !value.empty() && std::ranges::all_of(value, [](wchar_t c) { return c >= L'0' && c <= L'9'; });
}

bool IsBoundary(wchar_t c)
{
    return std::wstring_view(L" \t\u3000_-.([':{/\\").find(c) != std::wstring_view::npos;
}

struct Match
{
    int tier;
    std::size_t offset;
};

std::optional<Match> RankName(std::wstring_view name, std::wstring_view query)
{
    if (query.empty())
        return Match{ 0, 0 };
    if (Equals(name, query))
        return Match{ 0, 0 };
    if (query.size() > name.size())
        return std::nullopt;
    if (Equals(name.substr(0, query.size()), query))
        return Match{ 1, 0 };
    std::optional<Match> substring;
    for (std::size_t i = 1; i + query.size() <= name.size(); ++i)
    {
        if (!Equals(name.substr(i, query.size()), query))
            continue;
        if (IsBoundary(name[i - 1]))
            return Match{ 2, i };
        if (!substring)
            substring = Match{ 3, i };
    }
    return substring;
}

std::optional<Match> RankAppId(std::wstring_view appId, std::wstring_view query)
{
    if (!IsDigits(query))
        return std::nullopt;
    if (appId == query)
        return Match{ 0, 0 };
    if (query.size() >= 3 && appId.starts_with(query))
        return Match{ 4, 0 };
    if (query.size() >= 4)
    {
        const auto position = appId.find(query);
        if (position != std::wstring_view::npos)
            return Match{ 5, position };
    }
    return std::nullopt;
}

BOOL WINAPI Invoke(const wchar_t* value, HWND)
{
    if (!value || !IsDigits(value))
        return FALSE;
    const std::wstring url = L"steam://rungameid/" + std::wstring(value);
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr,
        SW_SHOWNORMAL)) > 32;
}

void WINAPI Query(const PluginQuery* query)
{
    const PluginStop stop{ *query };
    std::wstring_view text = Trim(query->text);
    bool listAll = false;
    constexpr std::wstring_view steamWord = L"steam";
    if (text.size() >= steamWord.size() && Equals(text.substr(0, steamWord.size()), steamWord))
    {
        if (text.size() == steamWord.size())
        {
            listAll = true;
            text = {};
        }
        else if (IsBoundary(text[steamWord.size()]))
        {
            text = Trim(text.substr(steamWord.size() + 1));
            if (text.empty())
                listAll = true;
        }
    }

    const auto games = InstalledSteamGames();
    if (games.empty())
        return;
    auto emit = [query, &games](std::size_t index, unsigned rank) {
        const auto& game = games[index];
        const std::wstring subtitle = L"Steam · " + game.appId;
        const PluginItem item{ game.name.c_str(), subtitle.c_str(), game.appId.c_str(),
            PluginAction::Invoke, nullptr, nullptr, nullptr, rank, L"S", RGB(27, 40, 56) };
        query->emit(query->context, &item);
    };

    if (listAll)
    {
        const auto limit = (std::min)(games.size(), std::size_t{ 100 });
        for (std::size_t i = 0; i < limit && !stop.stop_requested(); ++i)
            emit(i, 4096u + static_cast<unsigned>(i));
        return;
    }
    if (text.empty())
        return;

    struct Ranked
    {
        std::size_t index;
        Match match;
    };
    std::vector<Ranked> ranked;
    for (std::size_t i = 0; i < games.size(); ++i)
    {
        std::optional<Match> best;
        const auto consider = [&](std::optional<Match> candidate) {
            if (!candidate)
                return;
            if (!best || candidate->tier < best->tier ||
                (candidate->tier == best->tier && candidate->offset < best->offset))
                best = candidate;
        };
        consider(RankName(games[i].name, text));
        consider(RankAppId(games[i].appId, text));
        if (best)
            ranked.push_back({ i, *best });
    }
    const auto limit = (std::min)(ranked.size(), std::size_t{ 100 });
    std::partial_sort(ranked.begin(), ranked.begin() + static_cast<std::ptrdiff_t>(limit), ranked.end(),
        [&](const Ranked& left, const Ranked& right) {
            if (left.match.tier != right.match.tier)
                return left.match.tier < right.match.tier;
            if (left.match.offset != right.match.offset)
                return left.match.offset < right.match.offset;
            const int order = CompareStringOrdinal(games[left.index].name.c_str(), -1,
                games[right.index].name.c_str(), -1, TRUE);
            if (order != CSTR_EQUAL)
                return order == CSTR_LESS_THAN;
            return games[left.index].appId < games[right.index].appId;
        });
    for (std::size_t i = 0; i < limit && !stop.stop_requested(); ++i)
    {
        const auto& match = ranked[i].match;
        const unsigned rank = static_cast<unsigned>(match.tier) * 1024u + static_cast<unsigned>(match.offset);
        emit(ranked[i].index, rank);
    }
}

const PluginDescriptor plugin{ pluginApiVersion, L"steam",
    { L"Steam games", L"Steam 游戏", L"Steam 遊戲", L"Steam ゲーム", L"Steam 게임" },
    L"1.0", L"ShiroLauncher", L"2026-12-27", L"", 0, Query, Invoke };
}

extern "C" __declspec(dllexport) const PluginDescriptor* WINAPI ShiroGetPluginV1() { return &plugin; }
