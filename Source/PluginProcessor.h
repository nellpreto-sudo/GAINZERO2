#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

#include "GainZeroEngine.h"

class GainZero2AudioProcessor final : public juce::AudioProcessor
{
public:
    enum class Mode { ManualIntelligent = 0, Sidechain = 1 };
    enum class View { CompareAll = 0, IndividualFocus = 1 };

    GainZero2AudioProcessor();
    ~GainZero2AudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "GainZero2"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState parameters;

    bool inputHoldIsCurrent() const noexcept
    {
        const auto* modeValue = parameters.getRawParameterValue("mode");
        const auto* groupValue = parameters.getRawParameterValue("referenceGroup");
        const auto mode = modeValue != nullptr
            && modeValue->load(std::memory_order_relaxed) >= 0.5f
            ? gainzero::RegistryMode::Sidechain
            : gainzero::RegistryMode::Manual;
        const auto group = static_cast<std::uint32_t>(juce::jlimit(
            1, 16, juce::roundToInt(groupValue != nullptr
                ? groupValue->load(std::memory_order_relaxed) : 1.0f)) - 1);
        return inputHoldGeneration.load(std::memory_order_relaxed)
            == gainzero::ReferenceBus::instance().getHoldGeneration(mode, group);
    }

    float getInputPeakLinear() const noexcept
    {
        return inputHoldIsCurrent()
            ? inputPeakHold.load(std::memory_order_relaxed) : 0.0f;
    }

    float getLeftPeakLinear() const noexcept
    {
        return inputHoldIsCurrent()
            ? leftPeakHold.load(std::memory_order_relaxed) : 0.0f;
    }

    float getRightPeakLinear() const noexcept
    {
        return inputHoldIsCurrent()
            ? rightPeakHold.load(std::memory_order_relaxed) : 0.0f;
    }

    float getInputPeakDbfs() const noexcept
    {
        return gainzero::peakToDbfs(getInputPeakLinear());
    }

    float getLeftPeakDbfs() const noexcept
    {
        return gainzero::peakToDbfs(getLeftPeakLinear());
    }

    float getRightPeakDbfs() const noexcept
    {
        return gainzero::peakToDbfs(getRightPeakLinear());
    }

    std::uint64_t getInputSequence() const noexcept
    {
        return inputSequence.load(std::memory_order_acquire);
    }

    bool getReferencePeakDbfs(float& dbfs) const noexcept
    {
        if (!referenceAvailable.load(std::memory_order_acquire))
            return false;

        dbfs = gainzero::peakToDbfs(referencePeak.load(std::memory_order_relaxed));
        return true;
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    std::atomic<float> inputPeakHold { 0.0f };
    std::atomic<float> leftPeakHold { 0.0f };
    std::atomic<float> rightPeakHold { 0.0f };
    std::atomic<std::uint32_t> inputHoldGeneration { 0 };
    std::atomic<std::uint64_t> inputSequence { 0 };
    std::atomic<float> referencePeak { 0.0f };
    std::atomic<bool> referenceAvailable { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GainZero2AudioProcessor)
};
