#include "WebApps.h"
#include "Drawing.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winhttp.h>
#include <wrl.h>
#include <WebView2.h>

#include <algorithm>
#include <fstream>
#include <memory>

namespace
{
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

constexpr wchar_t webWindowClass[] = L"ShiroLauncher.WebApp";
constexpr int backButton = 1;
constexpr int refreshButton = 2;
constexpr int browserButton = 3;
constexpr ULONG iconLimit = 128 * 1024;

std::filesystem::path WebDataFolder()
{
    PWSTR raw = nullptr;
    const HRESULT status = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, CoTaskMemFree);
    return SUCCEEDED(status) && path ? std::filesystem::path(path.get()) / L"ShiroLauncher" : std::filesystem::path{};
}

std::filesystem::path IconFile(const WebApp& app)
{
    const auto base = WebDataFolder();
    return base.empty() ? base : base / L"WebIcons" / (std::wstring(app.id) + L".png");
}

std::wstring HostName(const wchar_t* url)
{
    URL_COMPONENTSW parts{ sizeof(parts) };
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url, 0, 0, &parts) || !parts.lpszHostName || !parts.dwHostNameLength)
        return {};
    return { parts.lpszHostName, parts.dwHostNameLength };
}

struct WebWindow
{
    const WebApp& app;
    I18n::Language language;
    Palette palette;
    HWND window{};
    ComPtr<ICoreWebView2Controller> view;
    ComPtr<ICoreWebView2> page;
    HWND back{};
    HWND refresh{};
    HWND browser{};
    std::wstring location;
    std::wstring url;
    WebIcon favicon;
    unsigned faviconVersion{};

    int Dip(int value) const
    {
        return MulDiv(value, GetDpiForWindow(window), 96);
    }

    void Fit() const
    {
        RECT client{};
        GetClientRect(window, &client);
        const int button = Dip(32);
        const int bar = Dip(44);
        MoveWindow(back, Dip(8), Dip(6), button, button, TRUE);
        MoveWindow(refresh, Dip(44), Dip(6), button, button, TRUE);
        MoveWindow(browser, std::max(0L, client.right - Dip(40)), Dip(6), button, button, TRUE);
        client.top = std::min(static_cast<LONG>(bar), client.bottom);
        if (view)
            view->put_Bounds(client);
        InvalidateRect(window, nullptr, FALSE);
    }

    void UpdateLocation()
    {
        PWSTR raw = nullptr;
        if (page && SUCCEEDED(page->get_Source(&raw)))
        {
            const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> source(raw, CoTaskMemFree);
            if (source && std::wstring_view(source.get()).starts_with(L"https://"))
            {
                url = source.get();
                location = HostName(url.c_str());
                InvalidateRect(window, nullptr, FALSE);
            }
        }
        BOOL canGoBack = FALSE;
        if (page)
            page->get_CanGoBack(&canGoBack);
        EnableWindow(back, canGoBack);
    }

