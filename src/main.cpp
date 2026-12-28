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
#include <map>
#include <memory>
#include <thread>

#include "PluginHost.h"
#include "WindowPlacement.h"
#include "ThemedScrollbar.h"
#include "LaunchToast.h"
#include "Drawing.h"
#include "HeaderStatus.h"
#include "ResultMenu.h"
#include "SettingsMotion.h"
#include "resource.h"

namespace
{
constexpr int closeButtonId = 101;
constexpr int settingsButtonId = 102;
constexpr UINT hideOnBlur = WM_APP + 2;
constexpr UINT commandReady = WM_APP + 6;
constexpr UINT trayMessage = WM_APP + 7;
constexpr UINT trayId = 1;
constexpr UINT_PTR queryTimer = 1;
constexpr UINT_PTR statusRefreshTimer = 2;
constexpr int searchHeight = 64;
constexpr int resultTop = 76;
constexpr int resultHeight = 48;
constexpr int resultBottom = 10;

using Font = std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)>;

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

using Brush = std::unique_ptr<std::remove_pointer_t<HBRUSH>, decltype(&DeleteObject)>;
using ImageList = std::unique_ptr<std::remove_pointer_t<HIMAGELIST>, decltype(&ImageList_Destroy)>;

class ComApartment
{
public:
    explicit ComApartment(DWORD mode = COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)
        : result_(CoInitializeEx(nullptr, mode)) {}
    ComApartment(const ComApartment&) = delete;
    ComApartment& operator=(const ComApartment&) = delete;
    ~ComApartment()
    {
        if (Succeeded())
            CoUninitialize();
    }
    bool Succeeded() const { return SUCCEEDED(result_); }

private:
    HRESULT result_;
};

class LauncherWindow
{
public:
    LauncherWindow() = default;
    LauncherWindow(const LauncherWindow&) = delete;
    LauncherWindow& operator=(const LauncherWindow&) = delete;
    ~LauncherWindow()
    {
        toast_.Destroy();
        if (placementPreview_)
            DestroyWindow(placementPreview_);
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

        const bool created = CreateWindowExW(WS_EX_TOOLWINDOW, windowClass.lpszClassName,
            L"ShiroLauncher", WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_CLIPCHILDREN,
            0, 0, 640, searchHeight, nullptr, nullptr, instance, this) != nullptr;
        if (created)
            toast_.Create(instance);
        return created;
    }

    bool RegisterShortcut()
    {
        return hotkeyRegistered_ = RegisterHotKey(window_, hotkeyId_, settings_.hotkeyModifiers | MOD_NOREPEAT,
            settings_.hotkeyKey) != FALSE;
    }

    void ShowSettingsForRecovery() { Show(); OpenSettings(); }
    I18n::Language Language() const { return settings_.language; }
    bool HandleSettingsInput(MSG& message) const
    {
        return IsWindow(settingsDialog_) && HandleLauncherSettingsInput(settingsDialog_, message);
    }

