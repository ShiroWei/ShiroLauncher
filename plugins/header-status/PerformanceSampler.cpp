#include "PerformanceSampler.h"

#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <winternl.h>
#include <d3dkmthk.h>
#include <iphlpapi.h>
#include <pdh.h>
#include <pdhmsg.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cmath>
#include <cwchar>
#include <map>
#include <memory>
#include <tuple>
#include <vector>

namespace
{
using namespace std::chrono_literals;
using Time = std::chrono::steady_clock;
using Value = std::optional<std::uint64_t>;

MetricReading& Item(PerformanceReading& reading, Metric metric) { return reading[static_cast<unsigned>(metric)]; }
bool Wants(MetricMask mask, Metric metric) { return (mask & MetricBit(metric)) != 0; }

Value Whole(double value)
{
    return std::isfinite(value) && value >= 0.0 && value < 1e15 ?
        Value(static_cast<std::uint64_t>(std::llround(value))) : std::nullopt;
}

bool Valid(DWORD status) { return status == PDH_CSTATUS_VALID_DATA || status == PDH_CSTATUS_NEW_DATA; }

struct CpuTimes { ULONGLONG idle{}, total{}; };

CpuTimes ReadCpuTimes()
{
    FILETIME idle{}, kernel{}, user{};
    if (!GetSystemTimes(&idle, &kernel, &user))
        return {};
    const auto ticks = [](FILETIME time) {
        return (static_cast<ULONGLONG>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    };
    return { ticks(idle), ticks(kernel) + ticks(user) };
}

Value CpuUsage(CpuTimes before, CpuTimes after)
{
    if (!before.total || after.total <= before.total || after.idle < before.idle)
        return {};
    const auto total = after.total - before.total;
    const auto idle = std::min(after.idle - before.idle, total);
    return Whole(100.0 * static_cast<double>(total - idle) / static_cast<double>(total));
}

struct NetTotals { std::uint64_t received{}, sent{}; };

std::optional<NetTotals> NetworkBytes()
{
    MIB_IF_TABLE2* raw = nullptr;
    if (GetIfTable2(&raw) != NO_ERROR)
        return {};
    const std::unique_ptr<MIB_IF_TABLE2, decltype(&FreeMibTable)> table(raw, FreeMibTable);
    NetTotals totals;
    for (ULONG i = 0; i < table->NumEntries; ++i)
    {
        const auto& link = table->Table[i];
        if (link.InterfaceAndOperStatusFlags.HardwareInterface &&
            (link.Type == IF_TYPE_ETHERNET_CSMACD || link.Type == IF_TYPE_IEEE80211))
        {
            totals.received += link.InOctets;
            totals.sent += link.OutOctets;
        }
    }
    return totals;
}

class Counters
{
public:
    explicit Counters(MetricMask metrics)
    {
        if (PdhOpenQueryW(nullptr, 0, &query_) != ERROR_SUCCESS)
            return;
        constexpr auto gpuMetrics = MetricBit(Metric::Gpu) | MetricBit(Metric::GpuTemperature) |
            MetricBit(Metric::GpuClock) | MetricBit(Metric::GpuMemoryClock) |
            MetricBit(Metric::VideoMemory) | MetricBit(Metric::GpuFan);
        if (metrics & gpuMetrics)
            gpu = Add(LR"(\GPU Engine(*)\Utilization Percentage)");
        if (Wants(metrics, Metric::VideoMemory))
            vram = Add(LR"(\GPU Adapter Memory(*)\Dedicated Usage)");
        if (Wants(metrics, Metric::CpuClock))
            cpuClock = Add(LR"(\Processor Information(_Total)\Processor Frequency)");
        if (Wants(metrics, Metric::Disk))
        {
            diskRead = Add(LR"(\PhysicalDisk(_Total)\Disk Read Bytes/sec)");
            diskWrite = Add(LR"(\PhysicalDisk(_Total)\Disk Write Bytes/sec)");
        }
    }
    ~Counters() { if (query_) PdhCloseQuery(query_); }
    Counters(const Counters&) = delete;
    Counters& operator=(const Counters&) = delete;

    bool Collect() const { return query_ && PdhCollectQueryData(query_) == ERROR_SUCCESS; }

    static Value Read(PDH_HCOUNTER counter)
    {
        PDH_FMT_COUNTERVALUE data{};
        if (!counter || PdhGetFormattedCounterValue(counter, PDH_FMT_DOUBLE, nullptr, &data) != ERROR_SUCCESS ||
            !Valid(data.CStatus))
            return {};
        return Whole(data.doubleValue);
    }

    template<class Function>
    static void Instances(PDH_HCOUNTER counter, Function visit)
    {
        DWORD bytes = 0, count = 0;
        if (!counter || PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bytes, &count, nullptr) != PDH_MORE_DATA ||
            !bytes || bytes > 16 * 1024 * 1024)
            return;
        std::vector<std::byte> buffer(bytes);
        const auto items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());
        if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &bytes, &count, items) != ERROR_SUCCESS)
            return;
        for (DWORD i = 0; i < count; ++i)
            if (Valid(items[i].FmtValue.CStatus) && std::isfinite(items[i].FmtValue.doubleValue))
                visit(items[i].szName, items[i].FmtValue.doubleValue);
    }

    PDH_HCOUNTER gpu{}, vram{}, cpuClock{}, diskRead{}, diskWrite{};

