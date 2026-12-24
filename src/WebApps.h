#pragma once

#include "Settings.h"

#include <memory>
#include <string_view>

struct WebApp
{
    const wchar_t* id;
    const wchar_t* name;
    const wchar_t* url;
    const wchar_t* keyword;
    const wchar_t* initials;
    COLORREF accent;
};

inline constexpr WebApp webApps[]{
    { L"chatgpt", L"ChatGPT", L"https://chatgpt.com/", L"openai", L"G", RGB(68, 115, 105) },
    { L"claude", L"Claude", L"https://claude.ai/", L"anthropic", L"C", RGB(175, 94, 62) },
    { L"gemini", L"Google Gemini", L"https://gemini.google.com/", L"gemini", L"G", RGB(78, 98, 177) },
    { L"deepseek", L"DeepSeek", L"https://chat.deepseek.com/", L"deepseek", L"D", RGB(76, 102, 187) },
    { L"doubao", L"豆包", L"https://www.doubao.com/chat/", L"doubao", L"豆", RGB(89, 91, 178) },
    { L"qwen", L"Qwen / 通义千问", L"https://qwenlm.ai/", L"qwen", L"Q", RGB(113, 78, 177) },
    { L"kimi", L"Kimi", L"https://kimi.moonshot.cn/", L"moonshot", L"K", RGB(66, 107, 167) },
    { L"yuanbao", L"腾讯元宝", L"https://yuanbao.tencent.com/chat", L"yuanbao", L"元", RGB(52, 126, 105) },
    { L"todo", L"Microsoft To Do", L"https://to-do.live.com/tasks/?app", L"todo", L"T", RGB(50, 110, 183) },
    { L"onenote", L"Microsoft OneNote", L"https://onenote.cloud.microsoft/", L"onenote", L"N", RGB(132, 76, 161) },
    { L"monkeytype", L"Monkeytype", L"https://monkeytype.com/", L"monkeytype", L"M", RGB(143, 104, 36) },
    { L"keybr", L"Keybr", L"https://www.keybr.com/", L"keybr", L"K", RGB(43, 123, 106) }
};

struct DeleteWebIcon
{
    void operator()(HICON value) const { DestroyIcon(value); }
};
using WebIcon = std::unique_ptr<std::remove_pointer_t<HICON>, DeleteWebIcon>;

inline constexpr std::wstring_view webAppArgument = L"--web-app=";
WebIcon LoadWebAppIcon(const WebApp& app);
bool StartWebApp(const WebApp& app);
int RunWebApp(HINSTANCE instance, const WebApp& app, const Settings& settings);
