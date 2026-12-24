#pragma once

#include "Settings.h"

#include <string_view>

struct WebApp
{
    const wchar_t* id;
    const wchar_t* name;
    const wchar_t* url;
};

inline constexpr WebApp webApps[]{
    { L"todo", L"Microsoft To Do", L"https://to-do.live.com/tasks/?app" },
    { L"onenote", L"Microsoft OneNote", L"https://onenote.cloud.microsoft/" },
    { L"monkeytype", L"Monkeytype", L"https://monkeytype.com/" },
    { L"keybr", L"Keybr", L"https://www.keybr.com/" }
};

inline constexpr std::wstring_view webAppArgument = L"--web-app=";
bool StartWebApp(const WebApp& app);
int RunWebApp(HINSTANCE instance, const WebApp& app, const Settings& settings);
