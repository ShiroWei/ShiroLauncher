#pragma once

#include <array>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>

enum class Metric : unsigned
{
    None, Cpu, CpuClock, Memory, Gpu, GpuTemperature, GpuClock, GpuMemoryClock,
    VideoMemory, GpuFan, Disk, Network, Battery, Count
};

using MetricMask = unsigned;
constexpr MetricMask MetricBit(Metric metric) { return 1u << static_cast<unsigned>(metric); }

struct MetricReading
{
    std::optional<std::uint64_t> value;
    std::optional<std::uint64_t> secondary;
};

using PerformanceReading = std::array<MetricReading, static_cast<unsigned>(Metric::Count)>;

class PerformanceSampler
{
public:
    void Configure(MetricMask metrics, bool foreground);
    PerformanceReading Latest() const;
    void Stop();

private:
    void Run(std::stop_token stop);

    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    PerformanceReading latest_;
    unsigned generation_{};
    MetricMask metrics_{};
    bool foreground_{};
    std::jthread worker_;
};
