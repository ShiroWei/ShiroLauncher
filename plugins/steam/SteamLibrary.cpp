#include "SteamLibrary.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string_view>
#include <vector>

namespace
{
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

class VdfScanner
{
public:
    enum class Kind { End, String, Open, Close };

    explicit VdfScanner(std::wstring_view text) : text_(text) {}

    bool Next(Kind& kind, std::wstring& value)
    {
        Skip();
        if (position_ >= text_.size())
        {
            kind = Kind::End;
            return false;
        }
        const wchar_t c = text_[position_];
        if (c == L'{' || c == L'}')
        {
            ++position_;
            kind = c == L'{' ? Kind::Open : Kind::Close;
            return true;
        }
        if (c == L'"')
        {
            ReadQuoted(value);
            kind = Kind::String;
            return true;
        }
        const size_t start = position_;
        while (position_ < text_.size() && !iswspace(text_[position_]) &&
            text_[position_] != L'{' && text_[position_] != L'}' && text_[position_] != L'"')
            ++position_;
        if (start == position_)
        {
            kind = Kind::End;
            return false;
        }
        value.assign(text_.substr(start, position_ - start));
        kind = Kind::String;
        return true;
    }

private:
    void Skip()
    {
        while (position_ < text_.size())
        {
            if (iswspace(text_[position_]))
            {
                ++position_;
                continue;
            }
            if (text_[position_] == L'/' && position_ + 1 < text_.size() && text_[position_ + 1] == L'/')
            {
                position_ += 2;
                while (position_ < text_.size() && text_[position_] != L'\n')
                    ++position_;
                continue;
            }
            break;
        }
    }

    void ReadQuoted(std::wstring& value)
    {
        value.clear();
        ++position_;
        while (position_ < text_.size())
        {
            const wchar_t c = text_[position_++];
            if (c == L'"')
                break;
            if (c != L'\\' || position_ >= text_.size())
            {
                value += c;
                continue;
            }
            const wchar_t escaped = text_[position_++];
            if (escaped == L'n')
                value += L'\n';
            else if (escaped == L't')
                value += L'\t';
            else
                value += escaped;
        }
    }

    std::wstring_view text_;
    size_t position_ = 0;
};

bool IsDigits(std::wstring_view value)
{
    return !value.empty() && std::ranges::all_of(value, [](wchar_t c) { return c >= L'0' && c <= L'9'; });
}

bool LooksLikePath(std::wstring_view value)
{
    return value.find(L':') != std::wstring_view::npos ||
        value.find(L'\\') != std::wstring_view::npos ||
        value.find(L'/') != std::wstring_view::npos;
}

void CollectLibraryPaths(std::wstring_view text, std::vector<std::wstring>& paths)
{
    VdfScanner scanner(text);
    VdfScanner::Kind kind{};
    std::wstring token;
    std::wstring key;
    bool haveKey = false;
    int depth = 0;
    while (scanner.Next(kind, token))
    {
        if (kind == VdfScanner::Kind::Open)
        {
            ++depth;
            haveKey = false;
            continue;
        }
        if (kind == VdfScanner::Kind::Close)
        {
            if (depth > 0)
                --depth;
            haveKey = false;
            continue;
        }
        if (!haveKey)
        {
            key = token;
            haveKey = true;
            continue;
        }
        if (key == L"path")
            paths.push_back(token);
        else if (depth == 1 && IsDigits(key) && LooksLikePath(token))
            paths.push_back(token);
        haveKey = false;
    }
}

void ParseManifest(std::wstring_view text, std::wstring& appId, std::wstring& name)
{
    VdfScanner scanner(text);
    VdfScanner::Kind kind{};
    std::wstring token;
    std::wstring key;
    bool haveKey = false;
    int depth = 0;
    while (scanner.Next(kind, token))
    {
        if (kind == VdfScanner::Kind::Open)
        {
            ++depth;
            haveKey = false;
            continue;
        }
        if (kind == VdfScanner::Kind::Close)
        {
            if (depth > 0)
                --depth;
            haveKey = false;
            continue;
        }
        if (!haveKey)
        {
            key = token;
            haveKey = true;
            continue;
        }
        if (depth == 1 && key == L"appid" && appId.empty() && IsDigits(token))
            appId = token;
        else if (depth == 1 && key == L"name" && name.empty())
            name = token;
        haveKey = false;
    }
}

std::wstring NormalizePathKey(const std::filesystem::path& path)
{
    auto key = path.lexically_normal().native();
    for (wchar_t& c : key)
        c = static_cast<wchar_t>(towlower(c));
    return key;
}

std::vector<SteamGame> LoadSteamGames()
{
    std::filesystem::path root(ReadRegistryString(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"));
    if (root.empty())
        root = ReadRegistryString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");
    if (root.empty())
        root = ReadRegistryString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath");
    if (root.empty())
    {
        wchar_t programFiles[32768]{};
        const auto size = GetEnvironmentVariableW(L"ProgramFiles(x86)", programFiles,
            static_cast<DWORD>(std::size(programFiles)));
        if (size && size < static_cast<DWORD>(std::size(programFiles)))
            root = std::filesystem::path(programFiles) / L"Steam";
    }
    if (root.empty())
        return {};

    std::vector<std::filesystem::path> libraries{ root };
    const auto libraryFile = root / L"steamapps" / L"libraryfolders.vdf";
    std::vector<std::wstring> extra;
    CollectLibraryPaths(ReadTextFile(libraryFile), extra);
    for (const auto& path : extra)
        if (!path.empty())
            libraries.emplace_back(path);

    std::vector<std::wstring> seenPaths;
    std::vector<SteamGame> games;
    std::vector<std::wstring> seenGames;
    for (const auto& library : libraries)
    {
        const auto key = NormalizePathKey(library);
        if (std::ranges::find(seenPaths, key) != seenPaths.end())
            continue;
        seenPaths.push_back(key);

        std::error_code error;
        std::filesystem::directory_iterator entry(library / L"steamapps", error);
        const std::filesystem::directory_iterator end;
        while (!error && entry != end)
        {
            const auto& path = entry->path();
            const auto filename = path.filename().native();
            if (entry->is_regular_file(error) && path.extension().native() == L".acf" &&
                filename.starts_with(L"appmanifest_"))
            {
                std::wstring appId;
                std::wstring name;
                ParseManifest(ReadTextFile(path), appId, name);
                if (!appId.empty() && !name.empty() && appId != L"228980" &&
                    std::ranges::find(seenGames, appId) == seenGames.end())
                {
                    seenGames.push_back(appId);
                    games.push_back({ std::move(appId), std::move(name) });
                }
            }
            entry.increment(error);
        }
    }
    std::ranges::sort(games, [](const SteamGame& left, const SteamGame& right) {
        const int order = CompareStringOrdinal(left.name.c_str(), -1, right.name.c_str(), -1, TRUE);
        return order == CSTR_LESS_THAN ||
            (order == CSTR_EQUAL && left.appId < right.appId);
    });
    return games;
}
}

std::vector<SteamGame> InstalledSteamGames()
{
    static std::mutex mutex;
    static std::vector<SteamGame> games;
    static ULONGLONG loadedAt = 0;
    const ULONGLONG now = GetTickCount64();
    const std::lock_guard lock(mutex);
    if (!loadedAt || now - loadedAt >= 60000 || now < loadedAt)
    {
        games = LoadSteamGames();
        loadedAt = now;
    }
    return games;
}
