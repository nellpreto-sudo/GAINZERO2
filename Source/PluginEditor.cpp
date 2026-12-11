#include "PluginEditor.h"

#include <cmath>

namespace
{
constexpr auto backgroundColour = 0xff101318;
constexpr auto panelColour = 0xff191f27;
constexpr auto panelEdgeColour = 0xff29313d;
constexpr auto textColour = 0xffedf2f8;
constexpr auto mutedColour = 0xff8995a5;
constexpr auto accentColour = 0xffe1a94b;
constexpr auto meterColour = 0xff57b7a5;
constexpr auto warningColour = 0xffdf806d;
constexpr std::uint32_t staleAfterMs = 1200;

float meterPosition(float db) noexcept
{
    return juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 54.0f);
}

juce::String signedDb(float value)
{
    if (value > 0.05f)
        return "+" + juce::String(value, 1) + " dB";
    if (value < -0.05f)
        return juce::String(value, 1) + " dB";
    return "0.0 dB";
}

float parameterValue(const GainZero2AudioProcessor& processor, const char* id)
{
    if (auto* value = processor.parameters.getRawParameterValue(id))
        return value->load(std::memory_order_relaxed);

    return 0.0f;
}

void drawPanel(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    g.setColour(juce::Colour(panelColour));
    g.fillRoundedRectangle(bounds.toFloat(), 12.0f);
    g.setColour(juce::Colour(panelEdgeColour));
    g.drawRoundedRectangle(bounds.toFloat(), 12.0f, 1.0f);
}
}

GainZero2AudioProcessorEditor::GainZero2AudioProcessorEditor(
    GainZero2AudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    title.setText("GAINZERO2", juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centredLeft);
    title.setFont(juce::Font(juce::FontOptions(29.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colour(textColour));
    addAndMakeVisible(title);

    subtitle.setText("INTELLIGENT GAIN STAGING  /  REAL-TIME PEAK REFERENCE",
                     juce::dontSendNotification);
    subtitle.setJustificationType(juce::Justification::centredLeft);
    subtitle.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    subtitle.setColour(juce::Label::textColourId, juce::Colour(mutedColour));
    addAndMakeVisible(subtitle);

    inputMeter.setJustificationType(juce::Justification::centredLeft);
    inputMeter.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
    inputMeter.setColour(juce::Label::textColourId, juce::Colour(textColour));
    addAndMakeVisible(inputMeter);

    referenceMeter.setJustificationType(juce::Justification::centredLeft);
    referenceMeter.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
    referenceMeter.setColour(juce::Label::textColourId, juce::Colour(accentColour));
    addAndMakeVisible(referenceMeter);

    modeLabel.setText("OPERATION", juce::dontSendNotification);
    viewLabel.setText("VIEW", juce::dontSendNotification);
    elementLabel.setText("ELEMENT", juce::dontSendNotification);
    groupLabel.setText("REFERENCE GROUP", juce::dontSendNotification);

    for (auto* label : { &modeLabel, &viewLabel, &elementLabel, &groupLabel })
    {
        label->setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        label->setColour(juce::Label::textColourId, juce::Colour(mutedColour));
        addAndMakeVisible(*label);
    }

    configureCombo(modeBox, { "Manual Intelligent", "Sidechain" });
    configureCombo(viewBox, { "Compare All", "Individual Focus" });

    juce::StringArray names;
    for (const auto& element : gainzero::elements)
        names.add(element.name);
    configureCombo(elementBox, names);

    groupSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    groupSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 24);
    groupSlider.setRange(1, 16, 1);
    groupSlider.setColour(juce::Slider::trackColourId, juce::Colour(accentColour));
    groupSlider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff303946));
    groupSlider.setColour(juce::Slider::thumbColourId, juce::Colour(textColour));
    groupSlider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(textColour));
    groupSlider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff202630));
    groupSlider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(panelEdgeColour));
    addAndMakeVisible(groupSlider);

    modeAttachment = std::make_unique<ComboAttachment>(processor.parameters, "mode", modeBox);
    viewAttachment = std::make_unique<ComboAttachment>(processor.parameters, "view", viewBox);
    elementAttachment = std::make_unique<ComboAttachment>(processor.parameters, "element", elementBox);
    groupAttachment = std::make_unique<SliderAttachment>(
        processor.parameters, "referenceGroup", groupSlider);

    setSize(900, 720);
    resetMeterHistory();
    startTimerHz(30);
}

