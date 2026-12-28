#include "PluginHost.h"
#include "PluginIdentifier.h"

#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <bit>

namespace
{
std::filesystem::path ExecutablePath()
{
    wchar_t path[32768]{};
    const auto size = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    return size && size < std::size(path) ? std::filesystem::path(path) : std::filesystem::path{};
}

HMODULE LoadPluginLibrary(const std::filesystem::path& path)
{
    DWORD previousMode = 0;
    if (!SetThreadErrorMode(GetThreadErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &previousMode))
        return nullptr;
    const auto library = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetThreadErrorMode(previousMode, nullptr);
    return library;
}

int ShellIcon(const wchar_t* source)
{
    if (!source || !*source)
        return -1;
    SHFILEINFOW info{};
    constexpr UINT flags = SHGFI_SYSICONINDEX | SHGFI_SMALLICON;
    if (!std::wstring_view(source).starts_with(L"shell:"))
        return SHGetFileInfoW(source, 0, &info, sizeof(info), flags) ? info.iIcon : -1;
    PIDLIST_ABSOLUTE pidl = nullptr;
    if (FAILED(SHParseDisplayName(source, nullptr, &pidl, 0, nullptr)))
        return -1;
    const auto list = SHGetFileInfoW(reinterpret_cast<LPCWSTR>(pidl), 0, &info, sizeof(info), flags | SHGFI_PIDL);
    ILFree(pidl);
    return list ? info.iIcon : -1;
}

struct QueryContext
{
    PluginResults& results;
    const PluginDescriptor* plugin;
    std::stop_token stop;
    bool showIcons;
};
}

PluginHost::PluginHost()
{
    const auto exe = ExecutablePath();
    if (exe.empty())
        return;
    std::error_code error;
    auto entry = std::filesystem::directory_iterator(exe.parent_path() / L"plugins", error);
    for (const auto end = std::filesystem::directory_iterator{}; entry != end; entry.increment(error))
    {
        if (!entry->is_regular_file(error) || entry->is_symlink(error) || entry->path().extension() != L".dll")
            continue;
        Module module{ decltype(Module::library)(LoadPluginLibrary(entry->path())), nullptr, nullptr, nullptr };
        if (!module.library)
            continue;
        const auto describe = std::bit_cast<GetPluginDescriptor>(GetProcAddress(module.library.get(), "ShiroGetPluginV1"));
        if (!describe)
            continue;
        const auto header = std::bit_cast<GetHeaderProvider>(GetProcAddress(module.library.get(), "ShiroGetHeaderProviderV1"));
        try
        {
            module.descriptor = describe();
            if (header)
            {
                const auto* provider = header();
                if (provider && provider->configure && provider->read && provider->shutdown)
                {
                    module.header = provider;
                    module.background = std::bit_cast<ConfigureHeaderBackground>(
                        GetProcAddress(module.library.get(), "ShiroConfigureHeaderBackgroundV1"));
                }
            }
        }
        catch (...) { continue; }
        const auto* info = module.descriptor;
        if (!info || info->apiVersion != pluginApiVersion || !info->id || !IsPluginIdentifier(info->id) ||
            !info->name[0] || !info->prefix || (!info->query && !module.header) || !info->version || !info->author || !info->date ||
            entry->path().stem().native() != info->id)
            continue;
        modules_.push_back(std::move(module));
    }
    std::ranges::sort(modules_, {}, [](const Module& module) { return std::wstring_view(module.descriptor->id); });
}

PluginHost::~PluginHost()
{
    for (const auto& module : modules_)
    {
        if (module.header)
        {
            try { module.header->shutdown(); }
            catch (...) {}
        }
    }
}

const PluginHost::Module* PluginHost::HeaderModule(const Settings& settings) const
{
    const auto found = std::ranges::find_if(modules_, [&](const Module& module) {
        return module.header && settings.headerProvider == module.descriptor->id &&
            settings.PluginEnabled(module.descriptor->id);
    });
    return found == modules_.end() ? nullptr : &*found;
}

bool PluginHost::HasHeaderProvider(const Settings& settings) const { return HeaderModule(settings) != nullptr; }

void PluginHost::ConfigureHeader(const Settings& settings, bool visible)
{
    const auto* module = HeaderModule(settings);
    if (module && !visible && !module->background)
        module = nullptr;
    if (configuredHeader_ != module)
        SuspendHeader();
    if (!module)
        return;
    configuredHeader_ = module;
    visibleHeader_ = visible ? module->header : nullptr;
    struct Options { const Settings& settings; std::wstring_view id; };
    const Options context{ settings, module->descriptor->id };
    const HeaderProviderOptions options{ static_cast<unsigned>(settings.language), &context,
        [](const void* raw, const wchar_t* key, BOOL fallback) -> BOOL {
            if (!key)
                return fallback;
            const auto& [values, id] = *static_cast<const Options*>(raw);
            return values.PluginOption(id, key, fallback != FALSE);
        } };
    try
    {
        if (module->background)
            module->background(&options, visible);
        else
            module->header->configure(&options);
    }
    catch (...) { SuspendHeader(); }
}

void PluginHost::SuspendHeader()
{
    const auto* module = configuredHeader_;
    configuredHeader_ = nullptr;
    visibleHeader_ = nullptr;
    if (!module)
        return;
    try
    {
        if (module->background)
            module->background(nullptr, FALSE);
        else
            module->header->configure(nullptr);
    }
    catch (...) {}
}

