#include "PluginEditor.h"

GainZero2AudioProcessorEditor::GainZero2AudioProcessorEditor(GainZero2AudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    title.setText("GAINZERO2", juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centred);
    title.setFont(juce::Font(juce::FontOptions(26.0f, juce::Font::bold)));
    addAndMakeVisible(title);

    meterLabel.setText("INPUT PEAK  -inf dBFS", juce::dontSendNotification);
    meterLabel.setJustificationType(juce::Justification::centred);
    meterLabel.setFont(juce::Font(juce::FontOptions(16.0f)));
    addAndMakeVisible(meterLabel);

    setSize(560, 360);
    startTimerHz(30);
}

void GainZero2AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff111318));
    g.setColour(juce::Colour(0xff252a33));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(12.0f), 12.0f, 1.0f);
}

void GainZero2AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(24);
    title.setBounds(area.removeFromTop(70));
    meterLabel.setBounds(area.removeFromTop(60));
}

void GainZero2AudioProcessorEditor::timerCallback()
{
    const auto peak = processor.getPeakLevel();
    const auto db = peak > 0.0f ? juce::Decibels::gainToDecibels(peak) : -100.0f;
    meterLabel.setText("INPUT PEAK  " + juce::String(db, 1) + " dBFS",
                       juce::dontSendNotification);
}
