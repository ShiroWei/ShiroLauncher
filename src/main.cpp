#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <imm.h>
#include <windowsx.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commoncontrols.h>
#include <wrl/client.h>

#include <exception>
#include <algorithm>
#include <array>
#include <memory>
#include <thread>

#include "WindowsApps.h"
#include "Settings.h"
#include "Drawing.h"
#include "SearchCommands.h"
#include "ResultMenu.h"
#include "WebApps.h"
#include "Calculator.h"
#include "resource.h"

namespace
{
constexpr UINT indexReady = WM_APP + 1;
constexpr int closeButtonId = 101;
constexpr int settingsButtonId = 102;
constexpr UINT hideOnBlur = WM_APP + 2;
constexpr UINT iconsReady = WM_APP + 3;
constexpr UINT settingsClosed = WM_APP + 5;
constexpr UINT commandReady = WM_APP + 6;
constexpr UINT trayMessage = WM_APP + 7;
constexpr UINT trayId = 1;
constexpr UINT_PTR fileSearchTimer = 1;
constexpr UINT_PTR translationTimer = 2;
constexpr UINT translationDelay = 500;
constexpr int searchHeight = 64;
constexpr int resultTop = 76;
constexpr int resultHeight = 48;
constexpr int resultBottom = 10;

using Font = std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)>;

enum class SearchMode { Apps, Files, Translation, Calculator };
enum ResultAction : UINT { OpenResult = 1, RunResultAsAdmin, RevealResult, CopyResultPath };

std::filesystem::path ShortcutTarget(const std::filesystem::path& shortcut)
{
    Microsoft::WRL::ComPtr<IShellLinkW> link;
    Microsoft::WRL::ComPtr<IPersistFile> file;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) ||
        FAILED(link.As(&file)) || FAILED(file->Load(shortcut.c_str(), STGM_READ)))
        return shortcut;

    wchar_t target[32768]{};
    if (link->GetPath(target, static_cast<int>(std::size(target)), nullptr, 0) == S_OK &&
        std::filesystem::path(target).is_absolute() && GetFileAttributesW(target) != INVALID_FILE_ATTRIBUTES)
        return target;
    return shortcut;
}

std::wstring_view Trim(std::wstring_view query)
{
    constexpr std::wstring_view spaces = L" \t\u3000";
    const auto first = query.find_first_not_of(spaces);
    return first == query.npos ? std::wstring_view{} : query.substr(first, query.find_last_not_of(spaces) - first + 1);
}

std::pair<std::wstring, std::wstring> TranslationInput(std::wstring_view query, bool deepSeek)
{
    const auto arrow = query.rfind(L"->");
    if (arrow != query.npos)
    {
        struct Target { std::wstring_view alias, locale, name; };
        constexpr Target targets[]{
            { L"zhs", L"zh-CN", L"Simplified Chinese" }, { L"zht", L"zh-TW", L"Traditional Chinese" },
            { L"en", L"en", L"English" }, { L"ja", L"ja", L"Japanese" }, { L"ko", L"ko", L"Korean" },
            { L"fr", L"fr", L"French" }, { L"ru", L"ru", L"Russian" }
        };
        const auto code = Trim(query.substr(arrow + 2));
        for (const auto& [alias, locale, name] : targets)
            if (code == alias)
                return { std::wstring(Trim(query.substr(0, arrow))), std::wstring(deepSeek ? name : locale) };
    }
    return { std::wstring(query), deepSeek ? L"Simplified Chinese if the source is not Chinese; otherwise English" : L"" };
}
using Brush = std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)>;
using ImageList = std::unique_ptr<std::remove_pointer_t<HIMAGELIST>, decltype(&ImageList_Destroy)>;

class ComApartment
{
public:
    ComApartment() = default;
    ComApartment(const ComApartment&) = delete;
    ComApartment& operator=(const ComApartment&) = delete;
    ~ComApartment()
    {
        if (Succeeded())
            CoUninitialize();
    }
    bool Succeeded() const { return SUCCEEDED(result_); }

private:
    HRESULT result_ = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
};

class LauncherWindow
{
public:
    LauncherWindow()
    {
        AddWebApps(apps_);
    }
    LauncherWindow(const LauncherWindow&) = delete;
    LauncherWindow& operator=(const LauncherWindow&) = delete;
    ~LauncherWindow()
    {
        if (window_)
            DestroyWindow(window_);
    }

    bool Create(HINSTANCE instance)
    {
        WNDCLASSW windowClass{};
        windowClass.hInstance = instance;
        windowClass.lpfnWndProc = WindowProc;
        windowClass.lpszClassName = L"ShiroLauncher";
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_SHIROLAUNCHER));
        windowClass.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
        if (!RegisterClassW(&windowClass))
            return false;

        return CreateWindowExW(WS_EX_TOOLWINDOW, windowClass.lpszClassName,
            L"ShiroLauncher", WS_POPUP | WS_THICKFRAME | WS_SYSMENU,
            0, 0, 640, searchHeight, nullptr, nullptr, instance, this) != nullptr;
    }

    bool RegisterShortcut()
    {
        return hotkeyRegistered_ = RegisterHotKey(window_, hotkeyId_, settings_.hotkeyModifiers | MOD_NOREPEAT,
            settings_.hotkeyKey) != FALSE;
    }

    void ShowSettingsForRecovery() { Show(); OpenSettings(); }
    I18n::Language Language() const { return settings_.language; }

    void StartIndex()
    {
        indexer_ = std::jthread([this](std::stop_token stop) {
            const ComApartment apartment;
            try
            {
                if (apartment.Succeeded())
                    pendingApps_ = IndexWindowsApps(stop);
                AddWebApps(pendingApps_);
            }
            catch (const std::exception&)
            {
                // Keep the launcher responsive if an index cannot be built.
            }
            if (!stop.stop_requested())
                PostMessageW(window_, indexReady, 0, 0);
        });
    }