    void SetIcon(WebIcon icon)
    {
        if (!icon)
            return;
        SendMessageW(window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon.get()));
        SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon.get()));
        favicon = std::move(icon);
    }

    void ObserveFavicon(ICoreWebView2* sender, std::weak_ptr<WebWindow> weak)
    {
        // Cache the app origin's badge, not an identity provider's favicon after a redirect.
        if (location != HostName(app.url))
            return;
        ComPtr<ICoreWebView2_15> modern;
        if (FAILED(sender->QueryInterface(IID_PPV_ARGS(&modern))))
            return;
        const auto version = ++faviconVersion;
        modern->GetFavicon(COREWEBVIEW2_FAVICON_IMAGE_FORMAT_PNG,
            Callback<ICoreWebView2GetFaviconCompletedHandler>(
                [weak, version](HRESULT status, IStream* stream) -> HRESULT {
                    if (const auto state = weak.lock(); state && state->window && SUCCEEDED(status) && stream &&
                        version == state->faviconVersion && state->location == HostName(state->app.url))
                        state->SaveFavicon(stream);
                    return S_OK;
                }).Get());
    }

    void SaveFavicon(IStream* stream)
    {
        const auto path = IconFile(app);
        STATSTG stat{};
        if (path.empty() || FAILED(stream->Stat(&stat, STATFLAG_NONAME)) ||
            stat.cbSize.QuadPart == 0 || stat.cbSize.QuadPart > iconLimit)
            return;
        std::vector<char> bytes(static_cast<std::size_t>(stat.cbSize.QuadPart));
        const auto size = static_cast<ULONG>(bytes.size());
        ULONG read = 0;
        if (FAILED(stream->Read(bytes.data(), size, &read)) || read != size)
            return;
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error)
            return;
        auto temporary = path;
        temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        output.close();
        if (output && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
            SetIcon(LoadWebAppIcon(app));
        else
            std::filesystem::remove(temporary, error);
    }

    void PaintBar() const
    {
        PAINTSTRUCT paint{};
        const HDC dc = BeginPaint(window, &paint);
        RECT client{};
        GetClientRect(window, &client);
        SetDCBrushColor(dc, palette.background);
        FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        RECT chip{ Dip(84), Dip(7), std::max(Dip(84), static_cast<int>(client.right) - Dip(48)), Dip(37) };
        Drawing::RoundedRect(dc, chip, palette.input, palette.line, Dip(12));
        chip.left += Dip(13);
        chip.right -= Dip(10);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, palette.text);
        SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
        DrawTextW(dc, location.c_str(), -1, &chip, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        const RECT divider{ 0, Dip(43), client.right, Dip(44) };
        SetDCBrushColor(dc, palette.divider);
        FillRect(dc, &divider, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        EndPaint(window, &paint);
    }

    void PaintButton(const DRAWITEMSTRUCT& item) const
    {
        const HDC dc = item.hDC;
        RECT area = item.rcItem;
        SetDCBrushColor(dc, palette.background);
        FillRect(dc, &area, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        if (item.itemState & (ODS_SELECTED | ODS_FOCUS | ODS_HOTLIGHT))
            Drawing::RoundedRect(dc, area, palette.selection, palette.line, Dip(10));
        const int saved = SaveDC(dc);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, (item.itemState & ODS_DISABLED) ? palette.subtitle : palette.text);
        SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
        DrawTextW(dc, item.CtlID == backButton ? L"←" : item.CtlID == refreshButton ? L"↻" : L"↗",
            1, &area, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        RestoreDC(dc, saved);
    }

    void Fail() const
    {
        if (MessageBoxW(window, I18n::webViewFailed[language], app.name, MB_YESNO | MB_ICONWARNING) == IDYES)
            ShellExecuteW(window, L"open", app.url, nullptr, nullptr, SW_SHOWNORMAL);
        if (window)
            DestroyWindow(window);
    }

    bool Attach(ICoreWebView2Controller* controller, std::weak_ptr<WebWindow> weak)
    {
        view = controller;
        if (FAILED(view->get_CoreWebView2(&page)) || !page)
            return false;
        ComPtr<ICoreWebView2Settings> preferences;
        if (FAILED(page->get_Settings(&preferences)) ||
            FAILED(preferences->put_AreHostObjectsAllowed(FALSE)) ||
            FAILED(preferences->put_IsWebMessageEnabled(FALSE)))
            return false;
        EventRegistrationToken token{};
        if (FAILED(page->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                PWSTR raw = nullptr;
                const auto result = args->get_Uri(&raw);
                const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> uri(raw, CoTaskMemFree);
                if (FAILED(result) || !uri || !std::wstring_view(uri.get()).starts_with(L"https://"))
                    args->put_Cancel(TRUE);
                return S_OK;
            }).Get(), &token)))
            return false;
        page->add_SourceChanged(Callback<ICoreWebView2SourceChangedEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
                if (const auto state = weak.lock(); state && state->window)
                    state->UpdateLocation();
                return S_OK;
            }).Get(), &token);
        ComPtr<ICoreWebView2_15> modern;
        if (SUCCEEDED(page.As(&modern)))
            modern->add_FaviconChanged(Callback<ICoreWebView2FaviconChangedEventHandler>(
                [weak](ICoreWebView2* sender, IUnknown*) -> HRESULT {
                    if (const auto state = weak.lock(); state && state->window)
                        state->ObserveFavicon(sender, weak);
                    return S_OK;
                }).Get(), &token);
        Fit();
        view->put_IsVisible(TRUE);
        return SUCCEEDED(page->Navigate(app.url));
    }
};