private:
    PDH_HCOUNTER Add(const wchar_t* path) const
    {
        PDH_HCOUNTER counter{};
        return PdhAddEnglishCounterW(query_, path, 0, &counter) == ERROR_SUCCESS ? counter : nullptr;
    }

    PDH_HQUERY query_{};
};

struct GpuEngine
{
    LUID luid{};
    unsigned physical{}, node{};
    int busy{};
};

std::optional<GpuEngine> BusiestGpu(PDH_HCOUNTER counter)
{
    // Aggregate the processes on each engine before selecting the busiest engine.
    std::map<std::tuple<unsigned long, unsigned long, unsigned, unsigned>, double> engines;
    Counters::Instances(counter, [&](const wchar_t* name, double value) {
        unsigned long high{}, low{};
        unsigned physical{}, engine{};
        if (swscanf_s(name, L"pid_%*u_luid_0x%lx_0x%lx_phys_%u_eng_%u", &high, &low, &physical, &engine) == 4)
            engines[{ high, low, physical, engine }] += std::max(0.0, value);
    });
    const auto busiest = std::ranges::max_element(engines, {}, [](const auto& entry) { return entry.second; });
    if (busiest == engines.end())
        return {};
    const auto& [high, low, physical, engine] = busiest->first;
    return GpuEngine{ { low, static_cast<LONG>(high) }, physical, engine,
        static_cast<int>(std::lround(std::min(100.0, busiest->second))) };
}

Value DedicatedMemory(PDH_HCOUNTER counter, const std::optional<GpuEngine>& selected)
{
    Value usage;
    Counters::Instances(counter, [&](const wchar_t* name, double value) {
        unsigned long high{}, low{};
        unsigned physical{};
        if (swscanf_s(name, L"luid_0x%lx_0x%lx_phys_%u", &high, &low, &physical) != 3)
            return;
        if (selected && (static_cast<LONG>(high) != selected->luid.HighPart ||
            low != selected->luid.LowPart || physical != selected->physical))
            return;
        if (const auto bytes = Whole(value); bytes && (!usage || *bytes > *usage))
            usage = bytes;
    });
    return usage;
}

class Adapter
{
public:
    explicit Adapter(LUID id)
    {
        D3DKMT_OPENADAPTERFROMLUID open{ id };
        if (D3DKMTOpenAdapterFromLuid(&open) >= 0)
            handle_ = open.hAdapter;
    }
    ~Adapter()
    {
        if (handle_)
        {
            const D3DKMT_CLOSEADAPTER close{ handle_ };
            D3DKMTCloseAdapter(&close);
        }
    }
    Adapter(const Adapter&) = delete;
    Adapter& operator=(const Adapter&) = delete;

    template<class T>
    bool Read(KMTQUERYADAPTERINFOTYPE type, T& data) const
    {
        const D3DKMT_QUERYADAPTERINFO query{ handle_, type, &data, sizeof(data) };
        return handle_ && D3DKMTQueryAdapterInfo(&query) >= 0;
    }

private:
    D3DKMT_HANDLE handle_{};
};

void ReadGpuSensors(PerformanceReading& reading, MetricMask metrics, const GpuEngine& gpu)
{
    constexpr auto adapterMetrics = MetricBit(Metric::GpuTemperature) |
        MetricBit(Metric::GpuMemoryClock) | MetricBit(Metric::GpuFan);
    if (!(metrics & (adapterMetrics | MetricBit(Metric::GpuClock))))
        return;
    const Adapter adapter(gpu.luid);
    if (metrics & adapterMetrics)
    {
        D3DKMT_ADAPTER_PERFDATA data{};
        data.PhysicalAdapterIndex = gpu.physical;
        if (adapter.Read(KMTQAITYPE_ADAPTERPERFDATA, data))
        {
            if (data.Temperature && data.Temperature <= 1500)
                Item(reading, Metric::GpuTemperature).value = (data.Temperature + 5) / 10;
            if (data.MemoryFrequency >= 1000000)
                Item(reading, Metric::GpuMemoryClock).value = data.MemoryFrequency / 1000000;
            if (Wants(metrics, Metric::GpuFan))
            {
                D3DKMT_ADAPTER_PERFDATACAPS caps{};
                caps.PhysicalAdapterIndex = gpu.physical;
                if (data.FanRPM || (adapter.Read(KMTQAITYPE_ADAPTERPERFDATA_CAPS, caps) && caps.MaxFanRPM))
                    Item(reading, Metric::GpuFan).value = data.FanRPM;
            }
        }
    }
    if (Wants(metrics, Metric::GpuClock))
    {
        D3DKMT_NODE_PERFDATA node{};
        node.NodeOrdinal = gpu.node;
        node.PhysicalAdapterIndex = gpu.physical;
        if (adapter.Read(KMTQAITYPE_NODEPERFDATA, node) && node.Frequency >= 1000000)
            Item(reading, Metric::GpuClock).value = node.Frequency / 1000000;
    }
}

