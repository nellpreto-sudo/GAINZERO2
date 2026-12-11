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

class ReferenceBus
{
public:
    static ReferenceBus& instance() noexcept
    {
        static ReferenceBus bus;
        return bus;
    }

    void resetPeakHolds(RegistryMode mode, std::uint32_t group) noexcept
    {
        if (validGroup(mode, group))
            holdGenerations[modeIndex(mode)][group].fetch_add(
                1, std::memory_order_acq_rel);
    }

    std::uint32_t getHoldGeneration(RegistryMode mode,
                                    std::uint32_t group) const noexcept
    {
        if (!validGroup(mode, group))
            return 0;

        return holdGenerations[modeIndex(mode)][group].load(
            std::memory_order_acquire);
    }

    void publishElementPeak(RegistryMode mode, std::uint32_t group,
                            std::size_t element, float linearPeak) noexcept
    {
        if (!validAddress(mode, group, element))
            return;

        publishHeldPeak(elementPeaks[modeIndex(mode)][group][element],
                        linearPeak, getHoldGeneration(mode, group));
    }

    PeakSnapshot readElementPeak(RegistryMode mode, std::uint32_t group,
                                 std::size_t element) const noexcept
    {
        if (!validAddress(mode, group, element))
            return {};

        const auto generation = getHoldGeneration(mode, group);
        const auto snapshot = readHeldPeak(
            elementPeaks[modeIndex(mode)][group][element], generation);

        return generation == getHoldGeneration(mode, group)
            ? snapshot : PeakSnapshot {};
    }

    void publishSidechainReference(std::uint32_t group, std::size_t element,
                                   float linearPeak) noexcept
    {
        if (!validAddress(RegistryMode::Sidechain, group, element))
            return;

        publishHeldPeak(sidechainReferences[group][element], linearPeak,
            getHoldGeneration(RegistryMode::Sidechain, group));
    }

    PeakSnapshot readSidechainReference(std::uint32_t group,
                                        std::size_t element) const noexcept
    {
        if (!validAddress(RegistryMode::Sidechain, group, element))
            return {};

        const auto generation = getHoldGeneration(RegistryMode::Sidechain, group);
        const auto snapshot = readHeldPeak(sidechainReferences[group][element],
                                            generation);
        return generation == getHoldGeneration(RegistryMode::Sidechain, group)
            ? snapshot : PeakSnapshot {};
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

    static bool validGroup(RegistryMode mode, std::uint32_t group) noexcept
    {
        return modeIndex(mode) < 2 && group < referenceGroupCount;
    }

    static bool validAddress(RegistryMode mode, std::uint32_t group,
                             std::size_t element) noexcept
    {
        return validGroup(mode, group) && element < registryElementCount;
    }

    static float sanitisePeak(float value) noexcept
    {
        if (!std::isfinite(value) || value < 0.0f)
            return 0.0f;

        return value > 1000000.0f ? 1000000.0f : value;
    }

    static void publishHeldPeak(AtomicPeak& slot, float rawPeak,
                                std::uint32_t generation) noexcept
    {
        const auto value = sanitisePeak(rawPeak);
        if (value < minimumHeldPeak)
            return;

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

    static PeakSnapshot readHeldPeak(const AtomicPeak& slot,
                                     std::uint32_t generation) noexcept
    {
        const auto slotGeneration = slot.generation.load(std::memory_order_acquire);
        const auto sequence = slot.sequence.load(std::memory_order_acquire);

        if (sequence == 0 || slotGeneration != generation)
            return {};

        const auto peak = slot.peak.load(std::memory_order_relaxed);
        return { peak, sequence, true };
    }

    std::array<std::array<std::atomic<std::uint32_t>, referenceGroupCount>, 2>
        holdGenerations {};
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
