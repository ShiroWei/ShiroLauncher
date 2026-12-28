#include "HeaderProviderApi.h"
#include "PluginApi.h"
#include "PerformanceSampler.h"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace
{
struct StatusOptions
{
    unsigned language{};
    bool performance{}, hour24{}, seconds{}, year{}, month{}, day{}, weekday{};
    std::array<Metric, 2> rows{ Metric::Cpu, Metric::Gpu };
    bool temperature{}, meters = true;
};

StatusOptions current;
PerformanceSampler sampler;

constexpr std::pair<const wchar_t*, Metric> metricOptions[]{
    { L"none", Metric::None }, { L"cpu", Metric::Cpu }, { L"cpu-clock", Metric::CpuClock },
    { L"memory", Metric::Memory }, { L"gpu", Metric::Gpu }, { L"gpu-temp", Metric::GpuTemperature },
    { L"gpu-clock", Metric::GpuClock }, { L"vram-clock", Metric::GpuMemoryClock },
    { L"vram", Metric::VideoMemory }, { L"gpu-fan", Metric::GpuFan }, { L"disk", Metric::Disk },
    { L"network", Metric::Network }, { L"battery", Metric::Battery }
};

Metric ReadMetric(const HeaderProviderOptions& options, std::wstring_view slot, Metric fallback)
{
    for (const auto& [key, metric] : metricOptions)
    {
        if (metric == Metric::None && slot == L"row1")
            continue;
        const auto option = std::wstring(slot) + L"-" + key;
        if (options.boolean(options.context, option.c_str(), FALSE))
            return metric;
    }
    return fallback;
}

void WINAPI ConfigureBackground(const HeaderProviderOptions* options, BOOL visible)
{
    if (!options)
    {
        sampler.Configure(0, false);
        return;
    }
    const auto enabled = [&](const wchar_t* key, BOOL fallback = FALSE) {
        return options->boolean(options->context, key, fallback) != FALSE;
    };
    current = {
        options->language, enabled(L"performance"), enabled(L"clock24Hour", TRUE), enabled(L"clockSeconds"),
        enabled(L"clockYear"), enabled(L"clockMonth", TRUE), enabled(L"clockDay", TRUE),
        enabled(L"clockWeekday", TRUE),
        { ReadMetric(*options, L"row1", Metric::Cpu), ReadMetric(*options, L"row2", Metric::Gpu) },
        enabled(L"gpuTemperature"), enabled(L"meters", TRUE)
    };
    MetricMask metrics = 0;
    if (current.performance && (visible || enabled(L"background", TRUE)))
    {
        for (const auto row : current.rows)
            if (row != Metric::None)
                metrics |= MetricBit(row);
        if (current.temperature && (metrics & MetricBit(Metric::Gpu)))
            metrics |= MetricBit(Metric::GpuTemperature);
    }
    sampler.Configure(metrics, visible != FALSE);
}

void WINAPI Configure(const HeaderProviderOptions* options) { ConfigureBackground(options, TRUE); }

std::wstring DatePattern(const StatusOptions& options)
{
    std::wstring pattern;
    const auto append = [&](std::wstring_view field, std::wstring_view separator = L" ") {
        if (!pattern.empty())
            pattern += separator;
        pattern += field;
    };
    if (options.language == 0)
    {
        if (options.weekday) append(L"ddd");
        if (options.month) append(L"MMM");
        if (options.day) append(L"d");
        if (options.year) append(L"yyyy", options.day ? L", " : L" ");
    }
    else if (options.language == 4)
    {
        if (options.year) append(L"yyyy'년'");
        if (options.month) append(L"M'월'");
        if (options.day) append(L"d'일'");
        if (options.weekday) append(L"ddd");
    }
    else
    {
        if (options.year) append(L"yyyy'年'", L"");
        if (options.month) append(L"M'月'", L"");
        if (options.day) append(L"d'日'", L"");
        if (options.weekday) append(L"ddd");
    }
    return pattern;
}

std::wstring Decimal(std::uint64_t value, std::uint64_t units)
{
    const auto tenths = (value % units) * 10 / units;
    return std::to_wstring(value / units) + (tenths ? L"." + std::to_wstring(tenths) : L"");
}

std::wstring Rate(std::optional<std::uint64_t> value)
{
    if (!value)
        return L"—";
    if (*value >= 1000000)
        return Decimal(*value, 1000000) + L"M";
    if (*value >= 1000)
        return Decimal(*value, 1000) + L"K";
    return std::to_wstring(*value) + L"B";
}

std::wstring Bytes(std::uint64_t value)
{
    constexpr std::uint64_t mib = 1024 * 1024, gib = mib * 1024;
    return value >= gib ? Decimal(value, gib) + L" GiB" : std::to_wstring(value / mib) + L" MiB";
}

void Measure(HeaderRow& row, Metric metric, const PerformanceReading& readings)
{
    const auto& [value, secondary] = readings[static_cast<unsigned>(metric)];
    constexpr std::array labels{ L"", L"CPU", L"CPU", L"RAM", L"GPU", L"GPU", L"GPU", L"VRAM",
        L"VRAM", L"FAN", L"DISK", L"NET", L"BAT" };
    wcscpy_s(row.label, labels[static_cast<unsigned>(metric)]);
    std::wstring text = L"—";
    if ((metric == Metric::Disk || metric == Metric::Network) && (value || secondary))
    {
        const auto incoming = metric == Metric::Disk ? L"R " : L"↓";
        const auto outgoing = metric == Metric::Disk ? L" W " : L" ↑";
        text = incoming + Rate(value) + outgoing + Rate(secondary) + L"/s";
    }
    else if (value)
    {
        switch (metric)
        {
        case Metric::Cpu:
        case Metric::Gpu:
        case Metric::Memory:
        case Metric::Battery:
            text = std::to_wstring(*value) + L"%";
            if (current.meters)
                row.progress = static_cast<int>(*value);
            if (metric == Metric::Memory && secondary)
                text += L" · " + Bytes(*secondary);
            if (metric == Metric::Battery && secondary == 1u)
                text += L" · AC";
            break;
        case Metric::CpuClock:
        case Metric::GpuClock:
        case Metric::GpuMemoryClock:
            text = *value >= 1000 ? Decimal(*value, 1000) + L" GHz" : std::to_wstring(*value) + L" MHz";
            break;
        case Metric::GpuTemperature: text = std::to_wstring(*value) + L"°C"; break;
        case Metric::VideoMemory: text = Bytes(*value); break;
        case Metric::GpuFan: text = std::to_wstring(*value) + L" RPM"; break;
        default: break;
        }
    }
    if (metric == Metric::Gpu && current.temperature)
    {
        const auto temperature = readings[static_cast<unsigned>(Metric::GpuTemperature)].value;
        if (temperature)
            text += L" · " + std::to_wstring(*temperature) + L"°C";
    }
    wcscpy_s(row.value, text.c_str());
}

UINT WINAPI Read(HeaderFrame* frame)
{
    if (current.performance)
    {
        const auto reading = sampler.Latest();
        for (std::size_t i = 0; i < current.rows.size(); ++i)
            if (current.rows[i] != Metric::None)
                Measure(frame->rows[i], current.rows[i], reading);
        return 250;
    }
    SYSTEMTIME local{};
    GetLocalTime(&local);
    constexpr std::array locales{ L"en-US", L"zh-CN", L"zh-TW", L"ja-JP", L"ko-KR" };
    const auto locale = locales[std::min<std::size_t>(current.language, locales.size() - 1)];
    const auto format = current.hour24 ? (current.seconds ? L"HH:mm:ss" : L"HH:mm") :
        current.language == 0 ? (current.seconds ? L"h:mm:ss tt" : L"h:mm tt") :
        (current.seconds ? L"tt h:mm:ss" : L"tt h:mm");
    auto& time = frame->rows[0].value;
    GetTimeFormatEx(locale, 0, &local, format, time, static_cast<int>(std::size(time)));
    const auto pattern = DatePattern(current);
    if (!pattern.empty())
    {
        auto& date = frame->rows[1].value;
        GetDateFormatEx(locale, 0, &local, pattern.c_str(), date, static_cast<int>(std::size(date)), nullptr);
    }
    return (current.seconds ? 1u : 60u - local.wSecond) * 1000u - local.wMilliseconds;
}

void WINAPI Shutdown() { sampler.Stop(); }

constexpr HeaderProvider provider{ Configure, Read, Shutdown };
constexpr PluginDescriptor descriptor{
    pluginApiVersion, L"header-status",
    { L"Search bar status", L"搜索栏状态", L"搜尋列狀態", L"検索バーの状態", L"검색창 상태" },
    L"1.1.0", L"ShiroLauncher", L"2026-12-28", L"", 0, nullptr
};
}

extern "C" __declspec(dllexport) const PluginDescriptor* WINAPI ShiroGetPluginV1() { return &descriptor; }
extern "C" __declspec(dllexport) const HeaderProvider* WINAPI ShiroGetHeaderProviderV1() { return &provider; }
extern "C" __declspec(dllexport) void WINAPI ShiroConfigureHeaderBackgroundV1(const HeaderProviderOptions* options, BOOL visible)
{
    ConfigureBackground(options, visible);
}
