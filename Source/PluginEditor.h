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
    void timerCallback() override;

    GainZero2AudioProcessor& processor;
    juce::Label title;
    juce::Label meterLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GainZero2AudioProcessorEditor)
};
