#include "PluginProcessor.h"
#include "PluginEditor.h"

GainZero2AudioProcessor::GainZero2AudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
}

void GainZero2AudioProcessor::prepareToPlay(double, int)
{
    peakLevel.store(0.0f, std::memory_order_relaxed);
}

void GainZero2AudioProcessor::releaseResources()
{
}

bool GainZero2AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& input = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();
    return input == output && (input == juce::AudioChannelSet::mono()
                            || input == juce::AudioChannelSet::stereo());
}

void GainZero2AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    float blockPeak = 0.0f;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        blockPeak = juce::jmax(blockPeak, buffer.getMagnitude(channel, 0, buffer.getNumSamples()));

    peakLevel.store(blockPeak, std::memory_order_relaxed);
    // Meter-only bootstrap: deliberately do not modify the audio buffer.
}

juce::AudioProcessorEditor* GainZero2AudioProcessor::createEditor()
{
    return new GainZero2AudioProcessorEditor(*this);
}

void GainZero2AudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::ignoreUnused(destData);
}

void GainZero2AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    juce::ignoreUnused(data, sizeInBytes);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GainZero2AudioProcessor();
}
