#pragma once

#include <windows.h>

constexpr unsigned pluginApiVersion = 1;

enum class PluginAction : unsigned { Copy, OpenFile, OpenShortcut, Invoke, RunInWindow };

struct PluginItem
{
    const wchar_t* title;
    const wchar_t* subtitle;
    const wchar_t* value;
    PluginAction action;
    const wchar_t* copyText = nullptr;
    const wchar_t* shellIcon = nullptr;
    HICON icon = nullptr; // Borrowed until the emit callback returns.
    unsigned rank = 0;   // Lower values sort first.
    const wchar_t* iconText = nullptr;
    COLORREF iconColor = 0;
};

struct PluginQuery
{
    const wchar_t* text;
    unsigned language;
    BOOL showIcons;
    const wchar_t* credential; // Optional credential configured for this plugin.
    void* context;
    BOOL (WINAPI* cancelled)(void*);
    void (WINAPI* emit)(void*, const PluginItem*);
    void (WINAPI* status)(void*, const wchar_t*);
};

struct PluginStop
{
    const PluginQuery& query;
    bool stop_requested() const { return query.cancelled(query.context) != FALSE; }
};

struct PluginWindowStyle
{
    BOOL dark;
    COLORREF background, input, line, text, divider, subtitle, selection;
};

struct PluginDescriptor
{
    unsigned apiVersion;
    const wchar_t* id;
    const wchar_t* name[5];
    const wchar_t* version;
    const wchar_t* author;
    const wchar_t* date;
    const wchar_t* prefix; // Empty for ordinary searches. Includes any required space.
    UINT delayMs;
    void (WINAPI* query)(const PluginQuery*);
    BOOL (WINAPI* invoke)(const wchar_t*, HWND) = nullptr;
    int (WINAPI* runWindow)(const wchar_t*, HINSTANCE, unsigned, const PluginWindowStyle*) = nullptr;
    const wchar_t* credentialLabel = nullptr;

};

using GetPluginDescriptor = const PluginDescriptor* (WINAPI*)();