    void WarmPlugins()
    {
        SyncHeaderRefresh();
        if (!plugins_.List().empty())
            StartQuery(true);
    }

private:
    struct QueryWorker
    {
        PluginResults pending;
        std::jthread thread;
    };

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
        if (message == WM_MOUSEMOVE && self.headerButtons_)
            self.TrackHeaderPointer(window, message);
        if (message == WM_IME_STARTCOMPOSITION)
            self.composing_ = true;
        if (message == WM_IME_ENDCOMPOSITION)
        {
            self.composing_ = false;
            const auto result = DefSubclassProc(window, message, wparam, lparam);
            self.UpdateResults();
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
            case VK_TAB:
                self.FocusHeaderButton((GetKeyState(VK_SHIFT) & 0x8000) ? self.close_ : self.settingsButton_);
                return 0;
            case VK_APPS:
            case VK_F10:
                if (self.ResultCount() &&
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
        if (message == WM_CHAR && (wparam == VK_ESCAPE || wparam == VK_RETURN || wparam == VK_TAB) && !self.composing_)
            return 0;
        if (message == WM_NCDESTROY)
            RemoveWindowSubclass(window, ControlProc, subclass);
        return DefSubclassProc(window, message, wparam, lparam);
    }

    static LRESULT CALLBACK HeaderButtonProc(HWND button, UINT message, WPARAM wparam, LPARAM lparam,
        UINT_PTR subclass, DWORD_PTR reference)
    {
        auto& self = *reinterpret_cast<LauncherWindow*>(reference);
        switch (message)
        {
        case WM_MOUSEMOVE:
        case WM_MOUSELEAVE:
            self.TrackHeaderPointer(button, message);
            break;
        case WM_LBUTTONDOWN:
            self.headerKeyboardFocus_ = false;
            InvalidateRect(button, nullptr, FALSE);
            break;
        case WM_KILLFOCUS:
        {
            const auto next = reinterpret_cast<HWND>(wparam);
            if (next != self.settingsButton_ && next != self.close_)
                self.headerKeyboardFocus_ = false;
            self.RefreshHeaderTarget(next);
            break;
        }
        case WM_KEYDOWN:
            switch (wparam)
            {
            case VK_TAB:
            {
                const bool reverse = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (button == self.settingsButton_ && !reverse)
                    SetFocus(self.close_);
                else if (button == self.close_ && reverse)
                    SetFocus(self.settingsButton_);
                else
                    SetFocus(self.edit_);
                return 0;
            }
            case VK_ESCAPE:
                self.Hide();
                return 0;
            case VK_RETURN:
                SendMessageW(button, BM_CLICK, 0, 0);
                return 0;
            case VK_OEM_COMMA:
                if (GetKeyState(VK_CONTROL) & 0x8000)
                {
                    self.OpenSettings();
                    return 0;
                }
                break;
            }
            break;
        case WM_CHAR:
            if (wparam == VK_TAB || wparam == VK_ESCAPE || wparam == VK_RETURN)
                return 0;
            break;
        case WM_NCDESTROY:
            RemoveWindowSubclass(button, HeaderButtonProc, subclass);
            break;
        }
        return DefSubclassProc(button, message, wparam, lparam);
    }

    void CancelQuery()
    {
        ++queryGeneration_;
        KillTimer(window_, queryTimer);
        for (auto& [id, worker] : workers_)
            worker.thread.request_stop();
        queued_ = false;
        queryRunning_ = false;
    }

    void UpdateResults()
    {
        wchar_t input[257]{};
        GetWindowTextW(edit_, input, static_cast<int>(std::size(input)));
        if (input[0] == L'\uFF1D')
            input[0] = L'=';
        if (input[0] == L'\uFF1E')
            input[0] = L'>';
        if (wchar_t* separator = wcspbrk(input, L" \t\u3000"))
            *separator = L' ';
        std::wstring_view text(input);
        if (text.starts_with(L'>'))
        {
            CancelQuery();
            expanded_ = true;
            displayed_ = {};
            if (!composing_ && !IsComposing())
                FindCommands(Trim(text.substr(1)));
            RefreshRows();
            return;
        }
        bool ambiguous = false;
        const auto* selected = plugins_.Match(text, settings_, ambiguous);
        text = Trim(text);

        CancelQuery();
        selected_ = selected;
        query_ = text;
        expanded_ = ambiguous || selected_ || !query_.empty();
        displayed_ = {};
        if (ambiguous)
            displayed_.status = I18n::keywordInUse[Language()];
        else if (expanded_ && IsWindowVisible(window_))
        {
            queued_ = true;
            const UINT delay = selected_ && !query_.empty() ? selected_->delayMs : 0;
            queryDue_ = GetTickCount64() + delay;
            if (delay || composing_ || IsComposing())
                SetTimer(window_, queryTimer, delay ? delay : 20, nullptr);
            else
                StartQuery();
        }
        RefreshRows();
    }

    void FindCommands(std::wstring_view query)
    {
        const auto contains = [&](std::wstring_view text) {
            if (query.empty())
                return true;
            for (std::size_t index = 0; index + query.size() <= text.size(); ++index)
                if (CompareStringOrdinal(text.data() + index, static_cast<int>(query.size()),
                    query.data(), static_cast<int>(query.size()), TRUE) == CSTR_EQUAL)
                    return true;
            return false;
        };
        const auto append = [&](std::wstring title, std::wstring id, std::wstring_view aliases) {
            if (contains(title) || contains(aliases))
                displayed_.items.push_back({ std::move(title), L"", std::move(id), L"", PluginAction::Invoke });
        };
        const auto lang = Language();
        append(I18n::commandSettings[lang], L"settings", L"settings 设置 設定");
        append(I18n::commandTheme[lang], L"appearance", L"settings theme 设置 主题 主題 佈景主題");
        append(I18n::commandPlugins[lang], L"plugins", L"settings plugins 设置 插件");
        for (const auto& theme : ListThemes())
            append(std::wstring(I18n::commandThemeChange[lang]) + L" · " + theme, L"theme:" + theme,
                L"theme 主题 主題 佈景主題");
        append(I18n::commandShutdown[lang], L"shutdown", L"system shutdown shut down 关机 關機");
        append(I18n::commandRestart[lang], L"restart", L"system restart reboot 重启 重啟 重新啟動");
    }

    void StartQuery(bool warmup = false)
    {
        if (!warmup && (!queued_ || composing_ || IsComposing() || GetTickCount64() < queryDue_))
            return;
        auto& worker = workers_[selected_];
        if (worker.thread.joinable())
            return;
        KillTimer(window_, queryTimer);
        queued_ = false;
        const auto generation = queryGeneration_;
        const auto window = window_;
        const auto* selected = selected_;
        try
        {
            worker.thread = std::jthread([this, &worker, window, generation, selected, text = query_,
                settings = settings_](std::stop_token stop) {
                const ComApartment apartment(COINIT_MULTITHREADED);
                try
                {
                    if (apartment.Succeeded())
                        worker.pending = plugins_.Query(selected, selected != nullptr, text, settings, stop);
                }
                catch (...) { worker.pending = {}; }
                PostMessageW(window, commandReady, generation, reinterpret_cast<LPARAM>(&worker));
            });
            queryRunning_ = !warmup;
        }
        catch (const std::exception&)
        {
            displayed_.status = I18n::queryFailed[Language()];
            RefreshRows();
        }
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
        resultScrollbar_.Refresh();
    }

    std::size_t ResultCount() const { return displayed_.items.size(); }

    const std::wstring& ResultTitle(std::size_t index) const { return displayed_.items[index].title; }

    const wchar_t* StatusText() const
    {
        if (!displayed_.status.empty())
            return displayed_.status.c_str();
        return (queued_ || queryRunning_ ? I18n::finding : I18n::noResults)[Language()];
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
            // Clipboard listeners can briefly hold the clipboard after an update.
            bool opened = OpenClipboard(window_) != FALSE;
            for (int retry = 0; !opened && retry < 6; ++retry)
            {
                Sleep(12);
                opened = OpenClipboard(window_) != FALSE;
            }
            if (opened)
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
        const int selection = ListView_GetNextItem(results_, -1, LVNI_SELECTED);
        if (selection < 0 || static_cast<std::size_t>(selection) >= ResultCount())
            return;
        const auto& item = displayed_.items[selection];
        OpenItem(item.action, item.plugin, item.value, item.title);
    }

    bool ShouldShowLaunchFeedback(const PluginDescriptor* plugin) const
    {
        if (!plugin)
            return false;
        const std::wstring_view id = plugin->id;
        if (id != L"applications" && id != L"packaged-apps" && id != L"steam" && id != L"wegame")
            return false;
        return settings_.PluginOption(id, L"launchFeedback", true);
    }

    void ShowLaunchToast(std::wstring_view title)
    {
        toast_.Show(window_, settings_, palette_, title);
    }

    void OpenItem(PluginAction action, const PluginDescriptor* plugin, std::wstring value, std::wstring_view title)
    {
        if (action == PluginAction::Invoke && !plugin)
        {
            InvokeCommand(value);
            return;
        }
        if (action == PluginAction::OpenFile || action == PluginAction::OpenShortcut)
        {
            ExecutePath(value, false, plugin, title);
            return;
        }
        const bool nested = modal_;
        modal_ = true;
        bool success = false;
        bool feedback = false;
        try
        {
            switch (action)
            {
            case PluginAction::Copy: success = CopyText(value); break;
            case PluginAction::Invoke:
                feedback = ShouldShowLaunchFeedback(plugin);
                if (feedback)
                    ShowLaunchToast(title);
                success = plugin && plugin->invoke && plugin->invoke(value.c_str(), window_);
                if (feedback && !success)
                    toast_.Hide();
                break;
            case PluginAction::RunInWindow: success = plugin && StartPluginWindow(*plugin, value); break;
            default: break;
            }
        }
        catch (...)
        {
            if (feedback)
                toast_.Hide();
        }
        if (success)
            Hide();
        else
            MessageBoxW(window_, (action == PluginAction::Copy ? I18n::copyFailed : I18n::launchFailed)[Language()],
                L"ShiroLauncher", MB_OK | MB_ICONERROR);
        modal_ = nested;
    }

    void ExecutePath(std::filesystem::path path, bool elevated, const PluginDescriptor* plugin,
        std::wstring_view title)
    {
        const bool nested = modal_;
        modal_ = true;
        const bool feedback = ShouldShowLaunchFeedback(plugin);
        if (feedback)
            ShowLaunchToast(title);
        SHELLEXECUTEINFOW execution{ sizeof(execution) };
        execution.fMask = SEE_MASK_FLAG_NO_UI;
        execution.hwnd = window_;
        execution.lpFile = path.c_str();
        execution.lpVerb = elevated ? L"runas" : nullptr;
        execution.nShow = SW_SHOWNORMAL;
        const BOOL launched = ShellExecuteExW(&execution);
        if (launched)
            Hide();
        else
        {
            if (feedback)
                toast_.Hide();
            if (GetLastError() != ERROR_CANCELLED)
                MessageBoxW(window_, I18n::launchFailed[Language()], L"ShiroLauncher", MB_OK | MB_ICONERROR);
        }
        modal_ = nested;
    }

    void OpenResultMenu(LPARAM position)
    {
        if (modal_ || !ResultCount())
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

        // The popup runs a nested message loop, so keep the clicked result stable.
        const auto& item = displayed_.items[row];
        const auto kind = item.action;
        const auto* plugin = item.plugin;
        const auto value = item.value;
        const auto title = item.title;
        const auto copyText = item.copyText;
        const bool shortcut = kind == PluginAction::OpenShortcut;
        const bool path = shortcut || kind == PluginAction::OpenFile;
        SetFocus(results_);
        ListView_SetItemState(results_, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_SetItemState(results_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);

        const auto language = Language();
        std::vector<ResultMenuItem> actions;
        if (kind != PluginAction::Copy)
            actions.push_back({ OpenResult, I18n::resultOpen[language], L'\uE8A7' });
        if (shortcut)
            actions.push_back({ RunResultAsAdmin, I18n::resultRunAs[language], L'\uEA18' });
        if (path)
            actions.push_back({ RevealResult, I18n::resultReveal[language], L'\uE838', true });
        if (path || !copyText.empty())
            actions.push_back({ CopyResultPath,
                (path ? I18n::resultCopyPath : I18n::copyUrl)[language], L'\uE8C8' });
        if (kind == PluginAction::Copy)
            actions.push_back({ OpenResult, I18n::copyResult[language], L'\uE8C8' });

        modal_ = true;
        const auto action = ShowResultMenu(window_, anchor, actions, palette_);
        if (!window_)
            return;
        if (action == OpenResult)
            OpenItem(kind, plugin, value, title);
        else if (action == RunResultAsAdmin)
            ExecutePath(value, true, plugin, title);
        else if (action == RevealResult || action == CopyResultPath)
        {
            const auto target = shortcut ? ShortcutTarget(value) : std::filesystem::path(value);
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
            else if (CopyText(path ? target.native() : copyText))
                Hide();
            else
                MessageBoxW(window_, I18n::resultCopyFailed[language], L"ShiroLauncher", MB_OK | MB_ICONERROR);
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

    void InvokeCommand(std::wstring_view command)
    {
        if (command == L"settings" || command == L"appearance" || command == L"plugins")
        {
            OpenSettings(command == L"plugins" ? static_cast<int>(SettingsSection::Plugins) :
                command == L"appearance" ? static_cast<int>(SettingsSection::Appearance) : -1);
            return;
        }
        if (command.starts_with(L"theme:"))
        {
            auto updated = settings_;
            updated.theme = command.substr(6);
            const auto themes = ListThemes();
            if (std::ranges::find(themes, updated.theme) == themes.end())
                return;
            if (const auto error = ApplySettings(updated))
                MessageBoxW(window_, error, L"ShiroLauncher", MB_OK | MB_ICONERROR);
            else
            {
                ApplyPalette();
                if (IsWindow(settingsDialog_))
                    SelectLauncherSettingsTheme(settingsDialog_, updated.theme);
                Hide();
            }
            return;
        }
        const bool restart = command == L"restart";
        if (!restart && command != L"shutdown")
            return;
        const bool wasModal = modal_;
        modal_ = true;
        const auto answer = MessageBoxW(window_, (restart ? I18n::confirmRestart : I18n::confirmShutdown)[Language()],
            L"ShiroLauncher", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
        if (answer == IDYES)
        {
            wchar_t system[MAX_PATH]{};
            if (GetSystemDirectoryW(system, static_cast<UINT>(std::size(system))))
            {
                const auto tool = std::filesystem::path(system) / L"shutdown.exe";
                const auto result = ShellExecuteW(window_, L"open", tool.c_str(),
                    restart ? L"/r /t 0" : L"/s /t 0", nullptr, SW_HIDE);
                if (reinterpret_cast<INT_PTR>(result) <= 32)
                    MessageBoxW(window_, I18n::launchFailed[Language()], L"ShiroLauncher", MB_OK | MB_ICONERROR);
                else
                    Hide();
            }
        }
        modal_ = wasModal;
    }

    void OpenSettings(int page = -1)
    {
        if (modal_)
            return;
        if (IsWindow(settingsDialog_))
        {
            ShowWindow(settingsDialog_, SW_RESTORE);
            SetForegroundWindow(settingsDialog_);
        }
        else
        {
            settingsDialog_ = OpenLauncherSettings(settings_, plugins_.List(), [this](const Settings& updated) {
                if (const auto error = ApplySettings(updated))
                    return error;
                ApplyLanguage();
                ApplyPalette();
                UpdateResults();
                return static_cast<const wchar_t*>(nullptr);
            });
        }
        if (settingsDialog_ && page >= 0)
            SelectLauncherSettingsPage(settingsDialog_, page);
    }

    const wchar_t* ApplySettings(const Settings& updated)
    {
        const bool changed = !hotkeyRegistered_ || updated.hotkeyModifiers != settings_.hotkeyModifiers ||
            updated.hotkeyKey != settings_.hotkeyKey;
        const bool fontChanged = updated.uiFontFamily != settings_.uiFontFamily ||
            updated.uiFontSize != settings_.uiFontSize;
        const bool displayChanged = updated.headerProvider != settings_.headerProvider ||
            plugins_.HasHeaderProvider(updated) != plugins_.HasHeaderProvider(settings_);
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
        settings_ = updated;
        if (fontChanged)
            fontDpi_ = 0;
        if (fontChanged || displayChanged)
            Layout();
        RefreshHeaderTarget(GetFocus(), displayChanged || !settings_.animations);
        SyncHeaderRefresh();
        return nullptr;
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
        resultScrollbar_.Attach(results_);
        ListView_SetExtendedListViewStyle(results_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        SendMessageW(edit_, EM_SETLIMITTEXT, 256, 0);
        ApplyLanguage();
        LVCOLUMNW column{};
        column.mask = LVCF_WIDTH;
        column.cx = 600;
        if (ListView_InsertColumn(results_, 0, &column) == -1)
            return false;
        return SetWindowSubclass(edit_, ControlProc, 1, reinterpret_cast<DWORD_PTR>(this)) &&
               SetWindowSubclass(results_, ControlProc, 1, reinterpret_cast<DWORD_PTR>(this)) &&
               SetWindowSubclass(close_, HeaderButtonProc, 1, reinterpret_cast<DWORD_PTR>(this)) &&
               SetWindowSubclass(settingsButton_, HeaderButtonProc, 1, reinterpret_cast<DWORD_PTR>(this));
    }

    void ApplyLanguage() const
    {
        SetWindowTextW(close_, I18n::hideLauncher[Language()]);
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
        const BOOL dark = palette_.dark;
        DwmSetWindowAttribute(window_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        DwmSetWindowAttribute(window_, DWMWA_BORDER_COLOR, &palette_.line, sizeof(palette_.line));
        const auto type = settings_.backdrop == Settings::Backdrop::Acrylic ? DWMSBT_TRANSIENTWINDOW :
            settings_.backdrop == Settings::Backdrop::Mica ? DWMSBT_MAINWINDOW : DWMSBT_NONE;
        backdrop_ = Drawing::SetBackdrop(window_, type);
        const COLORREF input = backdrop_ ? RGB(0, 0, 0) : palette_.input;
        const COLORREF results = backdrop_ ? RGB(0, 0, 0) : palette_.results;
        inputBrush_.reset(CreateSolidBrush(input));
        backgroundBrush_.reset(CreateSolidBrush(backdrop_ ? RGB(0, 0, 0) : palette_.background));
        resultsBrush_.reset(CreateSolidBrush(results));
        ListView_SetBkColor(results_, results);
        ListView_SetTextBkColor(results_, results);
        ListView_SetTextColor(results_, palette_.text);
        resultScrollbar_.SetColors(results, Drawing::Mix(palette_.results, palette_.text, 42));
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
            if (!settings_.uiFontFamily.empty())
                wcsncpy_s(fontDetails.lfFaceName, settings_.uiFontFamily.c_str(), _TRUNCATE);
            const int baseFont = std::clamp(settings_.uiFontSize, 9, 18);
            fontDetails.lfHeight = -Dip(baseFont + 3);
            fontDetails.lfQuality = CLEARTYPE_QUALITY;
            Font body(CreateFontIndirectW(&fontDetails), DeleteObject);
            fontDetails.lfHeight = -Dip(baseFont + 5);
            Font input(CreateFontIndirectW(&fontDetails), DeleteObject);
            fontDetails.lfHeight = -Dip(std::max(10, baseFont - 1));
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
        const int reserve = !plugins_.HasHeaderProvider(settings_) ? 84 :
            client.right < Dip(450) ? 145 : 188;
        headerBounds_ = { client.right - Dip(reserve), Dip(9), client.right - Dip(7), Dip(55) };
        MoveWindow(edit_, Dip(58), Dip(22), std::max(0L, headerBounds_.left - Dip(58)), Dip(26), TRUE);
        const auto settingsButton = HeaderButtonBounds(client.right, true);
        const auto closeButton = HeaderButtonBounds(client.right, false);
        MoveWindow(settingsButton_, settingsButton.left, settingsButton.top, Dip(30), Dip(30), TRUE);
        MoveWindow(close_, closeButton.left, closeButton.top, Dip(30), Dip(30), TRUE);
        MoveWindow(results_, margin, listTop, std::max(0L, client.right - 2 * margin), listHeight, TRUE);
        MoveWindow(empty_, margin, listTop, std::max(0L, client.right - 2 * margin), listHeight, TRUE);
        FitResultColumn();
        resultScrollbar_.Refresh();
        InvalidateRect(window_, nullptr, FALSE);
    }

    void FocusHeaderButton(HWND button)
    {
        headerKeyboardFocus_ = true;
        SetHeaderTarget(true, true);
        SetFocus(button);
    }

    void TrackHeaderPointer(HWND source, UINT message)
    {
        if (message == WM_MOUSELEAVE && headerPointerTracked_ == source)
            headerPointerTracked_ = nullptr;
        const HWND hit = HeaderHit();
        if (message == WM_MOUSEMOVE && hit && source != headerPointerTracked_)
        {
            TRACKMOUSEEVENT track{ sizeof(track), TME_LEAVE, source, 0 };
            if (TrackMouseEvent(&track))
                headerPointerTracked_ = source;
        }
        const HWND hovered = hit == close_ || hit == settingsButton_ ? hit : nullptr;
        if (headerHoveredButton_ != hovered)
        {
            if (headerHoveredButton_)
                InvalidateRect(headerHoveredButton_, nullptr, FALSE);
            headerHoveredButton_ = hovered;
            if (hovered)
                InvalidateRect(hovered, nullptr, FALSE);
        }
        RefreshHeaderTarget(GetFocus(), false, hit != nullptr);
    }

    HWND HeaderHit() const
    {
        POINT point{};
        if (!GetCursorPos(&point))
            return nullptr;
        const HWND hit = WindowFromPoint(point);
        if (hit && GetAncestor(hit, GA_ROOT) == window_ &&
            ScreenToClient(window_, &point) && PtInRect(&headerBounds_, point))
            return hit;
        return nullptr;
    }

    void RefreshHeaderTarget(HWND focus, bool immediate = false, std::optional<bool> pointer = {})
    {
        SetHeaderTarget(!plugins_.HasHeaderProvider(settings_) ||
            (IsWindowVisible(window_) && (focus == close_ || focus == settingsButton_ ||
                (pointer ? *pointer : HeaderHit() != nullptr))), immediate);
    }

    void SetHeaderTarget(bool buttons, bool immediate)
    {
        if (!immediate && buttons == headerButtons_)
            return;
        const double current = headerMotion_.Active() ? headerMotion_.Position() : headerOpacity_;
        headerMotion_.Stop();
        headerButtons_ = buttons;
        if (!immediate && IsWindowVisible(window_) && settings_.animations)
            headerMotion_.Start(window_, static_cast<int>(current), buttons ? 255 : 0);
        UpdateHeaderFrame();
        SyncHeaderRefresh();
    }

    void UpdateHeaderFrame()
    {
        headerOpacity_ = headerMotion_.Active() ? static_cast<BYTE>(headerMotion_.Position()) :
            static_cast<BYTE>(headerButtons_ ? 255 : 0);
        const bool native = headerButtons_ && !headerMotion_.Active();
        if (headerNativeButtons_ != native)
        {
            headerNativeButtons_ = native;
            const auto flags = SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                (native ? SWP_SHOWWINDOW : SWP_HIDEWINDOW);
            auto batch = BeginDeferWindowPos(2);
            if (batch)
                batch = DeferWindowPos(batch, settingsButton_, nullptr, 0, 0, 0, 0, flags);
            if (batch)
                batch = DeferWindowPos(batch, close_, nullptr, 0, 0, 0, 0, flags);
            if (!batch || !EndDeferWindowPos(batch))
            {
                ShowWindow(settingsButton_, native ? SW_SHOWNA : SW_HIDE);
                ShowWindow(close_, native ? SW_SHOWNA : SW_HIDE);
            }
            const auto hit = native ? HeaderHit() : nullptr;
            headerHoveredButton_ = hit == settingsButton_ || hit == close_ ? hit : nullptr;
            // Finish the parent/child handoff in the same update as the final animation frame.
            RedrawWindow(window_, &headerBounds_, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            return;
        }
        InvalidateRect(window_, &headerBounds_, FALSE);
    }

    void SyncHeaderRefresh()
    {
        plugins_.ConfigureHeader(settings_, IsWindowVisible(window_) && !headerNativeButtons_);
        RefreshHeaderContent();
    }

    void RefreshHeaderContent()
    {
        KillTimer(window_, statusRefreshTimer);
        HeaderFrame next{};
        if (const auto delay = plugins_.ReadHeader(next))
            SetTimer(window_, statusRefreshTimer, delay, nullptr);
        if (std::ranges::equal(headerFrame_.rows, next.rows, [](const HeaderRow& a, const HeaderRow& b) {
                return a.progress == b.progress && wcscmp(a.label, b.label) == 0 && wcscmp(a.value, b.value) == 0;
            }))
            return;
        headerFrame_ = next;
        InvalidateRect(window_, &headerBounds_, FALSE);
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
        const RECT search{ 0, 0, client.right, std::min<LONG>(client.bottom, Dip(searchHeight + 4)) };
        const int saved = SaveDC(dc);
        SelectObject(dc, GetStockObject(DC_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        RECT statusDamage{};
        const bool paintStatus = !headerNativeButtons_ && IntersectRect(&statusDamage, &paint.rcPaint, &headerBounds_);
        const bool bufferedStatus = paintStatus && PaintBufferedHeader(dc, client.right);
        if (bufferedStatus)
            ExcludeClipRect(dc, headerBounds_.left, headerBounds_.top, headerBounds_.right, headerBounds_.bottom);
        FillRect(dc, &client, BackgroundBrush());
        FillRect(dc, &search, inputBrush_.get());
        if (paintStatus && !bufferedStatus)
            PaintHeaderContent(dc, headerBounds_, client.right);
        {
            Gdiplus::Graphics graphics(dc);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            const float scale = static_cast<float>(Dip(96)) / 96.f;
            graphics.ScaleTransform(scale, scale);
            Gdiplus::Pen pen(Drawing::Color(palette_.accent), 2.f);
            pen.SetEndCap(Gdiplus::LineCapRound);
            graphics.DrawEllipse(&pen, 24.f, 24.f, 13.f, 13.f);
            graphics.DrawLine(&pen, 35.5f, 35.5f, 41.f, 41.f);
        }

        if (expanded_)
        {
            SetDCPenColor(dc, palette_.divider);
            MoveToEx(dc, Dip(12), Dip(searchHeight + 4), nullptr);
            LineTo(dc, client.right - Dip(12), Dip(searchHeight + 4));
        }
        RestoreDC(dc, saved);
        EndPaint(window_, &paint);
    }

    RECT HeaderButtonBounds(LONG right, bool settings) const
    {
        const LONG x = right - Dip(settings ? 73 : 41);
        return { x, Dip(17), x + Dip(30), Dip(17) + Dip(30) };
    }

    void PaintHeaderContent(HDC dc, const RECT& bounds, LONG right) const
    {
        FillRect(dc, &bounds, inputBrush_.get());
        const auto background = backdrop_ ? RGB(0, 0, 0) : palette_.input;
        DrawHeaderStatus(dc, bounds.left + Dip(8), right - Dip(17), static_cast<int>(GetDpiForWindow(window_)),
            static_cast<BYTE>(255 - headerOpacity_), background, palette_, headerFrame_);
        if (headerOpacity_)
        {
            POINT pointer{};
            const bool pointing = GetCursorPos(&pointer) && ScreenToClient(window_, &pointer);
            pointer.x += bounds.left - headerBounds_.left;
            for (const bool settings : { true, false })
            {
                const auto button = HeaderButtonBounds(right, settings);
                DrawHeaderControl(dc, button, settings, headerOpacity_, pointing && PtInRect(&button, pointer));
            }
        }
    }

    bool PaintBufferedHeader(HDC destination, LONG right) const
    {
        const auto& bounds = headerBounds_;
        const int width = bounds.right - bounds.left;
        if (width <= 0 || bounds.bottom <= bounds.top)
            return false;
        const auto memory = CreateCompatibleDC(destination);
        if (!memory)
            return false;
        const auto bitmap = CreateCompatibleBitmap(destination, width, bounds.bottom);
        const auto previous = bitmap ? SelectObject(memory, bitmap) : nullptr;
        bool success = false;
        if (previous)
        {
            const RECT local{ 0, bounds.top, width, bounds.bottom };
            PaintHeaderContent(memory, local, right - bounds.left);
            success = BitBlt(destination, bounds.left, bounds.top, width, bounds.bottom - bounds.top,
                memory, 0, bounds.top, SRCCOPY) != FALSE;
            SelectObject(memory, previous);
        }
        if (bitmap)
            DeleteObject(bitmap);
        DeleteDC(memory);
        return success;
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
        const auto& result = displayed_.items[index];
        const bool command = result.action == PluginAction::Invoke && !result.plugin;
        if (command)
        {
            const int size = Dip(26);
            const int top = (row.top + row.bottom - size) / 2;
            RECT badge{ row.left, top, row.left + size, top + size };
            const auto fill = Drawing::Mix(selected ? palette_.selection : palette_.results, palette_.text, 10);
            Drawing::RoundedRect(dc, badge, fill, fill, Dip(8));
            const auto font = CreateFontW(-Dip(15), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe MDL2 Assets");
            if (font)
            {
                const auto previous = SelectObject(dc, font);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, palette_.buttonText);
                const wchar_t* glyph = result.value == L"plugins" ? L"\uE74C" :
                    result.value.starts_with(L"theme:") ? L"\uE790" :
                    result.value == L"shutdown" ? L"\uE7E8" :
                    result.value == L"restart" ? L"\uE777" : L"\uE713";
                DrawTextW(dc, glyph, -1, &badge, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
                SelectObject(dc, previous);
                DeleteObject(font);
            }
            row.left += Dip(38);
        }
        else if (settings_.showIcons && result.action != PluginAction::Copy)
        {
            const int size = Dip(24);
            const int top = (row.top + row.bottom - size) / 2;
            ResultIcon shellIcon;
            if (!result.icon && result.shellIcon >= 0 && shellIcons_)
            {
                HICON extracted = nullptr;
                if (SUCCEEDED(shellIcons_->GetIcon(result.shellIcon, ILD_TRANSPARENT, &extracted)))
                    shellIcon.reset(extracted);
            }
            const auto icon = result.icon ? result.icon.get() : shellIcon ? shellIcon.get() :
                reinterpret_cast<HICON>(LoadImageW(nullptr, IDI_APPLICATION, IMAGE_ICON, size, size, LR_SHARED));
            if (!result.icon && !result.iconText.empty())
            {
                RECT mark{ row.left, top, row.left + size, top + size };
                Drawing::RoundedRect(dc, mark, result.iconColor, result.iconColor, Dip(9));
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, RGB(255, 255, 255));
                DrawTextW(dc, result.iconText.c_str(), -1, &mark, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            }
            else if (icon)
                DrawIconEx(dc, row.left, top, icon, size, size, 0, nullptr, DI_NORMAL);
            row.left += Dip(38);
        }
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, selected ? palette_.selectedText : palette_.text);
        const auto& name = ResultTitle(index);
        const int center = (row.top + row.bottom) / 2;
        RECT title{ row.left, result.subtitle.empty() ? row.top : center - Dip(19), row.right,
            result.subtitle.empty() ? row.bottom : center + Dip(3) };
        RECT subtitle{ row.left, center + Dip(2), row.right, center + Dip(19) };
        constexpr UINT textFlags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
        DrawTextW(dc, name.c_str(), -1, &title, textFlags);
        if (captionFont_)
            SelectObject(dc, captionFont_.get());
        SetTextColor(dc, palette_.subtitle);
        DrawTextW(dc, result.subtitle.c_str(), -1, &subtitle, result.action == PluginAction::OpenFile ?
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
        const bool pressed = (button.itemState & ODS_SELECTED) != 0;
        const bool keyboardFocus = headerKeyboardFocus_ && (button.itemState & ODS_FOCUS);
        FillRect(dc, &button.rcItem, inputBrush_.get());
        DrawHeaderControl(dc, button.rcItem, button.CtlID == settingsButtonId, 255,
            headerHoveredButton_ == button.hwndItem, pressed, keyboardFocus);
    }

    void DrawHeaderControl(HDC dc, const RECT& rect, bool settings, BYTE opacity, bool hover,
        bool pressed = false, bool keyboardFocus = false) const
    {
        RECT face = rect;
        InflateRect(&face, -Dip(1), -Dip(1));
        const auto background = backdrop_ ? RGB(0, 0, 0) : palette_.input;
        const auto fill = pressed ? palette_.buttonPressed : hover ? palette_.selection : background;
        if (pressed || hover || keyboardFocus)
            Drawing::RoundedRect(dc, face, Drawing::Mix(background, fill, MulDiv(opacity, 100, 255)),
                Drawing::Mix(background, keyboardFocus ? palette_.accent : palette_.divider,
                    MulDiv(opacity, 100, 255)), Dip(9));
        Gdiplus::Graphics graphics(dc);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const float scale = static_cast<float>(Dip(96)) / 96.f;
        graphics.ScaleTransform(scale, scale);
        DrawHeaderGlyph(graphics, static_cast<float>(rect.left + rect.right) / (2.f * scale),
            static_cast<float>(rect.top + rect.bottom) / (2.f * scale), settings, opacity);
    }

    void DrawHeaderGlyph(Gdiplus::Graphics& graphics, float x, float y, bool settings, BYTE opacity) const
    {
        const auto state = graphics.Save();
        graphics.TranslateTransform(x, y);
        const auto color = palette_.buttonText;
        Gdiplus::Pen pen(Gdiplus::Color(opacity, GetRValue(color), GetGValue(color), GetBValue(color)), 1.7f);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        if (settings)
        {
            graphics.DrawLine(&pen, -7.f, -4.f, -3.f, -4.f);
            graphics.DrawLine(&pen, 2.f, -4.f, 7.f, -4.f);
            graphics.DrawEllipse(&pen, -3.f, -6.5f, 5.f, 5.f);
            graphics.DrawLine(&pen, -7.f, 4.f, -1.f, 4.f);
            graphics.DrawLine(&pen, 4.f, 4.f, 7.f, 4.f);
            graphics.DrawEllipse(&pen, -1.f, 1.5f, 5.f, 5.f);
        }
        else
        {
            graphics.DrawLine(&pen, -4.5f, -4.5f, 4.5f, 4.5f);
            graphics.DrawLine(&pen, -4.5f, 4.5f, 4.5f, -4.5f);
        }
        graphics.Restore(state);
    }

    int PanelHeight() const
    {
        if (!expanded_)
            return Dip(searchHeight);
        const int rows = std::clamp(static_cast<int>(ResultCount()), 1, 8);
        return Dip(resultTop) + Dip(resultHeight) * rows + Dip(resultBottom);
    }

    RECT PlacementRect(const RECT& work, const LauncherPlacement& placement) const
    {
        const SIZE size{ std::min<LONG>(Dip(placement.width), work.right - work.left),
            std::min<LONG>(PanelHeight(), work.bottom - work.top) };
        return PlaceLauncher(work, size, Dip(searchHeight), Dip(12), placement);
    }

    void ResizeToQuery()
    {
        if (moving_)
            return;
        MONITORINFO monitor{ sizeof(monitor) };
        if (GetMonitorInfoW(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &monitor))
        {
            const auto rect = PlacementRect(monitor.rcWork, placement_);
            SetWindowPos(window_, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                SWP_NOACTIVATE | SWP_NOZORDER);
        }
    }

    void PreviewPlacement(const RECT& proposed)
    {
        MONITORINFO monitor{ sizeof(monitor) };
        if (!GetMonitorInfoW(MonitorFromRect(&proposed, MONITOR_DEFAULTTONEAREST), &monitor))
            return;
        pendingAnchor_ = NearestLauncherAnchor(monitor.rcWork, proposed, Dip(searchHeight), Dip(12), Dip(32));
        if (pendingAnchor_ < 0)
        {
            if (placementPreview_)
                ShowWindow(placementPreview_, SW_HIDE);
            return;
        }
        if (!placementPreview_)
        {
            WNDCLASSW preview{};
            preview.lpfnWndProc = DefWindowProcW;
            preview.hInstance = GetModuleHandleW(nullptr);
            preview.lpszClassName = L"ShiroLauncher.SnapPreview";
            preview.hbrBackground = GetSysColorBrush(COLOR_HIGHLIGHT);
            if (!RegisterClassW(&preview) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
                return;
            placementPreview_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                preview.lpszClassName, nullptr, WS_POPUP, 0, 0, 0, 0, window_, nullptr, preview.hInstance, nullptr);
            if (!placementPreview_)
                return;
            SetLayeredWindowAttributes(placementPreview_, 0, 96, LWA_ALPHA);
        }
        auto preview = placement_;
        preview.anchor = pendingAnchor_;
        const auto bounds = PlacementRect(monitor.rcWork, preview);
        const int width = bounds.right - bounds.left;
        const int height = bounds.bottom - bounds.top;
        if (const auto region = CreateRoundRectRgn(0, 0, width, height, Dip(18), Dip(18)))
            if (!SetWindowRgn(placementPreview_, region, TRUE))
                DeleteObject(region);
        SetWindowPos(placementPreview_, HWND_TOP, bounds.left, bounds.top, width, height,
            SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }

    int PlacementHit(POINT cursor) const
    {
        RECT client{};
        GetClientRect(window_, &client);
        if (cursor.x < Dip(6))
            return HTLEFT;
        if (cursor.x >= client.right - Dip(6))
            return HTRIGHT;
        return cursor.y < Dip(16) || (cursor.y < Dip(searchHeight) && cursor.x < Dip(55)) ? HTCAPTION : HTCLIENT;
    }

    void MoveOrSize()
    {
        POINT cursor{};
        if (!GetCursorPos(&cursor))
            return;
        RECT bounds = dragOrigin_;
        const LONG dx = cursor.x - dragPointer_.x;
        const LONG dy = cursor.y - dragPointer_.y;
        if (dragged_)
        {
            OffsetRect(&bounds, dx, dy);
            PreviewPlacement(bounds);
        }
        else
        {
            MONITORINFO monitor{ sizeof(monitor) };
            if (!GetMonitorInfoW(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &monitor))
                return;
            const LONG available = dragEdge_ == HTLEFT ? bounds.right - monitor.rcWork.left : monitor.rcWork.right - bounds.left;
            const LONG maxWidth = std::max<LONG>(1, std::min<LONG>(Dip(LauncherPlacement::MaxWidth), available));
            const LONG width = std::clamp(bounds.right - bounds.left + (dragEdge_ == HTLEFT ? -dx : dx),
                std::min<LONG>(Dip(LauncherPlacement::MinWidth), maxWidth), maxWidth);
            if (dragEdge_ == HTLEFT)
                bounds.left = bounds.right - width;
            else
                bounds.right = bounds.left + width;
        }
        SetWindowPos(window_, nullptr, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
            SWP_NOACTIVATE | SWP_NOZORDER);
    }

    void FinishPlacement()
    {
        if (placementPreview_)
            ShowWindow(placementPreview_, SW_HIDE);
        moving_ = false;
        RECT bounds{};
        GetWindowRect(window_, &bounds);
        if (!EqualRect(&bounds, &dragOrigin_))
        {
            if (dragged_)
                placement_.anchor = pendingAnchor_;
            if (sized_)
                placement_.width = std::clamp(MulDiv(bounds.right - bounds.left, 96, GetDpiForWindow(window_)),
                    LauncherPlacement::MinWidth, LauncherPlacement::MaxWidth);
            placement_.origin = { bounds.left, bounds.top };
            ResizeToQuery();
            GetWindowRect(window_, &bounds);
            placement_.origin = { bounds.left, bounds.top };
            SaveLauncherPlacement(placement_);
        }
        else
            ResizeToQuery();
        if (GetForegroundWindow() == window_)
            SetFocus(edit_);
    }

    void OpenPositionMenu(POINT anchor)
    {
        const auto lang = Language();
        const ResultMenuItem items[]{
            { 1, I18n::defaultPosition[lang], L'\uE777' },
            { 2, I18n::topLeft[lang], L'\uE91D', true }, { 3, I18n::topCenter[lang], L'\uE96D' },
            { 4, I18n::topRight[lang], L'\uE91D' }, { 5, I18n::middleLeft[lang], L'\uE76B' },
            { 6, I18n::centerPosition[lang], L'\uE73E' }, { 7, I18n::middleRight[lang], L'\uE76C' },
            { 8, I18n::bottomLeft[lang], L'\uE91D' }, { 9, I18n::bottomCenter[lang], L'\uE96E' },
            { 10, I18n::bottomRight[lang], L'\uE91D' }
        };
        modal_ = true;
        const auto choice = ShowResultMenu(window_, anchor, items, palette_, { .topmost = true });
        modal_ = false;
        if (choice)
        {
            placement_.anchor = choice == 1 ? LauncherPlacement::Default : static_cast<int>(choice) - 2;
            POINT cursor{};
            GetCursorPos(&cursor);
            placement_.origin = cursor;
            SaveLauncherPlacement(placement_);
            Show();
        }
        else if (IsWindowVisible(window_))
        {
            SetForegroundWindow(window_);
            SetFocus(edit_);
        }
    }

    void Show()
    {
        POINT cursor{};
        GetCursorPos(&cursor);
        MONITORINFO monitor{ sizeof(monitor) };
        const auto point = placement_.anchor == LauncherPlacement::Default ? cursor : placement_.origin;
        const auto display = MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST);
        if (GetMonitorInfoW(display, &monitor))
        {
            const auto& work = monitor.rcWork;
            // Move to the intended display while hidden so per-monitor DPI is current.
            if (display != MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST))
                SetWindowPos(window_, nullptr, work.left, work.top, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
            const auto rect = PlacementRect(work, placement_);
            SetWindowPos(window_, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                SWP_NOACTIVATE | SWP_NOZORDER);
        }
        SetWindowPos(window_, nullptr, 0, 0, 0, 0,
            SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
        SetForegroundWindow(window_);
        if (GetForegroundWindow() == window_)
            SetFocus(edit_);
        RefreshHeaderTarget(GetFocus(), true);
        SyncHeaderRefresh();
        if (expanded_ && displayed_.items.empty())
            UpdateResults();
    }

    void Hide()
    {
        if (IsWindowVisible(window_))
        {
            if (moving_ && GetCapture() == window_)
                ReleaseCapture();
            CancelQuery();
            ShowWindow(window_, SW_HIDE);
            RefreshHeaderTarget(nullptr, true);
            SyncHeaderRefresh();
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
        enum TrayAction : UINT { Search = 1, SettingsDialog, Quit, Position };
        const auto language = Language();
        const ResultMenuItem items[]{
            { Search, I18n::traySearch[language], L'\uE721' },
            { SettingsDialog, I18n::traySettings[language], L'\uE713' },
            { Position, I18n::windowPosition[language], L'\uE76F' },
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
        else if (action == Position)
            OpenPositionMenu(anchor);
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
            RefreshHeaderTarget(nullptr, true);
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
            return HTCLIENT;
        case WM_SETCURSOR:
        {
            POINT cursor{};
            GetCursorPos(&cursor);
            ScreenToClient(window_, &cursor);
            const int hit = moving_ ? dragEdge_ : PlacementHit(cursor);
            if (hit == HTLEFT || hit == HTRIGHT)
            {
                SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                return TRUE;
            }
            break;
        }
        case WM_RBUTTONUP:
        {
            POINT point{ GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
            if (PlacementHit(point) == HTCAPTION)
            {
                ClientToScreen(window_, &point);
                OpenPositionMenu(point);
                return 0;
            }
            break;
        }
        case WM_NCRBUTTONUP:
            if (wparam == HTCAPTION)
            {
                OpenPositionMenu({ GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) });
                return 0;
            }
            break;
        case WM_LBUTTONDOWN:
        {
            dragPointer_ = { GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
            dragEdge_ = PlacementHit(dragPointer_);
            if (dragEdge_ == HTCLIENT)
                break;
            ClientToScreen(window_, &dragPointer_);
            GetWindowRect(window_, &dragOrigin_);
            dragged_ = dragEdge_ == HTCAPTION;
            sized_ = !dragged_;
            pendingAnchor_ = LauncherPlacement::Free;
            moving_ = true;
            SetCapture(window_);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (moving_ && (wparam & MK_LBUTTON))
                MoveOrSize();
            else
                TrackHeaderPointer(window_, message);
            break;
        case WM_MOUSELEAVE:
            TrackHeaderPointer(window_, message);
            break;
        case WM_LBUTTONUP:
            if (moving_)
                ReleaseCapture();
            break;
        case WM_CAPTURECHANGED:
            if (moving_)
                FinishPlacement();
            return 0;
        case WM_PAINT:
            Paint();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SETTINGCHANGE:
            RefreshHeaderTarget(GetFocus(), true);
            [[fallthrough]];
        case WM_SYSCOLORCHANGE:
        case WM_DWMCOMPOSITIONCHANGED:
            ApplyPalette();
            break;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC:
        {
            const auto dc = reinterpret_cast<HDC>(wparam);
            const bool input = message == WM_CTLCOLOREDIT;
            SetTextColor(dc, input ? palette_.searchText : palette_.emptyText);
            SetBkColor(dc, backdrop_ ? RGB(0, 0, 0) : input ? palette_.input : palette_.background);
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
        case WM_KEYDOWN:
            if (wparam == VK_ESCAPE && !modal_)
            {
                Hide();
                return 0;
            }
            break;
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
        case WM_COMMAND:
            if (LOWORD(wparam) == settingsButtonId && reinterpret_cast<HWND>(lparam) == settingsButton_)
            {
                OpenSettings();
                return 0;
            }
            if (LOWORD(wparam) == closeButtonId && reinterpret_cast<HWND>(lparam) == close_)
            {
                Hide();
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
        case WM_TIMER:
            if (wparam == queryTimer)
                StartQuery();
            else if (wparam == SettingsMotion::Timer && headerMotion_.Active())
            {
                headerMotion_.Tick();
                UpdateHeaderFrame();
                if (!headerMotion_.Active())
                    SyncHeaderRefresh();
            }
            else if (wparam == statusRefreshTimer)
                RefreshHeaderContent();
            return 0;
        case WM_TIMECHANGE:
            SyncHeaderRefresh();
            return 0;
        case commandReady:
        {
            auto& worker = *reinterpret_cast<QueryWorker*>(lparam);
            worker.thread.join();
            if (wparam == queryGeneration_ && IsWindowVisible(window_))
            {
                queryRunning_ = false;
                displayed_ = std::move(worker.pending);
                RefreshRows();
            }
            worker.pending = {};
            StartQuery();
            return 0;
        }
        case WM_HOTKEY:
            if (wparam == static_cast<WPARAM>(hotkeyId_) && !modal_)
            {
                if (IsWindowVisible(window_) && GetForegroundWindow() == window_)
                    Hide();
                else
                    Show();
            }
            return 0;
        case WM_DESTROY:
            headerMotion_.Stop();
            plugins_.SuspendHeader();
            KillTimer(window_, statusRefreshTimer);
            if (IsWindow(settingsDialog_))
                DestroyWindow(settingsDialog_);
            {
                NOTIFYICONDATAW icon{ sizeof(icon) };
                icon.hWnd = window_;
                icon.uID = trayId;
                Shell_NotifyIconW(NIM_DELETE, &icon);
            }
            CancelQuery();
            for (auto& [id, worker] : workers_)
                if (worker.thread.joinable())
                    worker.thread.join();
            UnregisterHotKey(window_, hotkeyId_);
            placementPreview_ = nullptr;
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
    HWND settingsDialog_{};
    ThemedScrollbar resultScrollbar_;
    HWND placementPreview_{};
    LauncherPlacement placement_ = LoadLauncherPlacement();
    RECT dragOrigin_{};
    POINT dragPointer_{};
    int dragEdge_ = HTCLIENT;
    int pendingAnchor_ = LauncherPlacement::Free;
    bool moving_{}, dragged_{}, sized_{};
    bool backdrop_{};
    RECT headerBounds_{};
    SettingsMotion headerMotion_;
    HeaderFrame headerFrame_{};
    HWND headerPointerTracked_{};
    HWND headerHoveredButton_{};
    bool headerKeyboardFocus_{};
    BYTE headerOpacity_ = 255;
    bool headerButtons_ = true;
    bool headerNativeButtons_ = true;
    Font font_{ nullptr, DeleteObject };
    Font inputFont_{ nullptr, DeleteObject };
    Font captionFont_{ nullptr, DeleteObject };
    Brush backgroundBrush_{ nullptr, DeleteObject };
    Brush inputBrush_{ nullptr, DeleteObject };
    Brush resultsBrush_{ nullptr, DeleteObject };
    ImageList rowHeight_{ nullptr, ImageList_Destroy };
    Settings settings_ = LoadSettings();
    UINT taskbarCreated_{};
    ResultIcon trayIcon_;
    int hotkeyId_ = 1;
    bool hotkeyRegistered_ = false;
    Palette palette_ = LauncherPalette(settings_.theme);
    LaunchToast toast_;
    int fontDpi_{};
    bool composing_{};
    bool expanded_{};
    bool modal_{};
    PluginHost plugins_;
    Microsoft::WRL::ComPtr<IImageList> shellIcons_;
    const PluginDescriptor* selected_{};
    std::wstring query_;
    WPARAM queryGeneration_{};
    ULONGLONG queryDue_{};
    bool queued_{};
    bool queryRunning_{};
    PluginResults displayed_;
    std::map<const PluginDescriptor*, QueryWorker> workers_;
};
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int)
{
    // Electron-based host tools may set this. If the launcher inherits it, launched
    // Electron apps run as Node and exit without showing a window.
    SetEnvironmentVariableW(L"ELECTRON_RUN_AS_NODE", nullptr);
    const ComApartment apartment;
    if (!apartment.Succeeded())
        return 1;
    const Drawing::Session drawing;
    const auto command = Trim(commandLine);
    if (command.starts_with(pluginWindowArgument))
        return PluginHost{}.RunWindow(instance, command.substr(pluginWindowArgument.size()), LoadSettings());
    RepairLauncherStartup();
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
        launcher.WarmPlugins();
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
        if (launcher.HandleSettingsInput(message))
            continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return message.message == WM_QUIT ? static_cast<int>(message.wParam) : 1;
}
