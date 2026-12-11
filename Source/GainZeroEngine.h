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
constexpr float minimumHeldPeak = 1.0e-7f;

static_assert(std::atomic<float>::is_always_lock_free,
              "GainZero2 requires lock-free atomic<float> support");
static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
              "GainZero2 requires lock-free atomic<uint64_t> support");
static_assert(std::atomic<std::uint32_t>::is_always_lock_free,
              "GainZero2 requires lock-free atomic<uint32_t> support");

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

// Process-local, lock-free peak-hold registry shared by plugin instances.
// A peak remains visible until the user resets the hold. Silent buffers do
// not erase useful readings, which is important when tracks are soloed/muted.
class ReferenceBus
{
public:
    static ReferenceBus& instance() noexcept
    {
        static ReferenceBus bus;
        return bus;
    }

    void resetPeakHolds() noexcept
    {
        holdGeneration.fetch_add(1, std::memory_order_acq_rel);
    }

    std::uint32_t getHoldGeneration() const noexcept
    {
        return holdGeneration.load(std::memory_order_acquire);
    }

    void publishElementPeak(RegistryMode mode, std::uint32_t group,
                            std::size_t element, float linearPeak) noexcept
    {
        if (!validAddress(mode, group, element))
            return;

        publishHeldPeak(elementPeaks[modeIndex(mode)][group][element],
                        linearPeak);
    }

    PeakSnapshot readElementPeak(RegistryMode mode, std::uint32_t group,
                                 std::size_t element) const noexcept
    {
        if (!validAddress(mode, group, element))
            return {};

        return readHeldPeak(elementPeaks[modeIndex(mode)][group][element]);
    }

    // Sidechain references are held independently for every element because
    // each strip may receive a separately routed Kick bus.
    void publishSidechainReference(std::uint32_t group, std::size_t element,
                                   float linearPeak) noexcept
    {
        if (!validAddress(RegistryMode::Sidechain, group, element))
            return;

        publishHeldPeak(sidechainReferences[group][element], linearPeak);
    }

    PeakSnapshot readSidechainReference(std::uint32_t group,
                                        std::size_t element) const noexcept
    {
        if (!validAddress(RegistryMode::Sidechain, group, element))
            return {};

        return readHeldPeak(sidechainReferences[group][element]);
    }

private:
    struct AtomicPeak
    {
        std::atomic<float> peak { 0.0f };
        std::atomic<std::uint64_t> sequence { 0 };
        std::atomic<std::uint32_t> generation { 0 };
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

        return value > 1000000.0f ? 1000000.0f : value;
    }

    void publishHeldPeak(AtomicPeak& slot, float rawPeak) noexcept
    {
        const auto value = sanitisePeak(rawPeak);

        // Ignore silence and near-silence; do not overwrite the last useful
        // peak when a track is muted, solo-excluded or between audio events.
        if (value < minimumHeldPeak)
            return;

        const auto generation = holdGeneration.load(std::memory_order_acquire);
        const auto slotGeneration = slot.generation.load(std::memory_order_acquire);

        if (slotGeneration != generation)
        {
            slot.peak.store(value, std::memory_order_relaxed);
            slot.generation.store(generation, std::memory_order_release);
        }
        else
        {
            auto previous = slot.peak.load(std::memory_order_relaxed);
            while (value > previous
                && !slot.peak.compare_exchange_weak(
                    previous, value,
                    std::memory_order_relaxed,
                    std::memory_order_relaxed))
            {
            }
        }

        slot.sequence.fetch_add(1, std::memory_order_release);
    }

    PeakSnapshot readHeldPeak(const AtomicPeak& slot) const noexcept
    {
        const auto generation = holdGeneration.load(std::memory_order_acquire);
        const auto slotGeneration = slot.generation.load(std::memory_order_acquire);
        const auto sequence = slot.sequence.load(std::memory_order_acquire);

        if (sequence == 0 || slotGeneration != generation)
            return {};

        const auto peak = slot.peak.load(std::memory_order_relaxed);

        // Reject a read raced by a reset button press.
        if (generation != holdGeneration.load(std::memory_order_acquire))
            return {};

        return { peak, sequence, true };
    }

    std::atomic<std::uint32_t> holdGeneration { 1 };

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