LRESULT CALLBACK WebWindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCCREATE)
    {
        const auto& create = *reinterpret_cast<const CREATESTRUCTW*>(lparam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create.lpCreateParams));
    }
    auto* state = reinterpret_cast<WebWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!state)
        return DefWindowProcW(window, message, wparam, lparam);

    switch (message)
    {
    case WM_PAINT:
        state->PaintBar();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DRAWITEM:
        state->PaintButton(*reinterpret_cast<const DRAWITEMSTRUCT*>(lparam));
        return TRUE;
    case WM_COMMAND:
        if (lparam && HIWORD(wparam) == BN_CLICKED)
        {
            switch (LOWORD(wparam))
            {
            case backButton:
                if (state->page)
                    state->page->GoBack();
                break;
            case refreshButton:
                if (state->page)
                    state->page->Reload();
                break;
            case browserButton:
                ShellExecuteW(window, L"open", state->url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                break;
            }
        }
        return 0;
    case WM_SIZE:
        if (state->view)
            state->view->put_IsVisible(wparam != SIZE_MINIMIZED);
        state->Fit();
        return 0;
    case WM_MOVE:
        if (state->view)
            state->view->NotifyParentWindowPositionChanged();
        return 0;
    case WM_DPICHANGED:
    {
        const auto& bounds = *reinterpret_cast<const RECT*>(lparam);
        SetWindowPos(window, nullptr, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_SETFOCUS:
        if (state->view)
            state->view->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        return 0;
    case WM_DESTROY:
        state->window = nullptr;
        if (state->view)
        {
            state->view->Close();
            state->view.Reset();
        }
        state->page.Reset();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
}

WebIcon LoadWebAppIcon(const WebApp& app)
{
    const auto path = IconFile(app);
    std::error_code error;
    if (path.empty() || std::filesystem::file_size(path, error) > iconLimit || error)
        return {};
    Gdiplus::Bitmap bitmap(path.c_str());
    if (bitmap.GetLastStatus() != Gdiplus::Ok || bitmap.GetWidth() > 256 || bitmap.GetHeight() > 256)
        return {};
    HICON icon = nullptr;
    if (bitmap.GetHICON(&icon) != Gdiplus::Ok)
        return {};
    return WebIcon(icon);
}

bool StartWebApp(const WebApp& app)
{
    wchar_t executable[32768]{};
    const auto length = GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
    if (!length || length >= std::size(executable))
        return false;
    std::wstring command = L"\"" + std::wstring(executable, length) + L"\" ";
    command += webAppArgument;
    command += app.id;
    STARTUPINFOW startup{ sizeof(startup) };
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

int RunWebApp(HINSTANCE instance, const WebApp& app, const Settings& settings)
{
    const auto state = std::make_shared<WebWindow>(WebWindow{ app, settings.language, LauncherPalette(settings.theme) });
    state->url = app.url;
    state->location = HostName(app.url);
    WNDCLASSW type{};
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    type.lpfnWndProc = WebWindowProc;
    type.lpszClassName = webWindowClass;
    if (!RegisterClassW(&type))
        return 1;
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO monitor{ sizeof(monitor) };
    if (!GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor))
        return 1;
    const auto& work = monitor.rcWork;
    // Create on the target monitor first so the initial size uses that monitor's DPI.
    state->window = CreateWindowExW(0, webWindowClass, app.name, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        work.left, work.top, 0, 0, nullptr, nullptr, instance, state.get());
    if (!state->window)
        return 1;
    const UINT dpi = GetDpiForWindow(state->window);
    const int width = std::min(MulDiv(1000, dpi, 96), static_cast<int>(work.right - work.left));
    const int height = std::min(MulDiv(700, dpi, 96), static_cast<int>(work.bottom - work.top));
    SetWindowPos(state->window, nullptr, work.left + (work.right - work.left - width) / 2,
        work.top + (work.bottom - work.top - height) / 2, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    const BOOL dark = state->palette.dark;
    DwmSetWindowAttribute(state->window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    const auto makeButton = [&](int id, const I18n::Text& text) {
        return CreateWindowExW(0, L"BUTTON", text[settings.language], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 0, 0, state->window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
    };
    state->back = makeButton(backButton, I18n::webBack);
    state->refresh = makeButton(refreshButton, I18n::webRefresh);
    state->browser = makeButton(browserButton, I18n::webExternal);
    EnableWindow(state->back, FALSE);
    state->Fit();
    state->SetIcon(LoadWebAppIcon(app));
    ShowWindow(state->window, SW_SHOW);

    const auto folder = WebDataFolder();
    if (folder.empty())
    {
        state->Fail();
        return 1;
    }
    const auto data = folder / L"WebView2";
    const auto status = CreateCoreWebView2EnvironmentWithOptions(nullptr, data.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [state](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                if (!state->window)
                    return S_OK;
                if (FAILED(result) || !environment || FAILED(environment->CreateCoreWebView2Controller(state->window,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [state](HRESULT ready, ICoreWebView2Controller* controller) -> HRESULT {
                            if (!state->window)
                            {
                                if (controller)
                                    controller->Close();
                            }
                            else if (FAILED(ready) || !controller || !state->Attach(controller, state))
                                state->Fail();
                            return S_OK;
                        }).Get())))
                    state->Fail();
                return S_OK;
            }).Get());
    if (FAILED(status))
    {
        state->Fail();
        return 1;
    }
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return message.message == WM_QUIT ? static_cast<int>(message.wParam) : 1;
}
