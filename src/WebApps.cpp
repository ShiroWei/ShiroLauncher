#include "WebApps.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wrl.h>
#include <WebView2.h>

#include <algorithm>
#include <memory>

namespace
{
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

constexpr wchar_t webWindowClass[] = L"ShiroLauncher.WebApp";

struct WebWindow
{
    const WebApp& app;
    I18n::Language language;
    HWND window{};
    ComPtr<ICoreWebView2Controller> view;

    void Fit() const
    {
        if (!view)
            return;
        RECT client{};
        GetClientRect(window, &client);
        view->put_Bounds(client);
    }

    void Fail() const
    {
        if (MessageBoxW(window, I18n::webViewFailed[language], app.name, MB_YESNO | MB_ICONWARNING) == IDYES)
            ShellExecuteW(window, L"open", app.url, nullptr, nullptr, SW_SHOWNORMAL);
        if (window)
            DestroyWindow(window);
    }

    bool Attach(ICoreWebView2Controller* controller)
    {
        view = controller;
        ComPtr<ICoreWebView2> web;
        if (FAILED(view->get_CoreWebView2(&web)) || !web)
            return false;
        ComPtr<ICoreWebView2Settings> preferences;
        if (FAILED(web->get_Settings(&preferences)) ||
            FAILED(preferences->put_AreHostObjectsAllowed(FALSE)) ||
            FAILED(preferences->put_IsWebMessageEnabled(FALSE)))
            return false;
        EventRegistrationToken token{};
        if (FAILED(web->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                PWSTR raw = nullptr;
                const auto result = args->get_Uri(&raw);
                const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> uri(raw, CoTaskMemFree);
                if (FAILED(result) || !uri || !std::wstring_view(uri.get()).starts_with(L"https://"))
                    args->put_Cancel(TRUE);
                return S_OK;
            }).Get(), &token)))
            return false;
        Fit();
        view->put_IsVisible(TRUE);
        return SUCCEEDED(web->Navigate(app.url));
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
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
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
    const auto state = std::make_shared<WebWindow>(WebWindow{ app, settings.language });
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
    const BOOL dark = LauncherPalette(settings.theme).dark;
    DwmSetWindowAttribute(state->window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    ShowWindow(state->window, SW_SHOW);

    PWSTR raw = nullptr;
    const HRESULT local = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &raw);
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> directory(raw, CoTaskMemFree);
    if (FAILED(local) || !directory)
    {
        state->Fail();
        return 1;
    }
    const auto data = std::filesystem::path(directory.get()) / L"ShiroLauncher" / L"WebView2";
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
                            else if (FAILED(ready) || !controller || !state->Attach(controller))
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
