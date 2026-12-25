#include "WindowsApps.h"

#include <windows.h>
#include <icu.h>
#include <shlobj.h>
#include <appmodel.h>
#include <initguid.h>
#include <propkey.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <bit>
#include <memory>
#include <optional>
#include <span>

namespace
{
bool IsRomanLetterOrDigit(wchar_t c)
{
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
        (c >= L'0' && c <= L'9');
}

class PinyinIndex
{
public:
    PinyinIndex()
    {
        if (!library_)
            return;

        const auto open = Function<decltype(&utrans_openU)>("utrans_openU");
        close_ = Function<decltype(&utrans_close)>("utrans_close");
        convert_ = Function<decltype(&utrans_transUChars)>("utrans_transUChars");
        if (!open || !close_ || !convert_)
            return;

        constexpr std::u16string_view id = u"Shiro-Pinyin";
        // ICU on Windows can read 音乐 as yin le, which breaks common music app searches.
        constexpr std::u16string_view rules = u"音乐 > ' yin yue '; :: Han-Latin; :: Latin-ASCII;";
        const std::basic_string<UChar> name(id.begin(), id.end());
        const std::basic_string<UChar> conversion(rules.begin(), rules.end());
        UErrorCode status = U_ZERO_ERROR;
        transliterator_ = open(name.c_str(), -1, UTRANS_FORWARD, conversion.c_str(), -1, nullptr, &status);
        if (U_FAILURE(status) && transliterator_)
        {
            close_(transliterator_);
            transliterator_ = nullptr;
        }
    }

    PinyinIndex(const PinyinIndex&) = delete;
    PinyinIndex& operator=(const PinyinIndex&) = delete;
    ~PinyinIndex()
    {
        if (transliterator_)
            close_(transliterator_);
    }

    void AddAliases(WindowsApp& app) const
    {
        if (!transliterator_ || !std::ranges::any_of(app.name, [](wchar_t c) {
                return c == 0x3007 || (c >= 0x3400 && c <= 0x9FFF) ||
                    (c >= 0xD840 && c <= 0xD8FF) || (c >= 0xF900 && c <= 0xFAFF);
            }))
            return;

        // A shortcut filename is at most 255 UTF-16 units. Leave room for each syllable.
        std::array<UChar, 4096> buffer;
        if (app.name.size() >= buffer.size())
            return;
        std::ranges::copy(app.name, buffer.begin());
        int length = static_cast<int>(app.name.size());
        int limit = length;
        UErrorCode status = U_ZERO_ERROR;
        convert_(transliterator_, buffer.data(), &length, static_cast<int>(buffer.size()), 0, &limit, &status);
        if (U_FAILURE(status))
            return;

        bool startsToken = true;
        for (const UChar unit : std::span(buffer).first(static_cast<std::size_t>(length)))
        {
            const auto c = static_cast<wchar_t>(unit);
            if (!IsRomanLetterOrDigit(c))
            {
                startsToken = true;
                continue;
            }
            app.pinyin += c;
            if (startsToken)
                app.pinyinInitials += c;
            startsToken = false;
        }
    }

private:
    template<class T>
    T Function(const char* name) const
    {
        return std::bit_cast<T>(GetProcAddress(library_.get(), name));
    }

    // Older Windows builds may have no ICU. Ordinary name matching still works there.
    std::unique_ptr<std::remove_pointer_t<HMODULE>, decltype(&FreeLibrary)>
        library_{ LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), FreeLibrary };
    decltype(&utrans_close) close_{};
    decltype(&utrans_transUChars) convert_{};
    UTransliterator* transliterator_{};
};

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

static void AddPackagedApps(std::vector<WindowsApp>& apps, PluginStop stop)
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IShellItem> folder;
    ComPtr<IEnumShellItems> entries;
    if (FAILED(SHCreateItemInKnownFolder(FOLDERID_AppsFolder, 0, nullptr, IID_PPV_ARGS(&folder))) ||
        FAILED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&entries))))
        return;

    ComPtr<IShellItem> item;
    while (!stop.stop_requested() && entries->Next(1, item.ReleaseAndGetAddressOf(), nullptr) == S_OK)
    {
        PWSTR rawId = nullptr;
        ComPtr<IShellItem2> properties;
        if (FAILED(item.As(&properties)) ||
            FAILED(properties->GetString(PKEY_AppUserModel_ID, &rawId)))
            continue;
        const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> id(rawId, CoTaskMemFree);
        if (!id)
            continue;
        wchar_t family[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1]{};
        wchar_t application[APPLICATION_USER_MODEL_ID_MAX_LENGTH + 1]{};
        UINT32 familySize = static_cast<UINT32>(std::size(family));
        UINT32 applicationSize = static_cast<UINT32>(std::size(application));
        if (ParseApplicationUserModelId(id.get(), &familySize, family, &applicationSize, application) != ERROR_SUCCESS)
            continue;
        UINT32 packages = 0;
        UINT32 bufferSize = 0;
        if (GetPackagesByPackageFamily(family, &packages, nullptr, &bufferSize, nullptr) != ERROR_INSUFFICIENT_BUFFER ||
            !packages)
            continue;

        PWSTR rawName = nullptr;
        const auto status = item->GetDisplayName(SIGDN_NORMALDISPLAY, &rawName);
        const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> name(rawName, CoTaskMemFree);
        if (SUCCEEDED(status) && name && *name)
            apps.push_back({ name.get(), {}, {}, {}, id.get() });
    }
}

