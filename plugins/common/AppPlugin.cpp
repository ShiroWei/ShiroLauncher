#include "WindowsApps.h"
#include "Strings.h"
#include <shobjidl.h>
#include <wrl/client.h>

namespace
{
#ifdef SHIRO_PACKAGED
constexpr bool packaged = true;
BOOL WINAPI Invoke(const wchar_t* id, HWND)
{
    Microsoft::WRL::ComPtr<IApplicationActivationManager> manager;
    if (FAILED(CoCreateInstance(CLSID_ApplicationActivationManager, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&manager))))
        return FALSE;
    CoAllowSetForegroundWindow(manager.Get(), nullptr);
    DWORD pid = 0;
    return SUCCEEDED(manager->ActivateApplication(id, nullptr, AO_NONE, &pid));
}
#else
constexpr bool packaged = false;
#endif

std::vector<WindowsApp> apps;
bool indexed = false;

void WINAPI Query(const PluginQuery* query)
{
    const PluginStop stop{ *query };
    if (!indexed)
    {
        auto entries = IndexWindowsApps(stop, packaged);
        if (stop.stop_requested())
            return;
        apps = std::move(entries);
        indexed = true;
    }
    if (!*query->text)
        return;
    const auto language = static_cast<I18n::Language>(query->language);
    for (const auto [index, rank] : SearchWindowsApps(apps, query->text))
    {
        if (stop.stop_requested())
            break;
        const auto& app = apps[index];
        const auto shell = packaged ? L"shell:AppsFolder\\" + app.appId : app.shortcut.native();
        const PluginItem item{ app.name.c_str(), (packaged ? I18n::packagedApp : I18n::application)[language],
            packaged ? app.appId.c_str() : app.shortcut.c_str(),
            packaged ? PluginAction::Invoke : PluginAction::OpenShortcut, nullptr, shell.c_str(), nullptr, rank };
        query->emit(query->context, &item);
    }
}

const PluginDescriptor plugin{ pluginApiVersion,
#ifdef SHIRO_PACKAGED
    L"packaged-apps", { L"Packaged apps", L"打包应用", L"封裝應用程式", L"パッケージアプリ", L"패키지 앱" },
#else
    L"applications", { L"Desktop apps", L"桌面应用", L"桌面應用程式", L"デスクトップアプリ", L"데스크톱 앱" },
#endif
    L"1.0", L"ShiroLauncher", L"2026-12-25", L"", 0, Query
#ifdef SHIRO_PACKAGED
    , Invoke
#endif
};
}

extern "C" __declspec(dllexport) const PluginDescriptor* WINAPI ShiroGetPluginV1() { return &plugin; }