void GainZero2AudioProcessorEditor::configureCombo(
    juce::ComboBox& box, const juce::StringArray& items)
{
    box.addItemList(items, 1);
    box.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff202630));
    box.setColour(juce::ComboBox::textColourId, juce::Colour(textColour));
    box.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff394453));
    box.setColour(juce::ComboBox::arrowColourId, juce::Colour(accentColour));
    addAndMakeVisible(box);
}

juce::String GainZero2AudioProcessorEditor::dbText(float value)
{
    return value <= -99.9f ? "-inf dBFS" : juce::String(value, 1) + " dBFS";
}

void GainZero2AudioProcessorEditor::resetMeterHistory() noexcept
{
    peakDb.fill(-100.0f);
    targetDb.fill(-100.0f);
    deviationDb.fill(0.0f);
    peakFresh.fill(false);
    targetFresh.fill(false);
    peakSequences.fill(0);
    referenceSequences.fill(0);
    peakLastSeenMs.fill(0);
    referenceLastSeenMs.fill(0);

    inputSequenceSeen = 0;
    inputLastSeenMs = 0;
    inputFresh = false;
    inputDb = -100.0f;
}

void GainZero2AudioProcessorEditor::refreshMeters()
{
    const auto mode = juce::roundToInt(parameterValue(processor, "mode"));
    const auto group = juce::jlimit(
        0, 15, juce::roundToInt(parameterValue(processor, "referenceGroup")) - 1);

    if (mode != lastMode || group != lastGroup)
    {
        resetMeterHistory();
        lastMode = mode;
        lastGroup = group;
    }

    const auto now = juce::Time::getMillisecondCounter();
    const auto inputSequence = processor.getInputSequence();

    if (inputSequence != inputSequenceSeen)
    {
        inputSequenceSeen = inputSequence;
        inputLastSeenMs = now;
        inputDb = processor.getInputPeakDbfs();
    }
    inputFresh = inputSequenceSeen != 0
        && static_cast<std::uint32_t>(now - inputLastSeenMs) <= staleAfterMs;

    auto& bus = gainzero::ReferenceBus::instance();
    const auto registryMode = mode == 0
        ? gainzero::RegistryMode::Manual
        : gainzero::RegistryMode::Sidechain;

    for (std::size_t i = 0; i < gainzero::elementCount; ++i)
    {
        const auto peak = bus.readElementPeak(
            registryMode, static_cast<std::uint32_t>(group), i);

        if (peak.available && peak.sequence != peakSequences[i])
        {
            peakSequences[i] = peak.sequence;
            peakLastSeenMs[i] = now;
            peakDb[i] = gainzero::peakToDbfs(peak.linearPeak);
        }

        peakFresh[i] = peakSequences[i] != 0
            && static_cast<std::uint32_t>(now - peakLastSeenMs[i]) <= staleAfterMs;

        gainzero::PeakSnapshot reference;
        if (mode == 0)
        {
            // Manual Intelligent: every element is referenced to the shared Kick.
            reference = bus.readElementPeak(
                gainzero::RegistryMode::Manual, static_cast<std::uint32_t>(group),
                static_cast<std::size_t>(gainzero::ElementId::Kick));
        }
        else
        {
            // Sidechain: each strip uses the actual Kick bus entering its own
            // sidechain input, not a simulated or global substitute.
            reference = bus.readSidechainReference(
                static_cast<std::uint32_t>(group), i);
        }

        if (reference.available && reference.sequence != referenceSequences[i])
        {
            referenceSequences[i] = reference.sequence;
            referenceLastSeenMs[i] = now;
        }

        const bool referenceFresh = referenceSequences[i] != 0
            && static_cast<std::uint32_t>(now - referenceLastSeenMs[i]) <= staleAfterMs;

        targetFresh[i] = referenceFresh;
        if (referenceFresh)
        {
            const auto referenceDb = gainzero::peakToDbfs(reference.linearPeak);
            const auto element = static_cast<gainzero::ElementId>(i);
            targetDb[i] = gainzero::calculateTargetDb(
                referenceDb, gainzero::getTargetOffsetDb(element));
            deviationDb[i] = peakFresh[i] ? peakDb[i] - targetDb[i] : 0.0f;
        }
        else
        {
            targetDb[i] = -100.0f;
            deviationDb[i] = 0.0f;
        }
    }

    const auto selected = static_cast<std::size_t>(juce::jlimit(
        0, static_cast<int>(gainzero::elementCount) - 1,
        juce::roundToInt(parameterValue(processor, "element"))));

    inputMeter.setText("INPUT   " + (inputFresh ? dbText(inputDb) : "waiting for signal"),
                       juce::dontSendNotification);

    const auto refTitle = mode == 0 ? "KICK REFERENCE   " : "SIDECHAIN KICK   ";
    referenceMeter.setText(juce::String(refTitle) + (targetFresh[selected]
        ? dbText(gainzero::dbfsToLinear(targetDb[selected]
            - gainzero::getTargetOffsetDb(static_cast<gainzero::ElementId>(selected))))
        : "waiting for signal"), juce::dontSendNotification);
}

