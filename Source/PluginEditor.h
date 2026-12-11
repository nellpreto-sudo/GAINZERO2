#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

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

    GainZero2AudioProcessor& processor;
    juce::Label title;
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GainZero2AudioProcessorEditor)
};
