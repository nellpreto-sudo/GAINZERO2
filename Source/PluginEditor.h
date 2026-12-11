#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cstdint>

#include "PluginProcessor.h"
#include "GainZeroModel.h"

class GainZero2AudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit GainZero2AudioProcessorEditor(GainZero2AudioProcessor&);
    ~GainZero2AudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void configureCombo(juce::ComboBox& box, const juce::StringArray& items);
    void refreshMeters();
    void resetMeterHistory() noexcept;
    static juce::String dbText(float value);

    GainZero2AudioProcessor& processor;

    juce::Label title;
    juce::Label subtitle;
    juce::Label inputMeter;
    juce::Label referenceMeter;
    juce::Label modeLabel;
    juce::Label viewLabel;
    juce::Label elementLabel;
    juce::Label groupLabel;

    juce::ComboBox modeBox;
    juce::ComboBox viewBox;
    juce::ComboBox elementBox;
    juce::Slider groupSlider;

    std::unique_ptr<ComboAttachment> modeAttachment;
    std::unique_ptr<ComboAttachment> viewAttachment;
    std::unique_ptr<ComboAttachment> elementAttachment;
    std::unique_ptr<SliderAttachment> groupAttachment;

    std::array<float, gainzero::elementCount> peakDb {};
    std::array<float, gainzero::elementCount> targetDb {};
    std::array<float, gainzero::elementCount> referenceDb {};
    std::array<float, gainzero::elementCount> deviationDb {};
    std::array<bool, gainzero::elementCount> peakFresh {};
    std::array<bool, gainzero::elementCount> targetFresh {};

    std::array<std::uint64_t, gainzero::elementCount> peakSequences {};
    std::array<std::uint64_t, gainzero::elementCount> referenceSequences {};
    std::array<std::uint32_t, gainzero::elementCount> peakLastSeenMs {};
    std::array<std::uint32_t, gainzero::elementCount> referenceLastSeenMs {};

    std::uint64_t inputSequenceSeen = 0;
    std::uint32_t inputLastSeenMs = 0;
    bool inputFresh = false;
    float inputDb = -100.0f;

    int lastMode = -1;
    int lastGroup = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GainZero2AudioProcessorEditor)
};
