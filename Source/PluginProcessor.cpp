#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "GainZeroModel.h"

namespace
{
constexpr auto modeId = "mode";
constexpr auto viewId = "view";
constexpr auto elementId = "element";
constexpr auto groupId = "referenceGroup";

float readParameter(const juce::AudioProcessorValueTreeState& state,
                    const char* id) noexcept
{
    if (auto* value = state.getRawParameterValue(id))
        return value->load(std::memory_order_relaxed);
    return 0.0f;
}

float measurePeak(const juce::AudioBuffer<float>& buffer) noexcept
{
    float peak = 0.0f;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        peak = juce::jmax(peak, buffer.getMagnitude(channel, 0, buffer.getNumSamples()));
    return peak;
}
}

GainZero2AudioProcessor::GainZero2AudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withInput("Kick Sidechain", juce::AudioChannelSet::stereo(), false)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "GainZero2State", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
GainZero2AudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { modeId, 1 }, "Operation",
        juce::StringArray { "Manual Intelligent", "Sidechain" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { viewId, 1 }, "View",
        juce::StringArray { "Compare All", "Individual Focus" }, 0));

    juce::StringArray elementNames;
    for (const auto& element : gainzero::elements)
        elementNames.add(element.name);
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { elementId, 1 }, "Element", elementNames, 0));
    layout.add(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID { groupId, 1 }, "Reference Group", 1, 16, 1));
    return layout;
}

void GainZero2AudioProcessor::prepareToPlay(double, int)
{
    inputPeak.store(0.0f, std::memory_order_relaxed);
    referencePeak.store(0.0f, std::memory_order_relaxed);
    referenceAvailable.store(false, std::memory_order_relaxed);
}

void GainZero2AudioProcessor::releaseResources()
{
}

bool GainZero2AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& input = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();
    if (input != output || (input != juce::AudioChannelSet::mono()
                         && input != juce::AudioChannelSet::stereo()))
        return false;

    const auto& sidechain = layouts.getChannelSet(true, 1);
    return sidechain.isDisabled() || sidechain == juce::AudioChannelSet::mono()
                                  || sidechain == juce::AudioChannelSet::stereo();
}

void GainZero2AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    // Measurement only: no sample in the main input/output buffer is changed.
    const auto mainInput = getBusBuffer(buffer, true, 0);
    const auto mainPeak = measurePeak(mainInput);
    inputPeak.store(mainPeak, std::memory_order_relaxed);

    const auto selectedMode = static_cast<int>(readParameter(parameters, modeId));
    const auto selectedElement = static_cast<int>(readParameter(parameters, elementId));
    const auto group = static_cast<std::uint32_t>(
        juce::jlimit(1, 16, juce::roundToInt(readParameter(parameters, groupId))) - 1);
    if (selectedElement >= 0 && selectedElement < static_cast<int>(gainzero::elementCount))
        gainzero::ReferenceBus::instance().publishElementPeak(
            group, static_cast<std::size_t>(selectedElement), mainPeak);

    if (selectedMode == static_cast<int>(Mode::ManualIntelligent))
    {
        if (selectedElement == static_cast<int>(gainzero::ElementId::Kick))
            gainzero::ReferenceBus::instance().publishKickPeak(group, mainPeak);

        float sharedPeak = 0.0f;
        const auto available = gainzero::ReferenceBus::instance().readKickPeak(group, sharedPeak);
        referenceAvailable.store(available, std::memory_order_release);
        if (available)
            referencePeak.store(sharedPeak, std::memory_order_relaxed);
    }
    else
    {
        bool available = false;
        float sidechainPeak = 0.0f;

        auto* sidechainBus = getBus(true, 1);
        if (sidechainBus != nullptr && sidechainBus->isEnabled())
        {
            const auto sidechainInput = getBusBuffer(buffer, true, 1);
            if (sidechainInput.getNumChannels() > 0 && sidechainInput.getNumSamples() > 0)
            {
                sidechainPeak = measurePeak(sidechainInput);
                available = true;
            }
        }

        referenceAvailable.store(available, std::memory_order_release);
        if (available)
            referencePeak.store(sidechainPeak, std::memory_order_relaxed);
    }
}

juce::AudioProcessorEditor* GainZero2AudioProcessor::createEditor()
{
    return new GainZero2AudioProcessorEditor(*this);
}

void GainZero2AudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void GainZero2AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GainZero2AudioProcessor();
}
