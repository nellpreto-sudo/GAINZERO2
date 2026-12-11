#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cmath>

namespace gainzero
{
constexpr std::size_t referenceGroupCount = 16;
constexpr std::size_t registryElementCount = 10;

static_assert(std::atomic<float>::is_always_lock_free,
              "GainZero2 requires lock-free atomic<float> support");
static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
              "GainZero2 requires lock-free atomic<uint64_t> support");

enum class RegistryMode : std::uint32_t
{
    Manual = 0,
    Sidechain = 1
};

struct PeakSnapshot
{
    float linearPeak = 0.0f;
    std::uint64_t sequence = 0;
    bool available = false;
};

// Lock-free, process-local communication between plugin instances.
// A DAW project uses a Reference Group to keep unrelated mixes separate.
// Each slot has one expected publisher (one plugin instance per element).
class ReferenceBus
{
public:
    static ReferenceBus& instance() noexcept
    {
        static ReferenceBus bus;
        return bus;
    }

    void publishElementPeak(RegistryMode mode, std::uint32_t group,
                            std::size_t element, float linearPeak) noexcept
    {
        if (!validAddress(mode, group, element))
            return;

        auto& slot = elementPeaks[modeIndex(mode)][group][element];
        slot.peak.store(sanitisePeak(linearPeak), std::memory_order_relaxed);
        slot.sequence.fetch_add(1, std::memory_order_release);
    }

    PeakSnapshot readElementPeak(RegistryMode mode, std::uint32_t group,
                                 std::size_t element) const noexcept
    {
        if (!validAddress(mode, group, element))
            return {};

        const auto& slot = elementPeaks[modeIndex(mode)][group][element];
        const auto sequence = slot.sequence.load(std::memory_order_acquire);
        if (sequence == 0)
            return {};

        return { slot.peak.load(std::memory_order_relaxed), sequence, true };
    }

    // In Sidechain mode every channel publishes the Kick bus it actually
    // receives. This keeps the reference local to that element, preventing
    // one disconnected or differently-routed instance from overwriting all
    // other channels' reference values.
    void publishSidechainReference(std::uint32_t group, std::size_t element,
                                   float linearPeak) noexcept
    {
        if (!validAddress(RegistryMode::Sidechain, group, element))
            return;

        auto& slot = sidechainReferences[group][element];
        slot.peak.store(sanitisePeak(linearPeak), std::memory_order_relaxed);
        slot.sequence.fetch_add(1, std::memory_order_release);
    }

    PeakSnapshot readSidechainReference(std::uint32_t group,
                                        std::size_t element) const noexcept
    {
        if (!validAddress(RegistryMode::Sidechain, group, element))
            return {};

        const auto& slot = sidechainReferences[group][element];
        const auto sequence = slot.sequence.load(std::memory_order_acquire);
        if (sequence == 0)
            return {};

        return { slot.peak.load(std::memory_order_relaxed), sequence, true };
    }

private:
    struct AtomicPeak
    {
        std::atomic<float> peak { 0.0f };
        std::atomic<std::uint64_t> sequence { 0 };
    };

    static std::size_t modeIndex(RegistryMode mode) noexcept
    {
        return static_cast<std::size_t>(mode);
    }

    static bool validAddress(RegistryMode mode, std::uint32_t group,
                             std::size_t element) noexcept
    {
        return modeIndex(mode) < 2
            && group < referenceGroupCount
            && element < registryElementCount;
    }

    static float sanitisePeak(float value) noexcept
    {
        if (!std::isfinite(value) || value < 0.0f)
            return 0.0f;

        // Keep floating-point peaks above 0 dBFS visible; do not hard-clip
        // measurements to 1.0 because DAW floating-point buses can exceed it.
        return value > 1000000.0f ? 1000000.0f : value;
    }

    std::array<std::array<std::array<AtomicPeak, registryElementCount>,
                          referenceGroupCount>, 2> elementPeaks {};
    std::array<std::array<AtomicPeak, registryElementCount>,
               referenceGroupCount> sidechainReferences {};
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
