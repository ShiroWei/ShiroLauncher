#include "PluginApi.h"
#include "WeGameLibrary.h"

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
    return std::wstring_view(L" \t\u3000_-.([':{/\\：").find(c) != std::wstring_view::npos;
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

std::optional<Match> RankId(std::wstring_view id, std::wstring_view query)
{
    if (!IsDigits(query) || id.empty())
        return std::nullopt;
    if (id == query)
        return Match{ 0, 0 };
    if (query.size() >= 3 && id.starts_with(query))
        return Match{ 4, 0 };
    if (query.size() >= 4)
    {
        const auto position = id.find(query);
        if (position != std::wstring_view::npos)
            return Match{ 5, position };
    }
    return std::nullopt;
}

BOOL WINAPI Invoke(const wchar_t* value, HWND)
{
    if (!value || !*value)
        return FALSE;
    if (IsDigits(value))
    {
        const std::wstring url = L"wegame://action=StartFor&game_id=" + std::wstring(value);
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr,
            SW_SHOWNORMAL)) > 32;
    }
    const DWORD attributes = GetFileAttributesW(value);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
        return FALSE;
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", value, nullptr, nullptr,
        SW_SHOWNORMAL)) > 32;
}

void WINAPI Query(const PluginQuery* query)
{
    const PluginStop stop{ *query };
    std::wstring_view text = Trim(query->text);
    bool listAll = false;
    constexpr std::wstring_view wegameWord = L"wegame";
    if (text.size() >= wegameWord.size() && Equals(text.substr(0, wegameWord.size()), wegameWord))
    {
        if (text.size() == wegameWord.size())
        {
            listAll = true;
            text = {};
        }
        else if (IsBoundary(text[wegameWord.size()]))
        {
            text = Trim(text.substr(wegameWord.size() + 1));
            if (text.empty())
                listAll = true;
        }
    }

    const auto games = InstalledWeGameGames();
    if (games.empty())
        return;
    auto emit = [query, &games](std::size_t index, unsigned rank) {
        const auto& game = games[index];
        const std::wstring subtitle = game.gameId.empty() ? L"WeGame" : L"WeGame · " + game.gameId;
        const std::wstring& value = game.gameId.empty() ? game.executable : game.gameId;
        const PluginItem item{ game.name.c_str(), subtitle.c_str(), value.c_str(), PluginAction::Invoke,
            nullptr, nullptr, nullptr, rank, L"W", RGB(49, 45, 38) };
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

    std::wstring romanQuery;
    for (const wchar_t c : text)
    {
        if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9'))
            romanQuery += c;
        else if (std::wstring_view(L" \t\u3000'-").find(c) == std::wstring_view::npos)
        {
            romanQuery.clear();
            break;
        }
    }

    struct Ranked
    {
        std::size_t index;
        Match match;
    };
    std::vector<Ranked> ranked;
    for (std::size_t i = 0; i < games.size(); ++i)
    {
        const auto& game = games[i];
        std::optional<Match> best;
        const auto consider = [&](std::optional<Match> candidate) {
            if (!candidate)
                return;
            if (!best || candidate->tier < best->tier ||
                (candidate->tier == best->tier && candidate->offset < best->offset))
                best = candidate;
        };
        consider(RankName(game.name, text));
        consider(RankId(game.gameId, text));
        for (const auto& alias : game.aliases)
        {
            if (auto match = RankName(alias, text))
                consider(Match{ 4 + match->tier, match->offset });
        }
        if (!romanQuery.empty() && !game.pinyin.empty())
        {
            if (auto match = RankName(game.pinyin, romanQuery))
                consider(Match{ 8 + match->tier, match->offset });
            if (auto match = RankName(game.pinyinInitials, romanQuery))
                consider(Match{ 12 + match->tier, match->offset });
        }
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
            return games[left.index].gameId < games[right.index].gameId;
        });
    for (std::size_t i = 0; i < limit && !stop.stop_requested(); ++i)
    {
        const auto& match = ranked[i].match;
        const unsigned rank = static_cast<unsigned>(match.tier) * 1024u + static_cast<unsigned>(match.offset);
        emit(ranked[i].index, rank);
    }
}

const PluginDescriptor plugin{ pluginApiVersion, L"wegame",
    { L"WeGame games", L"WeGame 游戏", L"WeGame 遊戲", L"WeGame ゲーム", L"WeGame 게임" },
    L"1.0", L"ShiroLauncher", L"2026-12-27", L"", 0, Query, Invoke };
}

extern "C" __declspec(dllexport) const PluginDescriptor* WINAPI ShiroGetPluginV1() { return &plugin; }
