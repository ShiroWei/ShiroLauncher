#pragma once

#include <windows.h>

// Optional export ShiroGetHeaderProviderV1. All calls occur on the launcher UI thread.
// Providers own their sampling threads and return immediately from configure and read.
struct HeaderProviderOptions
{
    unsigned language; // Same language indices as PluginQuery.
    const void* context;
    BOOL (WINAPI* boolean)(const void*, const wchar_t* key, BOOL fallback);
};

struct HeaderRow
{
    wchar_t label[32]{}; // Optional. An unlabeled primary value gets larger type.
    wchar_t value[64]{};
    int progress = -1;  // -1 hides the bar, 0–100 displays a percentage.
};

struct HeaderFrame
{
    HeaderRow rows[2];
};

struct HeaderProvider
{
    // nullptr suspends the provider. Copy options during the call. Repeated calls are allowed.
    void (WINAPI* configure)(const HeaderProviderOptions*);
    UINT (WINAPI* read)(HeaderFrame*); // Milliseconds until the next read, or 0 for static data.
    void (WINAPI* shutdown)();        // Release workers and resources before the DLL unloads.
};

using GetHeaderProvider = const HeaderProvider* (WINAPI*)();

// Optional export ShiroConfigureHeaderBackgroundV1 replaces configure when available.
// A selected provider receives a visibility hint. nullptr means it was deselected or disabled.
using ConfigureHeaderBackground = void (WINAPI*)(const HeaderProviderOptions*, BOOL visible);