private:
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
        if (message == WM_NCCREATE)
        {
            auto& creation = *reinterpret_cast<CREATESTRUCTW*>(lparam);
            auto* self = static_cast<LauncherWindow*>(creation.lpCreateParams);
            self->window_ = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }

        auto* self = reinterpret_cast<LauncherWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        return self ? self->HandleMessage(message, wparam, lparam)
                    : DefWindowProcW(window, message, wparam, lparam);
    }

    static LRESULT CALLBACK ControlProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
        UINT_PTR subclass, DWORD_PTR reference)
    {
        auto& self = *reinterpret_cast<LauncherWindow*>(reference);
        if (message == WM_IME_STARTCOMPOSITION)
            self.composing_ = true;
        if (message == WM_IME_ENDCOMPOSITION)
        {
            self.composing_ = false;
            const auto result = DefSubclassProc(window, message, wparam, lparam);
            if (self.mode_ == SearchMode::Translation && self.translation_.empty())
                self.ScheduleTranslation();
            return result;
        }
        if (message == WM_KEYDOWN && !self.composing_ && !self.IsComposing())
        {
            if (wparam == VK_OEM_COMMA && (GetKeyState(VK_CONTROL) & 0x8000))
            {
                self.OpenSettings();
                return 0;
            }
            switch (wparam)
            {
            case VK_APPS:
            case VK_F10:
                if (self.HasPathResults() && self.ResultCount() &&
                    (wparam == VK_APPS || (GetKeyState(VK_SHIFT) & 0x8000)))
                {
                    self.OpenResultMenu(-1);
                    return 0;
                }
                break;
            case VK_ESCAPE:
                self.Hide();
                return 0;
            case VK_RETURN:
                self.LaunchSelection();
                return 0;
            case VK_UP:
            case VK_DOWN:
                if (window == self.edit_)
                {
                    self.SelectNext(wparam == VK_DOWN ? 1 : -1);
                    return 0;
                }
                break;
            }
        }
        if (message == WM_CHAR && (wparam == VK_ESCAPE || wparam == VK_RETURN) && !self.composing_)
            return 0;
        if (message == WM_NCDESTROY)
            RemoveWindowSubclass(window, ControlProc, subclass);
        return DefSubclassProc(window, message, wparam, lparam);
    }

    void UpdateResults()
    {
        wchar_t query[257]{};
        GetWindowTextW(edit_, query, static_cast<int>(std::size(query)));
        const std::wstring_view raw(query);
        auto mode = SearchMode::Apps;
        std::size_t prefix = 0;
        if (raw.starts_with(L'=') || raw.starts_with(L'\uFF1D'))
        {
            mode = SearchMode::Calculator;
            prefix = 1;
        }
        else if (raw.size() >= 2 && std::wstring_view(L" \t\u3000").find(raw[1]) != std::wstring_view::npos)
        {
            if (raw[0] == L'f' || raw[0] == L'F')
                mode = SearchMode::Files;
            else if (raw[0] == L'w' || raw[0] == L'W')
                mode = SearchMode::Translation;
            if (mode != SearchMode::Apps)
                prefix = 2;
        }
        const auto content = Trim(raw.substr(prefix));
        if (mode != mode_ || content != commandQuery_)
        {
            ++queryGeneration_;
            KillTimer(window_, fileSearchTimer);
            KillTimer(window_, translationTimer);
            commandWorker_.request_stop();
            mode_ = mode;
            commandQuery_ = content;
            files_.clear();
            translation_.clear();
            translationFailed_ = false;
            translationPending_ = false;
            calculation_ = mode_ == SearchMode::Calculator && !content.empty() ? Calculate(content) : Calculation{};
            filesPending_ = mode_ == SearchMode::Files && !content.empty();
            if (filesPending_)
                SetTimer(window_, fileSearchTimer, 220, nullptr);
            if (mode_ == SearchMode::Translation && !content.empty())
            {
                if (commandQuery_ == cachedTranslationQuery_)
                    translation_ = cachedTranslation_;
                else
                    ScheduleTranslation();
            }
        }
        expanded_ = mode_ != SearchMode::Apps || !content.empty();
        matches_ = mode_ == SearchMode::Apps && expanded_ ? SearchWindowsApps(apps_, content) : std::vector<std::size_t>{};
        RefreshRows();
    }

    void RefreshRows()
    {
        SendMessageW(results_, WM_SETREDRAW, FALSE, 0);
        ListView_DeleteAllItems(results_);
        for (std::size_t i = 0; i < ResultCount(); ++i)
        {
            LVITEMW item{};
            item.mask = LVIF_TEXT;
            item.iItem = static_cast<int>(i);
            item.pszText = const_cast<wchar_t*>(ResultTitle(i).c_str());
            ListView_InsertItem(results_, &item);
        }
        if (ResultCount())
            ListView_SetItemState(results_, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        SendMessageW(results_, WM_SETREDRAW, TRUE, 0);
        FitResultColumn();
        InvalidateRect(results_, nullptr, TRUE);
        SetWindowTextW(empty_, StatusText());
        ResizeToQuery();
        ShowWindow(empty_, expanded_ && !ResultCount() ? SW_SHOWNA : SW_HIDE);
        ShowWindow(results_, ResultCount() ? SW_SHOWNA : SW_HIDE);
    }

    std::size_t ResultCount() const
    {
        if (mode_ == SearchMode::Files)
            return files_.size();
        if (mode_ == SearchMode::Translation)
            return translation_.empty() ? 0 : 1;
        if (mode_ == SearchMode::Calculator)
            return calculation_.value.empty() ? 0 : 1;
        return matches_.size();
    }

    const std::wstring& ResultTitle(std::size_t index) const
    {
        if (mode_ == SearchMode::Files)
            return files_[index].name;
        if (mode_ == SearchMode::Translation)
            return translation_;
        if (mode_ == SearchMode::Calculator)
            return calculation_.value;
        return apps_[matches_[index]].name;
    }

    const wchar_t* StatusText() const
    {
        if (mode_ == SearchMode::Calculator)
            return (commandQuery_.empty() ? I18n::calculatorHint : calculation_.error == CalculationError::Undefined ?
                I18n::calculatorUndefined : I18n::calculatorSyntax)[Language()];
        if (mode_ == SearchMode::Files)
            return (filesPending_ ? I18n::findingFiles : commandQuery_.empty() ? I18n::fileHint : I18n::noFiles)[Language()];
        if (mode_ == SearchMode::Translation)
            return (translationPending_ ? (settings_.deepSeekKey.empty() ? I18n::translatingMyMemory : I18n::translating) :
                translationFailed_ ? (settings_.deepSeekKey.empty() ? I18n::myMemoryFailed : I18n::translateFailed) :
                I18n::translateHint)[Language()];
        return (indexComplete_ ? I18n::noApps : I18n::finding)[Language()];
    }

    void StartFileSearch()
    {
        if (commandWorker_.joinable())
            return;
        KillTimer(window_, fileSearchTimer);
        commandWorker_ = std::jthread([this, query = commandQuery_, generation = queryGeneration_](std::stop_token stop) {
            try { pendingFiles_ = FindFiles(query, stop); }
            catch (const std::exception&) { pendingFiles_.clear(); }
            PostMessageW(window_, commandReady, generation, static_cast<LPARAM>(SearchMode::Files));
        });
    }

    void ScheduleTranslation()
    {
        translationDue_ = GetTickCount64() + translationDelay;
        SetTimer(window_, translationTimer, translationDelay, nullptr);
    }

    void StartTranslation()
    {
        if (mode_ != SearchMode::Translation || !IsWindowVisible(window_) || commandQuery_.empty() ||
            !translation_.empty() || translationPending_)
        {
            KillTimer(window_, translationTimer);
            return;
        }
        if (modal_ || composing_ || IsComposing() || commandWorker_.joinable() || GetTickCount64() < translationDue_)
            return;
        KillTimer(window_, translationTimer);
        auto [text, target] = TranslationInput(commandQuery_, !settings_.deepSeekKey.empty());
        if (text.empty())
            return;
        translationFailed_ = false;
        translationPending_ = true;
        RefreshRows();
        commandWorker_ = std::jthread([this, text = std::move(text), target = std::move(target),
            key = settings_.deepSeekKey, generation = queryGeneration_](std::stop_token stop) {
            try
            {
                pendingTranslation_ = key.empty() ? TranslateWithMyMemory(text, target, stop) :
                    TranslateWithDeepSeek(text, target, key, stop);
            }
            catch (const std::exception&) { pendingTranslation_.clear(); }
            PostMessageW(window_, commandReady, generation, static_cast<LPARAM>(SearchMode::Translation));
        });
    }

    bool CopyText(const std::wstring& text) const
    {
        const auto bytes = (text.size() + 1) * sizeof(wchar_t);
        auto memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (!memory)
            return false;
        auto* storage = static_cast<wchar_t*>(GlobalLock(memory));
        if (storage)
        {
            std::copy_n(text.c_str(), text.size() + 1, storage);
            GlobalUnlock(memory);
            if (OpenClipboard(window_))
            {
                const bool copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory);
                CloseClipboard();
                if (copied)
                    return true;
            }
        }
        GlobalFree(memory);
        return false;
    }

    void SelectNext(int direction) const
    {
        const int selection = ListView_GetNextItem(results_, -1, LVNI_SELECTED);
        const int next = selection < 0 ? 0 : selection + direction;
        if (next < 0 || next >= ListView_GetItemCount(results_))
            return;
        ListView_SetItemState(results_, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_SetItemState(results_, next, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(results_, next, FALSE);
    }

    void LaunchSelection()
    {
        if (!HasPathResults())
        {
            if (!ResultCount())
                return;
            if (CopyText(ResultTitle(0)))
                Hide();
            else
            {
                modal_ = true;
                MessageBoxW(window_, (mode_ == SearchMode::Calculator ? I18n::copyNumberFailed : I18n::copyFailed)[Language()],
                    L"ShiroLauncher", MB_OK | MB_ICONERROR);
                modal_ = false;
            }
            return;
        }
        const int selection = ListView_GetNextItem(results_, -1, LVNI_SELECTED);
        if (selection < 0 || static_cast<std::size_t>(selection) >= ResultCount())
            return;

        if (const auto* web = ResultWebApp(selection))
            OpenWebApp(*web);
        else if (const auto& id = ResultAppId(selection); !id.empty())
            ActivatePackagedApp(id);
        else
            ExecutePath(mode_ == SearchMode::Files ? files_[selection].path : apps_[matches_[selection]].shortcut, false);
    }

    bool HasPathResults() const { return mode_ == SearchMode::Apps || mode_ == SearchMode::Files; }

    static void AddWebApps(std::vector<WindowsApp>& apps)
    {
        for (const auto& web : webApps)
            apps.push_back({ web.name, {}, web.id, web.keyword, &web });
    }

    const WebApp* ResultWebApp(std::size_t row) const
    {
        return mode_ == SearchMode::Apps ? apps_[matches_[row]].web : nullptr;
    }

    std::wstring_view ResultAppId(std::size_t row) const
    {
        return mode_ == SearchMode::Apps ? std::wstring_view(apps_[matches_[row]].appId) : std::wstring_view{};
    }

    void ActivatePackagedApp(std::wstring_view id)
    {
        const bool nested = modal_;
        modal_ = true;
        Microsoft::WRL::ComPtr<IApplicationActivationManager> manager;
        auto status = CoCreateInstance(CLSID_ApplicationActivationManager, nullptr, CLSCTX_LOCAL_SERVER,
            IID_PPV_ARGS(&manager));
        if (SUCCEEDED(status))
        {
            CoAllowSetForegroundWindow(manager.Get(), nullptr);
            DWORD process = 0;
            status = manager->ActivateApplication(id.data(), nullptr, AO_NONE, &process);
        }
        if (SUCCEEDED(status))
            Hide();
        else
            MessageBoxW(window_, I18n::packagedAppFailed[Language()], L"ShiroLauncher", MB_OK | MB_ICONERROR);
        modal_ = nested;
    }

    void OpenWebApp(const WebApp& app)
    {
        if (StartWebApp(app))
            Hide();
        else
        {
            const bool nested = modal_;
            modal_ = true;
            MessageBoxW(window_, I18n::launchWebFailed[Language()], app.name, MB_OK | MB_ICONERROR);
            modal_ = nested;
        }
    }

    void ExecutePath(std::filesystem::path path, bool elevated)
    {
        modal_ = true;
        SHELLEXECUTEINFOW execution{ sizeof(execution) };
        execution.fMask = SEE_MASK_FLAG_NO_UI;
        execution.hwnd = window_;
        execution.lpFile = path.c_str();
        execution.lpVerb = elevated ? L"runas" : nullptr;
        execution.nShow = SW_SHOWNORMAL;
        const BOOL launched = ShellExecuteExW(&execution);
        if (launched)
            Hide();
        else if (GetLastError() != ERROR_CANCELLED)
            MessageBoxW(window_, I18n::launchFailed[Language()], L"ShiroLauncher", MB_OK | MB_ICONERROR);
        modal_ = false;
    }

    void OpenResultMenu(LPARAM position)
    {
        if (modal_ || !HasPathResults() || !ResultCount())
            return;
        POINT anchor{ GET_X_LPARAM(position), GET_Y_LPARAM(position) };
        int row;
        if (position == -1)
        {
            row = ListView_GetNextItem(results_, -1, LVNI_SELECTED);
            RECT bounds{};
            if (row < 0 || !ListView_GetItemRect(results_, row, &bounds, LVIR_BOUNDS))
                return;
            anchor = { bounds.left + Dip(12), bounds.bottom };
            ClientToScreen(results_, &anchor);
        }
        else
        {
            LVHITTESTINFO hit{};
            hit.pt = anchor;
            ScreenToClient(results_, &hit.pt);
            row = ListView_HitTest(results_, &hit);
        }
        if (row < 0 || static_cast<std::size_t>(row) >= ResultCount())
            return;

        const auto* web = ResultWebApp(row);
        const std::wstring appId(ResultAppId(row));
        const bool app = mode_ == SearchMode::Apps && !web && appId.empty();
        // The popup runs a nested message loop. Keep the clicked path stable if results refresh.
        const auto item = mode_ == SearchMode::Apps ? apps_[matches_[row]].shortcut : files_[row].path;
        SetFocus(results_);
        ListView_SetItemState(results_, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_SetItemState(results_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);

        const auto language = Language();
        std::vector<ResultMenuItem> actions{ { OpenResult, I18n::resultOpen[language], L'\uE8A7' } };
        if (app)
            actions.push_back({ RunResultAsAdmin, I18n::resultRunAs[language], L'\uEA18' });
        if (!web && appId.empty())
            actions.push_back({ RevealResult, I18n::resultReveal[language], L'\uE838', true });
        if (appId.empty())
            actions.push_back({ CopyResultPath, (web ? I18n::copyUrl : I18n::resultCopyPath)[language], L'\uE8C8' });

        modal_ = true;
        const auto action = ShowResultMenu(window_, anchor, actions, palette_);
        if (!window_)
            return;
        if (web && action == OpenResult)
            OpenWebApp(*web);
        else if (!appId.empty() && action == OpenResult)
            ActivatePackagedApp(appId);
        else if (action == OpenResult || action == RunResultAsAdmin)
        {
            ExecutePath(item, action == RunResultAsAdmin);
        }
        else if (action == RevealResult || action == CopyResultPath)
        {
            if (web)
            {
                if (CopyText(web->url))
                    Hide();
                else
                    MessageBoxW(window_, I18n::resultCopyFailed[language], L"ShiroLauncher", MB_OK | MB_ICONERROR);
            }
            else
            {
                const auto target = app ? ShortcutTarget(item) : item;
                if (action == RevealResult)
                {
                    PIDLIST_ABSOLUTE location = nullptr;
                    auto status = SHParseDisplayName(target.c_str(), nullptr, &location, 0, nullptr);
                    if (SUCCEEDED(status))
                    {
                        status = SHOpenFolderAndSelectItems(location, 0, nullptr, 0);
                        ILFree(location);
                    }
                    if (SUCCEEDED(status))
                        Hide();
                    else
                        MessageBoxW(window_, I18n::resultRevealFailed[language], L"ShiroLauncher", MB_OK | MB_ICONERROR);
                }
                else if (CopyText(target.native()))
                    Hide();
                else
                    MessageBoxW(window_, I18n::resultCopyFailed[language], L"ShiroLauncher", MB_OK | MB_ICONERROR);
            }
        }
        modal_ = false;
        if (IsWindowVisible(window_))
        {
            if (GetForegroundWindow() == window_)
                SetFocus(edit_);
            else if (settings_.hideOnBlur)
                PostMessageW(window_, hideOnBlur, 0, 0);
        }
    }

    void OpenSettings()
    {
        if (modal_)
            return;
        modal_ = true;
        if (EditLauncherSettings(window_, settings_, [this](const Settings& updated) {
                return ApplySettings(updated);
            }))
        {
            ApplyLanguage();
            ApplyPalette();
            RefreshRows();
            StartIcons();
        }
        modal_ = false;
        PostMessageW(window_, settingsClosed, 0, 0);
    }

    const wchar_t* ApplySettings(const Settings& updated)
    {
        const bool changed = !hotkeyRegistered_ || updated.hotkeyModifiers != settings_.hotkeyModifiers ||
            updated.hotkeyKey != settings_.hotkeyKey;
        const int newId = hotkeyId_ == 1 ? 2 : 1;
        if (changed && !RegisterHotKey(window_, newId, updated.hotkeyModifiers | MOD_NOREPEAT, updated.hotkeyKey))
            return I18n::hotkeyUnavailable[updated.language];
        if (!SaveSettings(updated))
        {
            if (changed)
                UnregisterHotKey(window_, newId);
            return I18n::saveFailed[updated.language];
        }
        if (changed)
        {
            if (hotkeyRegistered_)
                UnregisterHotKey(window_, hotkeyId_);
            hotkeyId_ = newId;
            hotkeyRegistered_ = true;
        }
        if (settings_.deepSeekKey != updated.deepSeekKey)
        {
            cachedTranslationQuery_.clear();
            cachedTranslation_.clear();
            if (mode_ == SearchMode::Translation)
            {
                ++queryGeneration_;
                commandWorker_.request_stop();
                translation_.clear();
                translationFailed_ = false;
                translationPending_ = false;
                ScheduleTranslation();
            }
        }
        settings_ = updated;
        return nullptr;
    }

    void StartIcons()
    {
        if (!settings_.showIcons || apps_.empty() || iconWorker_.joinable() || !appIcons_.empty())
            return;
        try
        {
            appIcons_.assign(apps_.size(), -1);
            iconWorker_ = std::jthread([this](std::stop_token stop) {
                const ComApartment apartment;
                if (!apartment.Succeeded())
                    return;
                for (std::size_t i = 0; i < apps_.size() && !stop.stop_requested(); ++i)
                {
                    if (apps_[i].web)
                        continue;
                    SHFILEINFOW info{};
                    constexpr UINT flags = SHGFI_SYSICONINDEX | SHGFI_SMALLICON;
                    DWORD_PTR list = 0;
                    if (apps_[i].appId.empty())
                        list = SHGetFileInfoW(apps_[i].shortcut.c_str(), 0, &info, sizeof(info), flags);
                    else
                    {
                        const auto target = L"shell:AppsFolder\\" + apps_[i].appId;
                        PIDLIST_ABSOLUTE pidl = nullptr;
                        if (SUCCEEDED(SHParseDisplayName(target.c_str(), nullptr, &pidl, 0, nullptr)))
                        {
                            list = SHGetFileInfoW(reinterpret_cast<LPCWSTR>(pidl), 0, &info, sizeof(info),
                                flags | SHGFI_PIDL);
                            ILFree(pidl);
                        }
                    }
                    if (!list)
                        continue;
                    PostMessageW(window_, iconsReady, i, info.iIcon);
                }
            });
        }
        catch (const std::exception&)
        {
            // The launcher remains usable when icon loading cannot start.
            appIcons_.clear();
        }
    }

    bool IsComposing() const
    {
        if (GetFocus() != edit_)
            return false;
        const auto context = ImmGetContext(edit_);
        if (!context)
            return false;
        const auto length = ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
        ImmReleaseContext(edit_, context);
        return length > 0;
    }

    bool CreateControls()
    {
        edit_ = CreateWindowExW(0, L"EDIT", nullptr,
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, window_, nullptr, nullptr, nullptr);
        results_ = CreateWindowExW(0, WC_LISTVIEWW, nullptr,
            WS_CHILD | LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS,
            0, 0, 0, 0, window_, nullptr, nullptr, nullptr);
        close_ = CreateWindowExW(0, L"BUTTON", nullptr, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(closeButtonId)), nullptr, nullptr);
        settingsButton_ = CreateWindowExW(0, L"BUTTON", nullptr, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(settingsButtonId)), nullptr, nullptr);
        empty_ = CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD | SS_CENTER | SS_CENTERIMAGE,
            0, 0, 0, 0, window_, nullptr, nullptr, nullptr);
        if (!edit_ || !results_ || !close_ || !settingsButton_ || !empty_)
            return false;
        ListView_SetExtendedListViewStyle(results_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        SendMessageW(edit_, EM_SETLIMITTEXT, 256, 0);
        ApplyLanguage();
        LVCOLUMNW column{};
        column.mask = LVCF_WIDTH;
        column.cx = 600;
        if (ListView_InsertColumn(results_, 0, &column) == -1)
            return false;
        return SetWindowSubclass(edit_, ControlProc, 1, reinterpret_cast<DWORD_PTR>(this)) &&
               SetWindowSubclass(results_, ControlProc, 1, reinterpret_cast<DWORD_PTR>(this));
    }

    void ApplyLanguage() const
    {
        SetWindowTextW(close_, I18n::closeLauncher[Language()]);
        SetWindowTextW(settingsButton_, I18n::openSettings[Language()]);
        SetWindowTextW(empty_, StatusText());
        SendMessageW(edit_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(I18n::search[Language()]));
    }

    int Dip(int value) const
    {
        return MulDiv(value, static_cast<int>(GetDpiForWindow(window_)), 96);
    }

    void ApplyPalette()
    {
        palette_ = LauncherPalette(settings_.theme);
        inputBrush_.reset(CreateSolidBrush(palette_.input));
        backgroundBrush_.reset(CreateSolidBrush(palette_.background));
        resultsBrush_.reset(CreateSolidBrush(palette_.results));
        const BOOL dark = palette_.dark;
        DwmSetWindowAttribute(window_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DwmSetWindowAttribute(window_, DWMWA_BORDER_COLOR, &palette_.line, sizeof(palette_.line));
        ListView_SetBkColor(results_, palette_.results);
        ListView_SetTextBkColor(results_, palette_.results);
        ListView_SetTextColor(results_, palette_.text);
        RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }

    void Layout()
    {
        if (!results_)
            return;
        const auto dpi = static_cast<int>(GetDpiForWindow(window_));
        if (dpi != fontDpi_)
        {
            shellIcons_.Reset();
            const int iconSize = Dip(24);
            for (const int list : { SHIL_SMALL, SHIL_LARGE, SHIL_EXTRALARGE, SHIL_JUMBO })
            {
                Microsoft::WRL::ComPtr<IImageList> candidate;
                if (FAILED(SHGetImageList(list, IID_PPV_ARGS(candidate.GetAddressOf()))))
                    continue;
                int width = 0;
                int height = 0;
                if (FAILED(candidate->GetIconSize(&width, &height)))
                    continue;
                shellIcons_ = std::move(candidate);
                if (width >= iconSize && height >= iconSize)
                    break;
            }
            LOGFONTW fontDetails{};
            NONCLIENTMETRICSW metrics{ sizeof(metrics) };
            if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi))
                fontDetails = metrics.lfMessageFont;
            fontDetails.lfHeight = -Dip(16);
            fontDetails.lfQuality = CLEARTYPE_QUALITY;
            Font body(CreateFontIndirectW(&fontDetails), DeleteObject);
            fontDetails.lfHeight = -Dip(18);
            Font input(CreateFontIndirectW(&fontDetails), DeleteObject);
            fontDetails.lfHeight = -Dip(12);
            captionFont_.reset(CreateFontIndirectW(&fontDetails));
            if (body)
            {
                SendMessageW(results_, WM_SETFONT, reinterpret_cast<WPARAM>(body.get()), TRUE);
                SendMessageW(empty_, WM_SETFONT, reinterpret_cast<WPARAM>(body.get()), TRUE);
                font_ = std::move(body);
            }
            if (input)
            {
                SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(input.get()), TRUE);
                inputFont_ = std::move(input);
            }
            // ListView adds its own two-pixel row padding.
            ImageList rows(ImageList_Create(1, Dip(resultHeight) - 2, ILC_COLOR32, 0, 1), ImageList_Destroy);
            if (rows)
            {
                ListView_SetImageList(results_, rows.get(), LVSIL_SMALL);
                rowHeight_ = std::move(rows);
            }
            fontDpi_ = dpi;
        }
        RECT client{};
        GetClientRect(window_, &client);
        const int margin = Dip(12);
        const int listTop = Dip(resultTop);
        const int listHeight = std::max(0L, client.bottom - listTop - Dip(resultBottom));
        MoveWindow(edit_, Dip(58), Dip(22), std::max(0L, client.right - Dip(142)), Dip(26), TRUE);
        MoveWindow(settingsButton_, client.right - Dip(73), Dip(17), Dip(30), Dip(30), TRUE);
        MoveWindow(close_, client.right - Dip(41), Dip(17), Dip(30), Dip(30), TRUE);
        MoveWindow(results_, margin, listTop, std::max(0L, client.right - 2 * margin), listHeight, TRUE);
        MoveWindow(empty_, margin, listTop, std::max(0L, client.right - 2 * margin), listHeight, TRUE);
        FitResultColumn();
        InvalidateRect(window_, nullptr, FALSE);
    }

    void FitResultColumn() const
    {
        RECT client{};
        GetClientRect(results_, &client);
        const int scrollbar = GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(window_));
        ListView_SetColumnWidth(results_, 0, std::max(0L, client.right - scrollbar));
        ShowScrollBar(results_, SB_HORZ, FALSE);
    }

    void Paint()
    {
        PAINTSTRUCT paint{};
        const HDC dc = BeginPaint(window_, &paint);
        RECT client{};
        GetClientRect(window_, &client);
        FillRect(dc, &client, BackgroundBrush());
        const int saved = SaveDC(dc);
        SelectObject(dc, GetStockObject(DC_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        RECT search{ 1, 1, client.right - 1, Dip(searchHeight) };
        if (inputBrush_)
            FillRect(dc, &search, inputBrush_.get());

        SelectObject(dc, GetStockObject(NULL_BRUSH));
        SetDCPenColor(dc, palette_.accent);
        Ellipse(dc, Dip(23), Dip(23), Dip(38), Dip(38));
        MoveToEx(dc, Dip(35), Dip(35), nullptr);
        LineTo(dc, Dip(42), Dip(42));

        if (expanded_)
        {
            SetDCPenColor(dc, palette_.divider);
            MoveToEx(dc, 1, search.bottom, nullptr);
            LineTo(dc, client.right - 1, search.bottom);
        }
        RestoreDC(dc, saved);
        EndPaint(window_, &paint);
    }

    HBRUSH BackgroundBrush() const
    {
        return backgroundBrush_ ? backgroundBrush_.get() : GetSysColorBrush(COLOR_WINDOW);
    }

    LRESULT DrawResult(const NMLVCUSTOMDRAW& draw) const
    {
        if (draw.nmcd.dwDrawStage == CDDS_PREPAINT)
            return CDRF_NOTIFYITEMDRAW;
        if (draw.nmcd.dwDrawStage != CDDS_ITEMPREPAINT)
            return CDRF_DODEFAULT;
        const auto index = static_cast<int>(draw.nmcd.dwItemSpec);
        if (index < 0 || static_cast<std::size_t>(index) >= ResultCount())
            return CDRF_DODEFAULT;

        const HDC dc = draw.nmcd.hdc;
        RECT row{};
        if (!ListView_GetItemRect(results_, index, &row, LVIR_BOUNDS))
            return CDRF_DODEFAULT;
        RECT client{};
        GetClientRect(results_, &client);
        row.left = 0;
        row.right = client.right;
        FillRect(dc, &row, resultsBrush_ ? resultsBrush_.get() : BackgroundBrush());

        const int saved = SaveDC(dc);
        const bool selected = (ListView_GetItemState(results_, index, LVIS_SELECTED) & LVIS_SELECTED) != 0;
        if (selected)
        {
            const RECT highlight{ row.left, row.top + Dip(1), row.right, row.bottom - Dip(1) };
            Drawing::RoundedRect(dc, highlight, palette_.selection, palette_.selection, Dip(8));
            const int center = (row.top + row.bottom) / 2;
            const RECT indicator{ Dip(2), center - Dip(12), Dip(5), center + Dip(12) };
            Drawing::RoundedRect(dc, indicator, palette_.selectionIndicator, palette_.selectionIndicator, Dip(3));
        }
        row.left += Dip(13);
        row.right -= Dip(13);
        const auto* web = ResultWebApp(index);
        if (settings_.showIcons && mode_ == SearchMode::Apps)
        {
            const auto app = matches_[index];
            const int size = Dip(24);
            const int top = (row.top + row.bottom - size) / 2;
            if (web)
            {
                const RECT mark{ row.left, top, row.left + size, top + size };
                const auto& favicon = webIcons_[web - webApps];
                if (favicon)
                {
                    Drawing::RoundedRect(dc, mark, RGB(248, 249, 252), RGB(227, 230, 237), Dip(9));
                    const int inset = Dip(3);
                    DrawIconEx(dc, mark.left + inset, mark.top + inset, favicon.get(),
                        size - 2 * inset, size - 2 * inset, 0, nullptr, DI_NORMAL);
                }
                else
                {
                    Drawing::RoundedRect(dc, mark, web->accent, web->accent, Dip(9));
                    RECT label = mark;
                    SetBkMode(dc, TRANSPARENT);
                    SetTextColor(dc, RGB(255, 255, 255));
                    DrawTextW(dc, web->initials, -1, &label, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                }
            }
            else
            {
                HICON icon = nullptr;
                if (appIcons_.size() > app && appIcons_[app] >= 0 && shellIcons_)
                    shellIcons_->GetIcon(appIcons_[app], ILD_TRANSPARENT, &icon);
                const auto fallback = icon ? nullptr : reinterpret_cast<HICON>(
                    LoadImageW(nullptr, IDI_APPLICATION, IMAGE_ICON, size, size, LR_SHARED));
                DrawIconEx(dc, row.left, top,
                    icon ? icon : fallback, size, size, 0, nullptr, DI_NORMAL);
                if (icon)
                    DestroyIcon(icon);
            }
            row.left += Dip(38);
        }
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, selected ? palette_.selectedText : palette_.text);
        const auto& name = ResultTitle(index);
        const int center = (row.top + row.bottom) / 2;
        RECT title{ row.left, center - Dip(19), row.right, center + Dip(3) };
        RECT subtitle{ row.left, center + Dip(2), row.right, center + Dip(19) };
        constexpr UINT textFlags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
        DrawTextW(dc, name.c_str(), -1, &title, textFlags);
        if (captionFont_)
            SelectObject(dc, captionFont_.get());
        SetTextColor(dc, palette_.subtitle);
        const auto detail = web ? I18n::website[Language()] : !ResultAppId(index).empty() ? I18n::packagedApp[Language()] :
            mode_ == SearchMode::Files ? files_[index].path.c_str() :
            (mode_ == SearchMode::Calculator ? I18n::copyNumber :
                mode_ == SearchMode::Translation ? I18n::copyTranslation : I18n::application)[Language()];
        DrawTextW(dc, detail, -1, &subtitle, mode_ == SearchMode::Files ?
            DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_PATH_ELLIPSIS : textFlags);
        if (selected && GetFocus() == results_)
        {
            InflateRect(&row, Dip(8), -Dip(3));
            DrawFocusRect(dc, &row);
        }
        RestoreDC(dc, saved);
        return CDRF_SKIPDEFAULT;
    }

    void DrawButton(const DRAWITEMSTRUCT& button) const
    {
        const HDC dc = button.hDC;
        const int saved = SaveDC(dc);
        const bool pressed = (button.itemState & ODS_SELECTED) != 0;
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, pressed ? palette_.buttonPressed : palette_.input);
        const auto& rect = button.rcItem;
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCPenColor(dc, palette_.buttonText);
        const int x = (rect.left + rect.right) / 2;
        const int y = (rect.top + rect.bottom) / 2;
        if (button.CtlID == settingsButtonId)
        {
            if (inputFont_)
                SelectObject(dc, inputFont_.get());
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, palette_.buttonText);
            RECT label = rect;
            DrawTextW(dc, L"⚙", -1, &label, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        }
        else
        {
            const int radius = Dip(5);
            MoveToEx(dc, x - radius, y - radius, nullptr);
            LineTo(dc, x + radius + 1, y + radius + 1);
            MoveToEx(dc, x + radius, y - radius, nullptr);
            LineTo(dc, x - radius - 1, y + radius + 1);
        }
        if (button.itemState & ODS_FOCUS)
            DrawFocusRect(dc, &rect);
        RestoreDC(dc, saved);
    }

    int PanelHeight() const
    {
        if (!expanded_)
            return Dip(searchHeight);
        const int rows = std::clamp(static_cast<int>(ResultCount()), 1, 8);
        return Dip(resultTop) + Dip(resultHeight) * rows + Dip(resultBottom);
    }

    void ResizeToQuery()
    {
        RECT rect{};
        GetWindowRect(window_, &rect);
        MONITORINFO monitor{ sizeof(monitor) };
        if (GetMonitorInfoW(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &monitor))
        {
            const auto& area = monitor.rcWork;
            const int height = std::min(PanelHeight(), static_cast<int>(area.bottom - area.top));
            const int top = std::clamp(static_cast<int>(rect.top), static_cast<int>(area.top),
                static_cast<int>(area.bottom) - height);
            SetWindowPos(window_, nullptr, rect.left, top, rect.right - rect.left, height,
                SWP_NOACTIVATE | SWP_NOZORDER);
        }
    }

    void Show()
    {
        if (settings_.showIcons)
            for (std::size_t i = 0; i < std::size(webApps); ++i)
                if (!webIcons_[i])
                    webIcons_[i] = LoadWebAppIcon(webApps[i]);
        POINT cursor{};
        GetCursorPos(&cursor);
        MONITORINFO monitor{ sizeof(monitor) };
        if (GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor))
        {
            const auto& work = monitor.rcWork;
            SetWindowPos(window_, nullptr, work.left, work.top, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
            const int width = std::min(Dip(640), static_cast<int>(work.right - work.left));
            const int height = std::min(PanelHeight(), static_cast<int>(work.bottom - work.top));
            SetWindowPos(window_, nullptr, work.left + (work.right - work.left - width) / 2,
                work.top + (work.bottom - work.top - std::min(height, Dip(searchHeight))) / 4,
                width, height, SWP_NOACTIVATE | SWP_NOZORDER);
            ResizeToQuery();
        }
        SetWindowPos(window_, nullptr, 0, 0, 0, 0,
            SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
        SetForegroundWindow(window_);
        if (GetForegroundWindow() == window_)
            SetFocus(edit_);
        if (mode_ == SearchMode::Translation && translation_.empty() && !translationPending_)
            ScheduleTranslation();
    }

    void Hide()
    {
        if (IsWindowVisible(window_))
        {
            KillTimer(window_, translationTimer);
            if (mode_ == SearchMode::Translation && translationPending_)
            {
                ++queryGeneration_;
                commandWorker_.request_stop();
                translationPending_ = false;
                RefreshRows();
            }
            ShowWindow(window_, SW_HIDE);
            if (settings_.clearOnHide)
                SetWindowTextW(edit_, L"");
        }
    }

    void AddTrayIcon()
    {
        if (!trayIcon_)
        {
            HICON image = nullptr;
            if (SUCCEEDED(LoadIconMetric(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_SHIROLAUNCHER), LIM_SMALL, &image)))
                trayIcon_.reset(image);
        }
        NOTIFYICONDATAW icon{ sizeof(icon) };
        icon.hWnd = window_;
        icon.uID = trayId;
        icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        icon.uCallbackMessage = trayMessage;
        icon.hIcon = trayIcon_ ? trayIcon_.get() : LoadIconW(nullptr, IDI_APPLICATION);
        wcscpy_s(icon.szTip, L"ShiroLauncher");
        if (Shell_NotifyIconW(NIM_ADD, &icon))
        {
            icon.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &icon);
        }
    }

    void OpenTrayMenu(POINT anchor)
    {
        enum TrayAction : UINT { Search = 1, SettingsDialog, Quit };
        const auto language = Language();
        const ResultMenuItem items[]{
            { Search, I18n::traySearch[language], L'\uE721' },
            { SettingsDialog, I18n::traySettings[language], L'\uE713' },
            { Quit, I18n::trayQuit[language], L'\uE8BB', true }
        };
        modal_ = true;
        const auto action = ShowResultMenu(window_, anchor, items, palette_,
            { .hotkeyId = static_cast<WPARAM>(hotkeyId_), .hotkeyAction = Search, .topmost = true });
        modal_ = false;
        if (!window_)
            return;
        if (action == Search || action == SettingsDialog)
        {
            Show();
            if (action == SettingsDialog)
                OpenSettings();
        }
        else if (action == Quit)
            DestroyWindow(window_);
        else if (IsWindowVisible(window_))
        {
            if (GetForegroundWindow() == window_)
                SetFocus(edit_);
            else if (settings_.hideOnBlur)
                Hide();
        }
    }

    LRESULT HandleMessage(UINT message, WPARAM wparam, LPARAM lparam)
    {
        if (taskbarCreated_ && message == taskbarCreated_)
        {
            AddTrayIcon();
            return 0;
        }
        switch (message)
        {
        case WM_NCCALCSIZE:
            return 0;
        case WM_NCACTIVATE:
            // Keep activation bookkeeping without painting a standard frame over our panel.
            return DefWindowProcW(window_, message, wparam, -1);
        case WM_NCPAINT:
            return 0;
        case WM_CREATE:
            if (!CreateControls())
                return -1;
            {
                const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
                DwmSetWindowAttribute(window_, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
                const MARGINS frame{ 1, 1, 1, 1 };
                DwmExtendFrameIntoClientArea(window_, &frame);
            }
            ApplyPalette();
            Layout();
            taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
            AddTrayIcon();
            return 0;
        case trayMessage:
            if (HIWORD(lparam) == trayId && !modal_)
            {
                switch (LOWORD(lparam))
                {
                case NIN_SELECT:
                case NIN_KEYSELECT:
                    Show();
                    break;
                case WM_CONTEXTMENU:
                    OpenTrayMenu({ GET_X_LPARAM(wparam), GET_Y_LPARAM(wparam) });
                    break;
                }
            }
            return 0;
        case WM_NCHITTEST:
        {
            POINT cursor{ GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
            ScreenToClient(window_, &cursor);
            return cursor.y >= 0 && cursor.y < Dip(16) ? HTCAPTION : HTCLIENT;
        }
        case WM_PAINT:
            Paint();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
            ApplyPalette();
            break;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC:
        {
            const auto dc = reinterpret_cast<HDC>(wparam);
            const bool input = message == WM_CTLCOLOREDIT;
            SetTextColor(dc, input ? palette_.searchText : palette_.emptyText);
            SetBkColor(dc, input ? palette_.input : palette_.background);
            return reinterpret_cast<LRESULT>(input && inputBrush_ ? inputBrush_.get() : BackgroundBrush());
        }
        case WM_DRAWITEM:
            if (wparam == closeButtonId || wparam == settingsButtonId)
            {
                DrawButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(lparam));
                return TRUE;
            }
            break;
        case WM_SIZE:
            Layout();
            return 0;
        case WM_DPICHANGED:
        {
            const auto& rect = *reinterpret_cast<const RECT*>(lparam);
            SetWindowPos(window_, nullptr, rect.left, rect.top, rect.right - rect.left,
                rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
            Layout();
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wparam) != WA_INACTIVE)
                SetFocus(edit_);
            else if (settings_.hideOnBlur && !modal_)
                PostMessageW(window_, hideOnBlur, 0, 0);
            return 0;
        case hideOnBlur:
            if (settings_.hideOnBlur && !modal_ && GetForegroundWindow() != window_)
                Hide();
            return 0;
        case settingsClosed:
            if (GetForegroundWindow() == window_)
            {
                SetFocus(edit_);
                RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
            }
            else if (settings_.hideOnBlur)
                Hide();
            return 0;
        case WM_COMMAND:
            if (LOWORD(wparam) == settingsButtonId && reinterpret_cast<HWND>(lparam) == settingsButton_)
            {
                OpenSettings();
                return 0;
            }
            if (LOWORD(wparam) == closeButtonId && reinterpret_cast<HWND>(lparam) == close_)
            {
                DestroyWindow(window_);
                return 0;
            }
            if (reinterpret_cast<HWND>(lparam) == edit_ && HIWORD(wparam) == EN_CHANGE)
                UpdateResults();
            return 0;
        case WM_CONTEXTMENU:
            if (reinterpret_cast<HWND>(wparam) == results_)
            {
                OpenResultMenu(lparam);
                return 0;
            }
            break;
        case WM_NOTIFY:
        {
            const auto& notification = *reinterpret_cast<const NMHDR*>(lparam);
            if (notification.hwndFrom == results_ && notification.code == NM_CUSTOMDRAW)
                return DrawResult(*reinterpret_cast<const NMLVCUSTOMDRAW*>(lparam));
            if (notification.hwndFrom == results_ && notification.code == NM_RCLICK)
            {
                const auto& click = *reinterpret_cast<const NMITEMACTIVATE*>(lparam);
                if (click.iItem >= 0)
                {
                    POINT anchor = click.ptAction;
                    ClientToScreen(results_, &anchor);
                    OpenResultMenu(MAKELPARAM(anchor.x, anchor.y));
                }
                return TRUE;
            }
            if (notification.hwndFrom == results_ && notification.code == NM_DBLCLK)
            {
                const auto& doubleClick = *reinterpret_cast<const NMITEMACTIVATE*>(lparam);
                if (doubleClick.iItem >= 0)
                    LaunchSelection();
            }
            return 0;
        }
        case indexReady:
            indexer_.join();
            apps_.swap(pendingApps_);
            indexComplete_ = true;
            UpdateResults();
            StartIcons();
            return 0;
        case WM_TIMER:
            if (wparam == fileSearchTimer && mode_ == SearchMode::Files && filesPending_)
                StartFileSearch();
            else if (wparam == translationTimer)
                StartTranslation();
            return 0;
        case commandReady:
            commandWorker_.join();
            if (wparam != queryGeneration_)
                return 0;
            if (static_cast<SearchMode>(lparam) == SearchMode::Files)
            {
                files_ = std::move(pendingFiles_);
                filesPending_ = false;
            }
            else
            {
                translation_ = std::move(pendingTranslation_);
                translationPending_ = false;
                translationFailed_ = translation_.empty();
                if (!translationFailed_)
                {
                    cachedTranslationQuery_ = commandQuery_;
                    cachedTranslation_ = translation_;
                }
            }
            RefreshRows();
            return 0;
        case iconsReady:
        {
            if (wparam >= appIcons_.size())
                return 0;
            appIcons_[wparam] = static_cast<int>(lparam);
            const auto item = std::ranges::find(matches_, wparam);
            if (mode_ == SearchMode::Apps && settings_.showIcons && item != matches_.end())
            {
                const int row = static_cast<int>(item - matches_.begin());
                ListView_RedrawItems(results_, row, row);
            }
            return 0;
        }
        case WM_HOTKEY:
            if (wparam == static_cast<WPARAM>(hotkeyId_) && !modal_)
            {
                if (IsWindowVisible(window_))
                    Hide();
                else
                    Show();
            }
            return 0;
        case WM_DESTROY:
            {
                NOTIFYICONDATAW icon{ sizeof(icon) };
                icon.hWnd = window_;
                icon.uID = trayId;
                Shell_NotifyIconW(NIM_DELETE, &icon);
            }
            KillTimer(window_, fileSearchTimer);
            KillTimer(window_, translationTimer);
            if (commandWorker_.joinable())
            {
                commandWorker_.request_stop();
                commandWorker_.join();
            }
            if (iconWorker_.joinable())
            {
                iconWorker_.request_stop();
                iconWorker_.join();
            }
            if (indexer_.joinable())
            {
                indexer_.request_stop();
                indexer_.join();
            }
            UnregisterHotKey(window_, hotkeyId_);
            PostQuitMessage(0);
            return 0;
        case WM_NCDESTROY:
        {
            const HWND window = window_;
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            window_ = nullptr;
            return DefWindowProcW(window, message, wparam, lparam);
        }
        }
        return DefWindowProcW(window_, message, wparam, lparam);
    }

    HWND window_{};
    HWND edit_{};
    HWND results_{};
    HWND empty_{};
    HWND close_{};
    HWND settingsButton_{};
    Font font_{ nullptr, DeleteObject };
    Font inputFont_{ nullptr, DeleteObject };
    Font captionFont_{ nullptr, DeleteObject };
    Brush backgroundBrush_{ nullptr, DeleteObject };
    Brush inputBrush_{ nullptr, DeleteObject };
    Brush resultsBrush_{ nullptr, DeleteObject };
    ImageList rowHeight_{ nullptr, ImageList_Destroy };
    Settings settings_ = LoadSettings();
    UINT taskbarCreated_{};
    WebIcon trayIcon_;
    int hotkeyId_ = 1;
    bool hotkeyRegistered_ = false;
    Palette palette_ = LauncherPalette(settings_.theme);
    int fontDpi_{};
    bool composing_{};
    bool indexComplete_{};
    bool expanded_{};
    bool modal_{};
    std::vector<WindowsApp> apps_;
    std::vector<WindowsApp> pendingApps_;
    std::vector<std::size_t> matches_;
    std::jthread indexer_;
    std::vector<int> appIcons_;
    std::array<WebIcon, std::size(webApps)> webIcons_;
    Microsoft::WRL::ComPtr<IImageList> shellIcons_;
    std::jthread iconWorker_;
    SearchMode mode_ = SearchMode::Apps;
    std::wstring commandQuery_;
    WPARAM queryGeneration_{};
    bool filesPending_{};
    bool translationPending_{};
    bool translationFailed_{};
    std::vector<FileResult> files_;
    std::vector<FileResult> pendingFiles_;
    std::wstring translation_;
    std::wstring cachedTranslationQuery_;
    std::wstring cachedTranslation_;
    ULONGLONG translationDue_{};
    std::wstring pendingTranslation_;
    Calculation calculation_;
    std::jthread commandWorker_;
};
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int)
{
    const ComApartment apartment;
    if (!apartment.Succeeded())
        return 1;
    const Drawing::Session drawing;
    const auto command = Trim(commandLine);
    if (command.starts_with(webAppArgument))
    {
        for (const auto& app : webApps)
            if (command.substr(webAppArgument.size()) == app.id)
                return RunWebApp(instance, app, LoadSettings());
        return 1;
    }
    INITCOMMONCONTROLSEX controls{ sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_HOTKEY_CLASS };
    if (!InitCommonControlsEx(&controls))
        return 1;

    LauncherWindow launcher;
    if (!launcher.Create(instance))
    {
        MessageBoxW(nullptr, I18n::windowFailed[launcher.Language()], L"ShiroLauncher", MB_OK | MB_ICONERROR);
        return 1;
    }
    const bool hotkeyRegistered = launcher.RegisterShortcut();
    try
    {
        launcher.StartIndex();
    }
    catch (const std::exception&)
    {
        MessageBoxW(nullptr, I18n::indexFailed[launcher.Language()], L"ShiroLauncher", MB_OK | MB_ICONERROR);
        return 1;
    }

    if (!hotkeyRegistered)
        launcher.ShowSettingsForRecovery();

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return message.message == WM_QUIT ? static_cast<int>(message.wParam) : 1;
}
