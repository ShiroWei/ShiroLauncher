#include "WeGameLibrary.h"
#include "Pinyin.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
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

std::wstring_view Trim(std::wstring_view text)
{
    constexpr std::wstring_view spaces = L" \t\r\n\u3000";
    const auto first = text.find_first_not_of(spaces);
    return first == text.npos ? std::wstring_view{} :
        text.substr(first, text.find_last_not_of(spaces) - first + 1);
}

std::wstring ReadRegistryString(HKEY root, const wchar_t* subkey, const wchar_t* value)
{
    DWORD type = 0;
    DWORD size = 0;
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, &type, nullptr, &size) != ERROR_SUCCESS ||
        size < sizeof(wchar_t))
        return {};
    std::wstring text(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, &type,
            text.data(), &size) != ERROR_SUCCESS)
        return {};
    text.resize(std::char_traits<wchar_t>::length(text.c_str()));
    return text;
}

std::wstring ReadTextFile(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return {};
    const std::string bytes((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    if (bytes.empty())
        return {};

    const auto* data = reinterpret_cast<const unsigned char*>(bytes.data());
    if (bytes.size() >= 2 && data[0] == 0xFF && data[1] == 0xFE)
    {
        std::wstring text((bytes.size() - 2) / sizeof(wchar_t), L'\0');
        if (!text.empty())
            memcpy(text.data(), bytes.data() + 2, text.size() * sizeof(wchar_t));
        return text;
    }
    size_t offset = 0;
    if (bytes.size() >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
        offset = 3;
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data() + offset,
        static_cast<int>(bytes.size() - offset), nullptr, 0);
    if (length > 0)
    {
        std::wstring text(static_cast<size_t>(length), L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data() + offset,
            static_cast<int>(bytes.size() - offset), text.data(), length);
        return text;
    }
    const int fallback = MultiByteToWideChar(CP_ACP, 0, bytes.data() + offset,
        static_cast<int>(bytes.size() - offset), nullptr, 0);
    if (fallback <= 0)
        return {};
    std::wstring text(static_cast<size_t>(fallback), L'\0');
    MultiByteToWideChar(CP_ACP, 0, bytes.data() + offset, static_cast<int>(bytes.size() - offset),
        text.data(), fallback);
    return text;
}

std::wstring ExpandPath(std::wstring_view value)
{
    if (value.empty())
        return {};
    wchar_t buffer[32768]{};
    const DWORD size = ExpandEnvironmentStringsW(std::wstring(value).c_str(), buffer,
        static_cast<DWORD>(std::size(buffer)));
    return size && size <= std::size(buffer) ? std::wstring(buffer) : std::wstring(value);
}

std::wstring Environment(const wchar_t* name)
{
    const DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
    if (!size)
        return {};
    std::wstring value(size, L'\0');
    const DWORD length = GetEnvironmentVariableW(name, value.data(), size);
    if (!length || length >= size)
        return {};
    value.resize(length);
    return value;
}

std::wstring NormalizeKey(const std::filesystem::path& path)
{
    auto key = path.lexically_normal().native();
    for (wchar_t& c : key)
        c = static_cast<wchar_t>(towlower(c));
    return key;
}

struct ParsedFolder
{
    std::wstring name;
    std::wstring id;
};

ParsedFolder ParseFolderName(std::wstring_view folder)
{
    const auto trimmed = Trim(folder);
    if (trimmed.size() < 3 || (trimmed.back() != L')' && trimmed.back() != L'）'))
        return { std::wstring(trimmed), {} };
    const wchar_t open = trimmed.back() == L')' ? L'(' : L'（';
    const auto position = trimmed.rfind(open);
    if (position == std::wstring_view::npos || position + 2 >= trimmed.size())
        return { std::wstring(trimmed), {} };
    const auto id = trimmed.substr(position + 1, trimmed.size() - position - 2);
    if (!IsDigits(id))
        return { std::wstring(trimmed), {} };
    auto name = Trim(trimmed.substr(0, position));
    return { std::wstring(name), std::wstring(id) };
}

std::wstring ReadGameId(const std::filesystem::path& gameFolder)
{
    const auto text = ReadTextFile(gameFolder / L"rail_files" / L"rail_game_identify.json");
    if (text.empty())
        return {};
    auto position = text.find(L"\"game_id\"");
    if (position == std::wstring::npos)
        return {};
    position = text.find(L':', position);
    if (position == std::wstring::npos)
        return {};
    ++position;
    while (position < text.size() && iswspace(text[position]))
        ++position;
    if (position < text.size() && text[position] == L'"')
        ++position;
    const auto start = position;
    while (position < text.size() && text[position] >= L'0' && text[position] <= L'9')
        ++position;
    const auto id = text.substr(start, position - start);
    return IsDigits(id) ? id : std::wstring{};
}

bool KnownGame(std::wstring_view id, std::wstring& name, std::vector<std::wstring>& aliases)
{
    if (id == L"2002304")
    {
        name = L"洛克王国：世界";
        aliases = { L"洛克王国", L"洛克王国世界", L"Roco Kingdom", L"RocoKingdom", L"Roco" };
        return true;
    }
    if (id == L"2001918")
    {
        name = L"三角洲行动";
        aliases = { L"DeltaForce", L"Delta Force", L"三角洲" };
        return true;
    }
    if (id == L"2001715")
    {
        name = L"无畏契约";
        aliases = { L"Valorant", L"瓦罗兰特" };
        return true;
    }
    return false;
}

bool IsBadExecutable(std::wstring_view name)
{
    std::wstring lower(name);
    for (wchar_t& c : lower)
        c = static_cast<wchar_t>(towlower(c));
    for (const std::wstring_view bad : { L"uninstall", L"unins", L"卸载", L"解除安裝", L"crash", L"bugreport",
             L"helper", L"update", L"updater", L"setup", L"install", L"redist", L"dxsetup", L"vcredist",
             L"dbghelp", L"tenio", L"tpf", L"wegame" })
        if (lower.find(bad) != std::wstring::npos)
            return true;
    return false;
}

std::wstring FindDirectExecutable(const std::filesystem::path& folder, std::wstring_view displayName)
{
    std::vector<std::filesystem::path> candidates;
    const auto addFrom = [&](const std::filesystem::path& directory) {
        std::error_code error;
        for (std::filesystem::directory_iterator entry(directory, error), end; !error && entry != end;
             entry.increment(error))
        {
            if (!entry->is_regular_file(error) || entry->path().extension() != L".exe" ||
                IsBadExecutable(entry->path().filename().native()))
                continue;
            candidates.push_back(entry->path());
        }
    };
    addFrom(folder);
    if (candidates.empty())
    {
        std::error_code error;
        for (std::filesystem::directory_iterator entry(folder, error), end; !error && entry != end;
             entry.increment(error))
        {
            if (entry->is_directory(error))
                addFrom(entry->path());
        }
    }
    if (candidates.empty())
        return {};
    std::wstring wanted(displayName);
    for (wchar_t& c : wanted)
        c = static_cast<wchar_t>(towlower(c));
    for (const auto& candidate : candidates)
    {
        auto stem = candidate.stem().native();
        for (wchar_t& c : stem)
            c = static_cast<wchar_t>(towlower(c));
        if (!wanted.empty() && (stem == wanted || stem.find(wanted) != std::wstring::npos ||
                wanted.find(stem) != std::wstring::npos))
            return candidate.native();
    }
    return candidates.size() == 1 ? candidates.front().native() : std::wstring{};
}

void AddGame(std::vector<WeGameGame>& games, std::vector<std::wstring>& seenIds,
    std::vector<std::wstring>& seenExecutables, std::wstring id, std::wstring folderName,
    std::wstring executable)
{
    if (id.empty() && executable.empty())
        return;
    if (!id.empty() && std::ranges::find(seenIds, id) != seenIds.end())
        return;
    if (id.empty() && !executable.empty())
    {
        const auto key = NormalizeKey(executable);
        if (std::ranges::find(seenExecutables, key) != seenExecutables.end())
            return;
        seenExecutables.push_back(key);
    }

    std::wstring display;
    std::vector<std::wstring> aliases;
    if (KnownGame(id, display, aliases))
    {
        if (!folderName.empty() && !Equals(folderName, display) &&
            std::ranges::find(aliases, folderName) == aliases.end())
            aliases.push_back(folderName);
    }
    else
        display = folderName;
    if (display.empty())
        display = id.empty() ? executable : id;

    games.push_back({ std::move(id), std::move(display), std::move(executable), {}, {}, std::move(aliases) });
    if (!games.back().gameId.empty())
        seenIds.push_back(games.back().gameId);
}

void AddLibrary(std::vector<WeGameGame>& games, std::vector<std::wstring>& seenRoots,
    std::vector<std::wstring>& seenIds, std::vector<std::wstring>& seenExecutables,
    const std::filesystem::path& root)
{
    std::error_code error;
    if (!std::filesystem::is_directory(root, error))
        return;
    const auto key = NormalizeKey(root);
    if (std::ranges::find(seenRoots, key) != seenRoots.end())
        return;
    seenRoots.push_back(key);

    std::vector<std::filesystem::path> railApps;
    for (std::filesystem::directory_iterator entry(root / L"rail_apps", error), end; !error && entry != end;
         entry.increment(error))
        if (entry->is_directory(error))
            railApps.push_back(entry->path());
    for (const auto& folder : railApps)
    {
        const auto parsed = ParseFolderName(folder.filename().native());
        auto id = ReadGameId(folder);
        if (id.empty())
            id = parsed.id;
        if (id.empty())
            continue;
        AddGame(games, seenIds, seenExecutables, id, parsed.name, {});
    }

    std::error_code directError;
    for (std::filesystem::directory_iterator entry(root, directError), end; !directError && entry != end;
         entry.increment(directError))
    {
        if (!entry->is_directory(directError))
            continue;
        const auto folder = entry->path().filename().native();
        if (Equals(folder, L"rail_apps") || Equals(folder, L"rail_user_data") ||
            Equals(folder, L"common_apps") || Equals(folder, L"downloading"))
            continue;
        const auto parsed = ParseFolderName(folder);
        auto id = ReadGameId(entry->path());
        if (id.empty())
            id = parsed.id;
        if (!id.empty())
        {
            AddGame(games, seenIds, seenExecutables, id, parsed.name, {});
            continue;
        }
        const auto executable = FindDirectExecutable(entry->path(), parsed.name);
        if (!executable.empty())
            AddGame(games, seenIds, seenExecutables, {}, parsed.name, executable);
    }
}

std::wstring LauncherPath()
{
    const auto appData = Environment(L"APPDATA");
    if (appData.empty())
        return {};
    const auto text = ReadTextFile(std::filesystem::path(appData) / L"Tencent" / L"WeGameLauncher" /
        L"launcher.ini");
    std::wstring_view view = text;
    while (!view.empty())
    {
        const auto end = view.find(L'\n');
        auto line = Trim(view.substr(0, end));
        constexpr std::wstring_view key = L"WeGamePath=";
        if (line.size() > key.size() && Equals(line.substr(0, key.size()), key))
            return std::wstring(Trim(line.substr(key.size())));
        if (end == std::wstring_view::npos)
            break;
        view.remove_prefix(end + 1);
    }
    return {};
}

std::vector<std::filesystem::path> WeGameRoots()
{
    std::vector<std::filesystem::path> roots;
    std::vector<std::wstring> seen;
    const auto add = [&](const std::filesystem::path& root) {
        std::error_code error;
        if (root.empty() || !std::filesystem::is_directory(root, error))
            return;
        const auto key = NormalizeKey(root);
        if (std::ranges::find(seen, key) != seen.end())
            return;
        seen.push_back(key);
        roots.push_back(root);
    };

    std::vector<std::wstring> clients;
    for (const auto& [root, key] : {
             std::pair{ HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Tencent\\WeGame" },
             std::pair{ HKEY_LOCAL_MACHINE, L"SOFTWARE\\Tencent\\WeGame" },
             std::pair{ HKEY_CURRENT_USER, L"Software\\Tencent\\WeGame" } })
    {
        auto value = ReadRegistryString(root, key, L"InstallPath");
        if (value.empty())
            value = ReadRegistryString(root, key, L"WeGamePath");
        if (!value.empty())
            clients.push_back(value);
    }
    if (auto launcher = LauncherPath(); !launcher.empty())
        clients.push_back(std::move(launcher));
    for (auto& client : clients)
    {
        std::filesystem::path path(ExpandPath(client));
        if (path.extension() == L".exe" || path.filename() == L"wegame.exe")
            path = path.parent_path();
        if (path.filename() == L"WeGameApps")
            add(path);
        else
            add(path / L"WeGameApps");
    }

    const DWORD drives = GetLogicalDrives();
    for (wchar_t letter = L'C'; letter <= L'Z'; ++letter)
    {
        if (!(drives & (1u << (letter - L'A'))))
            continue;
        const wchar_t rootName[] = { letter, L':', L'\\', L'\0' };
        const UINT type = GetDriveTypeW(rootName);
        if (type == DRIVE_UNKNOWN || type == DRIVE_NO_ROOT_DIR || type == DRIVE_CDROM)
            continue;
        add(std::filesystem::path(rootName) / L"WeGameApps");
    }
    return roots;
}

std::vector<WeGameGame> LoadWeGameGames()
{
    std::vector<WeGameGame> games;
    std::vector<std::wstring> seenRoots;
    std::vector<std::wstring> seenIds;
    std::vector<std::wstring> seenExecutables;
    for (const auto& root : WeGameRoots())
        AddLibrary(games, seenRoots, seenIds, seenExecutables, root);

    std::ranges::sort(games, [](const WeGameGame& left, const WeGameGame& right) {
        const int order = CompareStringOrdinal(left.name.c_str(), -1, right.name.c_str(), -1, TRUE);
        if (order != CSTR_EQUAL)
            return order == CSTR_LESS_THAN;
        return left.gameId < right.gameId;
    });
    const PinyinIndex pinyin;
    for (auto& game : games)
        pinyin.AddAliases(game.name, game.pinyin, game.pinyinInitials);
    return games;
}
}

std::vector<WeGameGame> InstalledWeGameGames()
{
    static std::mutex mutex;
    static std::vector<WeGameGame> games;
    static ULONGLONG loadedAt = 0;
    const ULONGLONG now = GetTickCount64();
    const std::lock_guard lock(mutex);
    if (!loadedAt || now - loadedAt >= 60000 || now < loadedAt)
    {
        games = LoadWeGameGames();
        loadedAt = now;
    }
    return games;
}
