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
    void mouseDown(const juce::MouseEvent&) override;

private:
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void configureCombo(juce::ComboBox& box, const juce::StringArray& items);
    void refreshMeters();
    void resetMeterHistory() noexcept;
    void setChoiceParameter(const char* parameterId, int choice);
    void styleButton(juce::TextButton& button);
    void drawElementList(juce::Graphics& g, int selected);
    bool targetReached(std::size_t index) const noexcept;
    static juce::String dbText(float value);

    GainZero2AudioProcessor& processor;

    juce::TextButton manualButton { "MANUAL INTELIGENTE" };
    juce::TextButton sidechainButton { "SIDECHAIN" };
    juce::TextButton compareButton { "COMPARAR TODOS" };
    juce::TextButton focusButton { "FOCO INDIVIDUAL" };
    juce::TextButton resetButton { "RESET PICOS" };

    juce::Label title;
    juce::Label subtitle;
    juce::Label byline;
    juce::Label referenceTitle;
    juce::Label referenceValue;
    juce::Label inputTitle;
    juce::Label inputValue;
    juce::Label elementLabel;
    juce::Label groupLabel;

    juce::ComboBox elementBox;
    juce::ComboBox uiScaleBox;
    juce::Slider groupSlider;

    std::unique_ptr<ComboAttachment> elementAttachment;
    std::unique_ptr<SliderAttachment> groupAttachment;

    std::array<float, gainzero::elementCount> peakDb {};
    std::array<float, gainzero::elementCount> targetDb {};
    std::array<float, gainzero::elementCount> referenceDb {};
    std::array<float, gainzero::elementCount> deviationDb {};
    std::array<bool, gainzero::elementCount> peakAvailable {};
    std::array<bool, gainzero::elementCount> targetAvailable {};
    std::array<bool, gainzero::elementCount> peakFresh {};
    std::array<bool, gainzero::elementCount> targetFresh {};

    std::array<std::uint64_t, gainzero::elementCount> peakSequences {};
    std::array<std::uint64_t, gainzero::elementCount> referenceSequences {};
    std::array<std::uint32_t, gainzero::elementCount> peakLastSeenMs {};
    std::array<std::uint32_t, gainzero::elementCount> referenceLastSeenMs {};

    std::uint64_t inputSequenceSeen = 0;
    std::uint32_t inputLastSeenMs = 0;
    std::uint32_t lastHoldGeneration = 0;
    bool inputAvailable = false;
    bool inputFresh = false;
    float inputDb = -100.0f;
    float leftDb = -100.0f;
    float rightDb = -100.0f;
    float targetPulsePhase = 0.0f;

    int lastMode = -1;
    int lastGroup = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GainZero2AudioProcessorEditor)
};
