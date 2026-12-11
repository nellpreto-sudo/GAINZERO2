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
    const auto samples = buffer.getNumSamples();

    if (samples <= 0)
        return peak;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        peak = juce::jmax(peak, buffer.getMagnitude(channel, 0, samples));

    return peak;
}

void updateAtomicPeakHold(std::atomic<float>& destination, float value) noexcept
{
    auto previous = destination.load(std::memory_order_relaxed);
    while (value > previous
        && !destination.compare_exchange_weak(previous, value,
            std::memory_order_relaxed, std::memory_order_relaxed))
    {
    }
}
}

GainZero2AudioProcessor::GainZero2AudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withInput("Kick Sidechain", juce::AudioChannelSet::stereo(), false)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "GainZero2State", createParameterLayout())
{
    // Initialise the shared registry before any audio callback can run.
    (void) gainzero::ReferenceBus::instance();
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
    inputPeakHold.store(0.0f, std::memory_order_relaxed);
    leftPeakHold.store(0.0f, std::memory_order_relaxed);
    rightPeakHold.store(0.0f, std::memory_order_relaxed);
    const auto initialMode = static_cast<int>(readParameter(parameters, modeId));
    const auto initialGroup = static_cast<std::uint32_t>(
        juce::jlimit(1, 16, juce::roundToInt(
            readParameter(parameters, groupId))) - 1);
    const auto initialRegistryMode = initialMode == static_cast<int>(Mode::ManualIntelligent)
        ? gainzero::RegistryMode::Manual : gainzero::RegistryMode::Sidechain;
    inputHoldGeneration.store(
        gainzero::ReferenceBus::instance().getHoldGeneration(
            initialRegistryMode, initialGroup),
        std::memory_order_relaxed);
    inputSequence.store(0, std::memory_order_relaxed);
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
    return sidechain.isDisabled()
        || sidechain == juce::AudioChannelSet::mono()
        || sidechain == juce::AudioChannelSet::stereo();
}

void GainZero2AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    // Transparent analyser: the main audio buffer is measured, never changed.
    const auto mainInput = getBusBuffer(buffer, true, 0);
    const auto mainPeak = measurePeak(mainInput);
    const auto samples = mainInput.getNumSamples();

    float left = 0.0f;
    float right = 0.0f;
    if (samples > 0 && mainInput.getNumChannels() > 0)
    {
        left = mainInput.getMagnitude(0, 0, samples);
        right = mainInput.getNumChannels() > 1
            ? mainInput.getMagnitude(1, 0, samples)
            : left;
    }

    const auto selectedMode = static_cast<int>(readParameter(parameters, modeId));
    const auto selectedElement = juce::jlimit(
        0, static_cast<int>(gainzero::elementCount) - 1,
        juce::roundToInt(readParameter(parameters, elementId)));

    const auto group = static_cast<std::uint32_t>(
        juce::jlimit(1, 16, juce::roundToInt(
            readParameter(parameters, groupId))) - 1);

    const auto selectedRegistryMode =
        selectedMode == static_cast<int>(Mode::ManualIntelligent)
            ? gainzero::RegistryMode::Manual : gainzero::RegistryMode::Sidechain;

    auto& registry = gainzero::ReferenceBus::instance();
    const auto holdGeneration = registry.getHoldGeneration(
        selectedRegistryMode, group);
    if (inputHoldGeneration.load(std::memory_order_relaxed) != holdGeneration)
    {
        inputPeakHold.store(0.0f, std::memory_order_relaxed);
        leftPeakHold.store(0.0f, std::memory_order_relaxed);
        rightPeakHold.store(0.0f, std::memory_order_relaxed);
        inputHoldGeneration.store(holdGeneration, std::memory_order_release);
    }

    if (mainPeak >= gainzero::minimumHeldPeak)
    {
        updateAtomicPeakHold(inputPeakHold, mainPeak);
        updateAtomicPeakHold(leftPeakHold, left);
        updateAtomicPeakHold(rightPeakHold, right);
        inputSequence.fetch_add(1, std::memory_order_release);
    }

    const auto elementIndex = static_cast<std::size_t>(selectedElement);

    if (selectedMode == static_cast<int>(Mode::ManualIntelligent))
    {
        registry.publishElementPeak(gainzero::RegistryMode::Manual,
                                     group, elementIndex, mainPeak);

        const auto kick = registry.readElementPeak(
            gainzero::RegistryMode::Manual, group,
            static_cast<std::size_t>(gainzero::ElementId::Kick));

        referenceAvailable.store(kick.available, std::memory_order_release);
        if (kick.available)
            referencePeak.store(kick.linearPeak, std::memory_order_relaxed);
    }
    else
    {
        registry.publishElementPeak(gainzero::RegistryMode::Sidechain,
                                     group, elementIndex, mainPeak);

        bool available = false;
        float sidechainPeak = 0.0f;

        auto* sidechainBus = getBus(true, 1);
        if (sidechainBus != nullptr && sidechainBus->isEnabled())
        {
            const auto sidechainInput = getBusBuffer(buffer, true, 1);
            if (sidechainInput.getNumChannels() > 0
                && sidechainInput.getNumSamples() > 0)
            {
                sidechainPeak = measurePeak(sidechainInput);
                available = sidechainPeak >= gainzero::minimumHeldPeak;
            }
        }

        referenceAvailable.store(available, std::memory_order_release);
        if (available)
        {
            referencePeak.store(sidechainPeak, std::memory_order_relaxed);
            registry.publishSidechainReference(group, elementIndex, sidechainPeak);
        }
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