void GainZero2AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(backgroundColour));

    // Header and warm accent line.
    g.setColour(juce::Colour(accentColour));
    g.fillRoundedRectangle(28.0f, 20.0f, 5.0f, 56.0f, 2.0f);

    g.setColour(juce::Colour(0xff222b35));
    g.fillRoundedRectangle(736.0f, 28.0f, 136.0f, 28.0f, 14.0f);
    g.setColour(juce::Colour(0xff79c4a9));
    g.fillEllipse(751.0f, 38.0f, 8.0f, 8.0f);
    g.setColour(juce::Colour(0xffc7d3df));
    g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
    g.drawText("LIVE ANALYSER", 765, 31, 98, 22, juce::Justification::centredLeft);

    drawPanel(g, { 28, 96, 412, 62 });
    drawPanel(g, { 460, 96, 412, 62 });
    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
    g.drawText("CHANNEL PEAK", 48, 105, 180, 15, juce::Justification::centredLeft);
    g.drawText("REFERENCE PEAK", 480, 105, 180, 15, juce::Justification::centredLeft);

    drawPanel(g, { 28, 176, 844, 145 });
    g.setColour(juce::Colour(accentColour));
    g.fillRoundedRectangle(44.0f, 190.0f, 3.0f, 113.0f, 1.5f);

    const auto mode = juce::roundToInt(parameterValue(processor, "mode"));
    const auto view = juce::roundToInt(parameterValue(processor, "view"));
    const auto selected = juce::jlimit(
        0, static_cast<int>(gainzero::elementCount) - 1,
        juce::roundToInt(parameterValue(processor, "element")));

    drawPanel(g, { 28, 340, 844, 350 });
    g.setColour(juce::Colour(textColour));
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText(view == 0 ? "MIX BALANCE  /  ALL ELEMENTS" : "ELEMENT FOCUS",
               48, 354, 420, 24, juce::Justification::centredLeft);

    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(9.0f)));
    g.drawText("TRAP / HIP-HOP STARTING PROFILE  •  LEVELS RELATIVE TO KICK",
               48, 379, 620, 18, juce::Justification::centredLeft);

    if (view == 0)
    {
        const int headerY = 405;
        g.setColour(juce::Colour(mutedColour));
        g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
        g.drawText("ELEMENT", 48, headerY, 142, 18, juce::Justification::centredLeft);
        g.drawText("TARGET", 197, headerY, 68, 18, juce::Justification::centredLeft);
        g.drawText("PEAK LEVEL  (dBFS)", 280, headerY, 390, 18,
                   juce::Justification::centredLeft);
        g.drawText("CURRENT", 689, headerY, 75, 18, juce::Justification::centredRight);
        g.drawText("DELTA", 775, headerY, 72, 18, juce::Justification::centredRight);

        constexpr int rowHeight = 22;
        const int firstY = 427;
        for (std::size_t i = 0; i < gainzero::elementCount; ++i)
        {
            const int y = firstY + static_cast<int>(i) * rowHeight;
            if (static_cast<int>(i) == selected)
            {
                g.setColour(juce::Colour(0xff252c36));
                g.fillRoundedRectangle(40.0f, static_cast<float>(y),
                                       820.0f, 20.0f, 5.0f);
            }

            g.setColour(static_cast<int>(i) == selected
                ? juce::Colour(accentColour) : juce::Colour(0xffcbd4df));
            g.setFont(juce::Font(juce::FontOptions(10.5f,
                static_cast<int>(i) == selected ? juce::Font::bold : juce::Font::plain)));
            g.drawText(gainzero::elements[i].name, 48, y, 142, rowHeight,
                       juce::Justification::centredLeft);

            g.setColour(juce::Colour(mutedColour));
            g.setFont(juce::Font(juce::FontOptions(9.5f)));
            g.drawText(targetFresh[i] ? dbText(targetDb[i]) : "—",
                       197, y, 68, rowHeight, juce::Justification::centredLeft);

            const float barX = 280.0f;
            const float barY = static_cast<float>(y + 7);
            const float barW = 390.0f;
            g.setColour(juce::Colour(0xff303946));
            g.fillRoundedRectangle(barX, barY, barW, 8.0f, 4.0f);

            if (peakFresh[i])
            {
                const auto fillW = barW * meterPosition(peakDb[i]);
                g.setColour(static_cast<int>(i) == selected
                    ? juce::Colour(accentColour) : juce::Colour(meterColour));
                g.fillRoundedRectangle(barX, barY, fillW, 8.0f, 4.0f);
            }

            if (targetFresh[i])
            {
                const auto markerX = barX + barW * meterPosition(targetDb[i]);
                g.setColour(juce::Colour(textColour));
                g.drawLine(markerX, barY - 3.0f, markerX, barY + 11.0f, 1.4f);
            }

            g.setColour(juce::Colour(textColour));
            g.setFont(juce::Font(juce::FontOptions(9.5f)));
            g.drawText(peakFresh[i] ? dbText(peakDb[i]) : "—",
                       689, y, 75, rowHeight, juce::Justification::centredRight);

            const auto delta = deviationDb[i];
            const auto deltaColour = !targetFresh[i] || !peakFresh[i]
                ? juce::Colour(mutedColour)
                : std::abs(delta) <= 1.0f ? juce::Colour(meterColour)
                : juce::Colour(accentColour);
            g.setColour(deltaColour);
            g.drawText(targetFresh[i] && peakFresh[i] ? signedDb(delta) : "—",
                       775, y, 72, rowHeight, juce::Justification::centredRight);
        }
    }
    else
    {
        const auto i = static_cast<std::size_t>(selected);
        const auto left = 55;
        const auto right = getWidth() - 55;

        g.setColour(juce::Colour(accentColour));
        g.setFont(juce::Font(juce::FontOptions(18.0f, juce::Font::bold)));
        g.drawText(gainzero::elements[i].name, left, 418, right - left, 32,
                   juce::Justification::centred);

        g.setColour(juce::Colour(mutedColour));
        g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
        g.drawText("CURRENT PEAK", left, 464, 230, 18, juce::Justification::centred);
        g.drawText("TARGET", getWidth() / 2 - 115, 464, 230, 18,
                   juce::Justification::centred);
        g.drawText("DEVIATION", right - 230, 464, 230, 18,
                   juce::Justification::centred);

        g.setColour(juce::Colour(textColour));
        g.setFont(juce::Font(juce::FontOptions(27.0f, juce::Font::bold)));
        g.drawText(peakFresh[i] ? dbText(peakDb[i]) : "—",
                   left, 482, 230, 48, juce::Justification::centred);

        g.setColour(juce::Colour(accentColour));
        g.drawText(targetFresh[i] ? dbText(targetDb[i]) : "—",
                   getWidth() / 2 - 115, 482, 230, 48,
                   juce::Justification::centred);

        const auto deltaColour = !peakFresh[i] || !targetFresh[i]
            ? juce::Colour(mutedColour)
            : std::abs(deviationDb[i]) <= 1.0f ? juce::Colour(meterColour)
            : juce::Colour(warningColour);
        g.setColour(deltaColour);
        g.drawText(peakFresh[i] && targetFresh[i] ? signedDb(deviationDb[i]) : "—",
                   right - 230, 482, 230, 48, juce::Justification::centred);

        const float barX = 105.0f;
        const float barY = 562.0f;
        const float barW = static_cast<float>(getWidth() - 210);
        g.setColour(juce::Colour(0xff303946));
        g.fillRoundedRectangle(barX, barY, barW, 16.0f, 8.0f);

        if (peakFresh[i])
        {
            g.setColour(juce::Colour(meterColour));
            g.fillRoundedRectangle(barX, barY,
                barW * meterPosition(peakDb[i]), 16.0f, 8.0f);
        }

        if (targetFresh[i])
        {
            const auto markerX = barX + barW * meterPosition(targetDb[i]);
            g.setColour(juce::Colour(textColour));
            g.drawLine(markerX, barY - 7.0f, markerX, barY + 23.0f, 2.0f);
        }

        g.setColour(juce::Colour(mutedColour));
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("-48 dBFS", static_cast<int>(barX), 589, 90, 18,
                   juce::Justification::centredLeft);
        g.drawText("+6 dBFS", static_cast<int>(barX + barW - 90), 589, 90, 18,
                   juce::Justification::centredRight);
    }

    g.setColour(juce::Colour(0xff718092));
    g.setFont(juce::Font(juce::FontOptions(8.5f)));
    g.drawText("TRANSPARENT METERING  •  NO AUDIO PROCESSING  •  UI UPDATE 30 Hz",
               48, 660, 700, 16, juce::Justification::centredLeft);
    g.drawText(mode == 0 ? "MANUAL" : "SIDECHAIN",
               760, 660, 86, 16, juce::Justification::centredRight);
}

void GainZero2AudioProcessorEditor::resized()
{
    title.setBounds(48, 22, 360, 38);
    subtitle.setBounds(50, 60, 590, 18);

    inputMeter.setBounds(48, 122, 370, 25);
    referenceMeter.setBounds(480, 122, 370, 25);

    modeLabel.setBounds(58, 188, 360, 16);
    modeBox.setBounds(58, 207, 360, 34);

    viewLabel.setBounds(466, 188, 360, 16);
    viewBox.setBounds(466, 207, 360, 34);

    elementLabel.setBounds(58, 263, 360, 16);
    elementBox.setBounds(58, 282, 360, 30);

    groupLabel.setBounds(466, 263, 360, 16);
    groupSlider.setBounds(466, 282, 360, 30);
}

void GainZero2AudioProcessorEditor::timerCallback()
{
    refreshMeters();
    repaint();
}