UINT PluginHost::ReadHeader(HeaderFrame& frame) const
{
    frame = {};
    if (!visibleHeader_)
        return 0;
    try
    {
        const auto delay = visibleHeader_->read(&frame);
        for (auto& row : frame.rows)
        {
            row.label[std::size(row.label) - 1] = L'\0';
            row.value[std::size(row.value) - 1] = L'\0';
            row.progress = std::clamp(row.progress, -1, 100);
        }
        return delay ? std::clamp(delay, 100u, 60000u) : 0;
    }
    catch (...) { frame = {}; return 0; }
}

std::vector<PluginInfo> PluginHost::List() const
{
    std::vector<PluginInfo> output;
    for (const auto& module : modules_)
    {
        const auto& info = *module.descriptor;
        PluginInfo item{ info.id, {}, info.version, info.author, info.date,
            info.credentialLabel ? info.credentialLabel : L"", info.prefix, module.header != nullptr, info.query != nullptr };
        for (std::size_t i = 0; i < item.names.size(); ++i)
            item.names[i] = info.name[i] ? info.name[i] : info.name[0];
        output.push_back(std::move(item));
    }
    return output;
}

const PluginDescriptor* PluginHost::Match(std::wstring_view& text, const Settings& settings, bool& ambiguous) const
{
    const PluginDescriptor* best = nullptr;
    std::size_t length = 0;
    for (const auto& module : modules_)
    {
        const auto* info = module.descriptor;
        const auto prefix = settings.PluginPrefix(info->id, info->prefix);
        if (!info->query || prefix.empty() || prefix.size() < length || prefix.size() > text.size() || !settings.PluginEnabled(info->id))
            continue;
        if (CompareStringOrdinal(prefix.data(), static_cast<int>(prefix.size()), text.data(),
                static_cast<int>(prefix.size()), TRUE) == CSTR_EQUAL)
        {
            ambiguous = prefix.size() == length;
            if (!ambiguous)
                best = info;
            length = prefix.size();
        }
    }
    text.remove_prefix(length);
    return ambiguous ? nullptr : best;
}

PluginResults PluginHost::Query(const PluginDescriptor* selected, bool explicitQuery, const std::wstring& text,
    const Settings& settings, std::stop_token stop) const
{
    PluginResults results;
    for (const auto& module : modules_)
    {
        const auto* plugin = module.descriptor;
        if (stop.stop_requested())
            break;
        if (!plugin->query || (explicitQuery ? plugin != selected : !settings.PluginPrefix(plugin->id, plugin->prefix).empty()) ||
            !settings.PluginEnabled(plugin->id))
            continue;
        QueryContext context{ results, plugin, stop, settings.showIcons };
        const bool keyAllowed = plugin->credentialLabel &&
            !(settings.useMyMemory && std::wstring_view(plugin->id) == L"translation");
        PluginQuery request{ text.c_str(), static_cast<unsigned>(settings.language), settings.showIcons,
            keyAllowed ? settings.PluginCredential(plugin->id).c_str() : L"", &context,
            [](void* raw) -> BOOL { return static_cast<QueryContext*>(raw)->stop.stop_requested(); },
            [](void* raw, const PluginItem* item) {
                auto& ctx = *static_cast<QueryContext*>(raw);
                if (!item || !item->title || !item->value || ctx.stop.stop_requested() || ctx.results.items.size() >= 300)
                    return;
                const auto icon = ctx.showIcons && item->icon ? CopyIcon(item->icon) : nullptr;
                ctx.results.items.push_back({ item->title, item->subtitle ? item->subtitle : L"", item->value,
                    item->copyText ? item->copyText : L"", item->action, ctx.plugin, ResultIcon(icon),
                    ctx.showIcons ? ShellIcon(item->shellIcon) : -1, item->rank,
                    item->iconText ? item->iconText : L"", item->iconColor });
            }, [](void* raw, const wchar_t* status) {
                if (status)
                    static_cast<QueryContext*>(raw)->results.status = status;
            } };
        try { plugin->query(&request); }
        catch (...) { /* A provider error leaves the other providers available. */ }
    }
    std::ranges::stable_sort(results.items, {}, &SearchResult::rank);
    if (results.items.size() > 100)
        results.items.resize(100);
    return results;
}

bool StartPluginWindow(const PluginDescriptor& plugin, const std::wstring& value)
{
    const auto exe = ExecutablePath();
    if (exe.empty() || !IsPluginIdentifier(value))
        return false;
    std::wstring command = L"\"" + exe.native() + L"\" ";
    command += pluginWindowArgument;
    command += std::wstring(plugin.id) + L":" + value;
    STARTUPINFOW startup{ sizeof(startup) };
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

int PluginHost::RunWindow(HINSTANCE instance, std::wstring_view command, const Settings& settings) const
{
    const auto colon = command.find(L':');
    if (colon == command.npos || !IsPluginIdentifier(command.substr(0, colon)) || !IsPluginIdentifier(command.substr(colon + 1)))
        return 1;
    const auto id = command.substr(0, colon);
    for (const auto& module : modules_)
    {
        const auto& plugin = *module.descriptor;
        if (id != plugin.id || !plugin.runWindow || !settings.PluginEnabled(id))
            continue;
        const auto palette = LauncherPalette(settings.theme);
        const PluginWindowStyle style{ palette.dark, palette.background, palette.input, palette.line,
            palette.text, palette.divider, palette.subtitle, palette.selection };
        try { return plugin.runWindow(std::wstring(command.substr(colon + 1)).c_str(), instance,
            static_cast<unsigned>(settings.language), &style); }
        catch (...) { return 1; }
    }
    return 1;
}