static bool IsUninstallShortcut(std::wstring_view name)
{
    for (const std::wstring_view prefix : { L"卸载", L"解除安裝", L"移除安裝", L"アンインストール", L"제거 " })
        if (name.starts_with(prefix))
            return true;
    constexpr std::wstring_view uninstall = L"Uninstall";
    return name.size() >= uninstall.size() && Equals(name.substr(0, uninstall.size()), uninstall) &&
        (name.size() == uninstall.size() || name[uninstall.size()] == L' ' || name[uninstall.size()] == L'-');
}

static void AddDesktopShortcuts(std::vector<WindowsApp>& apps, const KNOWNFOLDERID& folder, PluginStop stop)
{
    const auto root = ProgramsFolder(folder);
    if (root.empty())
        return;
    Microsoft::WRL::ComPtr<IShellLinkW> link;
    Microsoft::WRL::ComPtr<IPersistFile> storage;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) ||
        FAILED(link.As(&storage)))
        return;
    std::error_code error;
    for (auto it = std::filesystem::directory_iterator(root, error);
         it != std::filesystem::directory_iterator{} && !stop.stop_requested(); it.increment(error))
    {
        const auto& path = it->path();
        if (!Equals(path.extension().native(), L".lnk") || IsUninstallShortcut(path.stem().native()) ||
            FAILED(storage->Load(path.c_str(), STGM_READ)))
            continue;
        wchar_t target[32768]{};
        if (link->GetPath(target, static_cast<int>(std::size(target)), nullptr, 0) != S_OK ||
            !Equals(std::filesystem::path(target).extension().native(), L".exe"))
            continue;
        const auto name = path.stem().native();
        if (std::ranges::none_of(apps, [&](const WindowsApp& app) { return Equals(app.name, name); }))
            apps.push_back({ name, path });
    }
}

std::vector<WindowsApp> IndexWindowsApps(PluginStop stop, bool packaged)
{
    std::vector<WindowsApp> apps;
    if (packaged)
        AddPackagedApps(apps, stop);
    else
    {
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
                const auto& path = entry.path();
                if (Equals(path.extension().native(), L".lnk") && !IsUninstallShortcut(path.stem().native()) &&
                    entry.is_regular_file(error))
                    apps.push_back({ path.stem().native(), path });
                iterator.increment(error);
            }
        }
        for (const auto* id : std::array{ &FOLDERID_Desktop, &FOLDERID_PublicDesktop })
            if (!stop.stop_requested())
                AddDesktopShortcuts(apps, *id, stop);
    }

    std::ranges::sort(apps, [](const WindowsApp& left, const WindowsApp& right) {
        const int order = CompareStringOrdinal(left.name.c_str(), -1, right.name.c_str(), -1, TRUE);
        if (order != CSTR_EQUAL)
            return order == CSTR_LESS_THAN;
        return left.appId == right.appId ? left.shortcut.native() < right.shortcut.native() : left.appId < right.appId;
    });
    apps.erase(std::unique(apps.begin(), apps.end(), [](const WindowsApp& left, const WindowsApp& right) {
        return left.appId.empty() && right.appId.empty() ? Equals(left.shortcut.native(), right.shortcut.native()) :
            Equals(left.appId, right.appId);
    }), apps.end());
    if (!stop.stop_requested())
    {
        const PinyinIndex pinyin;
        for (auto& app : apps)
        {
            if (stop.stop_requested())
                break;
            pinyin.AddAliases(app);
        }
    }
    return apps;
}

std::vector<WindowsAppMatch> SearchWindowsApps(const std::vector<WindowsApp>& apps, std::wstring_view query)
{
    const auto start = query.find_first_not_of(L" \t\u3000");
    query = start == std::wstring_view::npos ? std::wstring_view{} :
        query.substr(start, query.find_last_not_of(L" \t\u3000") - start + 1);
    std::wstring romanQuery;
    for (const wchar_t c : query)
    {
        if (IsRomanLetterOrDigit(c))
            romanQuery += c;
        else if (std::wstring_view(L" \t\u3000'-").find(c) == std::wstring_view::npos)
        {
            romanQuery.clear();
            break;
        }
    }

    struct Result
    {
        Match match;
        std::size_t index;
    };
    std::vector<Result> ranked;
    for (std::size_t i = 0; i < apps.size(); ++i)
    {
        const auto& app = apps[i];
        const auto match = Rank(app.name, query);
        if (match && match->tier < 4)
            ranked.push_back({ *match, i });
        else
        {
            std::optional<Match> alias;
            if (!romanQuery.empty() && !app.pinyin.empty())
            {
                const auto full = Rank(app.pinyin, romanQuery);
                const auto initials = Rank(app.pinyinInitials, romanQuery);
                if (full && full->tier < 4)
                    alias = Match{ 4 + full->tier * 2, full->offset };
                if (initials && initials->tier < 4 &&
                    (!alias || 5 + initials->tier * 2 < alias->tier))
                    alias = Match{ 5 + initials->tier * 2, initials->offset };
            }
            if (alias)
                ranked.push_back({ *alias, i });
            else if (match)
                ranked.push_back({ { 12, match->offset }, i });
        }
    }

    const auto limit = (std::min)(ranked.size(), std::size_t{ 100 });
    std::partial_sort(ranked.begin(), ranked.begin() + limit, ranked.end(), [](const Result& left, const Result& right) {
        if (left.match.tier != right.match.tier)
            return left.match.tier < right.match.tier;
        if (left.match.offset != right.match.offset)
            return left.match.offset < right.match.offset;
        return left.index < right.index;
    });

    std::vector<WindowsAppMatch> results;
    results.reserve(limit);
    for (std::size_t i = 0; i < limit; ++i)
        results.push_back({ ranked[i].index, static_cast<unsigned>(ranked[i].match.tier) * 1024u +
            static_cast<unsigned>(ranked[i].match.offset) });
    return results;
}