void ReadInstant(PerformanceReading& reading, MetricMask metrics)
{
    if (Wants(metrics, Metric::Memory))
    {
        MEMORYSTATUSEX memory{ sizeof(memory) };
        if (GlobalMemoryStatusEx(&memory) && memory.ullTotalPhys >= memory.ullAvailPhys)
            Item(reading, Metric::Memory) = { memory.dwMemoryLoad, memory.ullTotalPhys - memory.ullAvailPhys };
    }
    if (Wants(metrics, Metric::Battery))
    {
        SYSTEM_POWER_STATUS power{};
        if (GetSystemPowerStatus(&power) && power.BatteryFlag != 128 && power.BatteryLifePercent <= 100)
            Item(reading, Metric::Battery) = { power.BatteryLifePercent, power.ACLineStatus == 1 ? 1u : 0u };
    }
}
}

void PerformanceSampler::Configure(MetricMask metrics, bool foreground)
{
    {
        const std::lock_guard lock(mutex_);
        foreground_ = foreground;
        if (metrics_ == metrics)
            return;
        metrics_ = metrics;
        ++generation_;
        for (std::size_t i = 0; i < latest_.size(); ++i)
            if (!(metrics & (1u << i)))
                latest_[i] = {};
        if (metrics && !worker_.joinable())
            worker_ = std::jthread([this](std::stop_token stop) { Run(stop); });
    }
    wake_.notify_all();
}

PerformanceReading PerformanceSampler::Latest() const
{
    const std::lock_guard lock(mutex_);
    return latest_;
}

void PerformanceSampler::Stop()
{
    if (worker_.joinable())
    {
        worker_.request_stop();
        worker_.join();
    }
}

void PerformanceSampler::Run(std::stop_token stop)
{
    std::unique_lock lock(mutex_);
    while (wake_.wait(lock, stop, [this] { return metrics_ != 0; }) && !stop.stop_requested())
    {
        const auto metrics = metrics_;
        const auto generation = generation_;
        const auto changed = [&] { return generation_ != generation; };
        const auto publish = [&](const PerformanceReading& reading) {
            const std::lock_guard update(mutex_);
            if (!changed())
                latest_ = reading;
        };
        lock.unlock();
        try
        {
            PerformanceReading first{};
            ReadInstant(first, metrics);
            {
                const std::lock_guard update(mutex_);
                if (!changed())
                {
                    for (const auto metric : { Metric::Memory, Metric::Battery })
                        if (Wants(metrics, metric))
                            Item(latest_, metric) = Item(first, metric);
                }
            }
            auto cpu = Wants(metrics, Metric::Cpu) ? ReadCpuTimes() : CpuTimes{};
            auto network = Wants(metrics, Metric::Network) ? NetworkBytes() : std::nullopt;
            auto lastNetworkSample = Time::now();
            const Counters counters(metrics);
            counters.Collect();
            auto delay = 300ms;
            while (!stop.stop_requested())
            {
                lock.lock();
                const bool interrupted = wake_.wait_for(lock, stop, delay, changed);
                delay = foreground_ ? 750ms : 2000ms;
                lock.unlock();
                if (interrupted || stop.stop_requested())
                    break;

                PerformanceReading reading{};
                if (Wants(metrics, Metric::Cpu))
                {
                    const auto after = ReadCpuTimes();
                    Item(reading, Metric::Cpu).value = CpuUsage(cpu, after);
                    cpu = after;
                }
                if (Wants(metrics, Metric::Network))
                {
                    const auto after = NetworkBytes();
                    const auto now = Time::now();
                    const auto seconds = std::chrono::duration<double>(now - lastNetworkSample).count();
                    if (network && after && seconds > 0.0 && after->received >= network->received &&
                        after->sent >= network->sent)
                    {
                        Item(reading, Metric::Network) = {
                            Whole(static_cast<double>(after->received - network->received) / seconds),
                            Whole(static_cast<double>(after->sent - network->sent) / seconds)
                        };
                    }
                    network = after;
                    lastNetworkSample = now;
                }
                ReadInstant(reading, metrics);
                if (counters.Collect())
                {
                    if (const auto mhz = Counters::Read(counters.cpuClock); mhz && *mhz > 0)
                        Item(reading, Metric::CpuClock).value = mhz;
                    Item(reading, Metric::Disk) = { Counters::Read(counters.diskRead), Counters::Read(counters.diskWrite) };
                    const auto gpu = BusiestGpu(counters.gpu);
                    if (gpu)
                    {
                        Item(reading, Metric::Gpu).value = static_cast<unsigned>(gpu->busy);
                        ReadGpuSensors(reading, metrics, *gpu);
                    }
                    Item(reading, Metric::VideoMemory).value = DedicatedMemory(counters.vram, gpu);
                }
                publish(reading);
            }
        }
        catch (...)
        {
            // A failed counter or sample leaves the worker available for the next interval.
            if (!lock.owns_lock())
                lock.lock();
            wake_.wait_for(lock, stop, 2s, changed);
            lock.unlock();
        }
        lock.lock();
    }
}
