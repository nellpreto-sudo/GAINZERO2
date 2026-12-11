#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cmath>

namespace gainzero
{
constexpr std::size_t referenceGroupCount = 16;

// Shared between plugin instances in the same DAW process. The audio thread
// only performs lock-free atomic operations; no allocation or mutex is used.
class ReferenceBus
{
public:
    static ReferenceBus& instance() noexcept
    {
        static ReferenceBus bus;
        return bus;
    }

    void publishKickPeak(std::uint32_t group, float linearPeak) noexcept
    {
        if (group >= referenceGroupCount)
            return;

        auto& slot = peaks[group];
        slot.store(sanitisePeak(linearPeak), std::memory_order_relaxed);
        valid[group].store(true, std::memory_order_release);
    }

    bool readKickPeak(std::uint32_t group, float& linearPeak) const noexcept
    {
        if (group >= referenceGroupCount
            || !valid[group].load(std::memory_order_acquire))
            return false;

        linearPeak = peaks[group].load(std::memory_order_relaxed);
        return true;
    }

private:
    static float sanitisePeak(float value) noexcept
    {
        if (!std::isfinite(value) || value < 0.0f)
            return 0.0f;
        return value > 1.0f ? 1.0f : value;
    }

    std::array<std::atomic<float>, referenceGroupCount> peaks {};
    std::array<std::atomic<bool>, referenceGroupCount> valid {};
};

inline float peakToDbfs(float peak) noexcept
{
    if (!std::isfinite(peak) || peak <= 0.0f)
        return -100.0f;

    return 20.0f * std::log10(peak);
}

inline float dbfsToLinear(float dbfs) noexcept
{
    if (!std::isfinite(dbfs))
        return 0.0f;

    return std::pow(10.0f, dbfs / 20.0f);
}

struct MeterSnapshot
{
    float inputPeakDbfs = -100.0f;
    float referencePeakDbfs = -100.0f;
    float targetDbfs = -100.0f;
    float deviationDb = 0.0f;
    bool referenceAvailable = false;
    bool targetAvailable = false;
};
} // namespace gainzero
