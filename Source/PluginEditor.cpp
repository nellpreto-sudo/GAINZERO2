#include "PluginEditor.h"

#include <cmath>

namespace
{
constexpr int designWidth = 1440;
constexpr int designHeight = 960;

constexpr auto backgroundColour = 0xff080d11;
constexpr auto panelColour = 0xff111a21;
constexpr auto panelInnerColour = 0xff0b1218;
constexpr auto panelEdgeColour = 0xff2a414c;
constexpr auto textColour = 0xffedf6fa;
constexpr auto mutedColour = 0xff8da2ae;
constexpr auto greenColour = 0xff00e59b;
constexpr auto magentaColour = 0xffff3b8d;
constexpr auto yellowColour = 0xffffcf24;
constexpr auto cyanColour = 0xff18c9ec;
constexpr auto purpleColour = 0xffbb61ec;
constexpr auto warningColour = 0xffff846d;
constexpr std::uint32_t staleAfterMs = 1200;

float dbPosition(float db) noexcept
{
    return juce::jlimit(0.0f, 1.0f, (db + 36.0f) / 36.0f);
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

juce::Colour elementColour(std::size_t index)
{
    switch (index)
    {
        case 0: case 1: return juce::Colour(magentaColour);
        case 2: case 5: case 7: return juce::Colour(yellowColour);
        case 3: case 4: case 6: case 8: return juce::Colour(cyanColour);
        default: return juce::Colour(purpleColour);
    }
}

void drawPanel(juce::Graphics& g, juce::Rectangle<float> bounds,
               juce::Colour fill = juce::Colour(panelColour))
{
    g.setColour(fill);
    g.fillRoundedRectangle(bounds, 13.0f);
    g.setColour(juce::Colour(panelEdgeColour));
    g.drawRoundedRectangle(bounds, 13.0f, 1.1f);
}

void drawPill(juce::Graphics& g, juce::Rectangle<float> bounds,
              juce::Colour colour, bool active)
{
    g.setColour(active ? colour.withAlpha(0.14f) : juce::Colour(0xff18222b));
    g.fillRoundedRectangle(bounds, bounds.getHeight() * 0.5f);
    g.setColour(active ? colour : juce::Colour(0xff3d4a55));
    g.drawRoundedRectangle(bounds, bounds.getHeight() * 0.5f,
                           active ? 1.8f : 1.0f);
}

void drawPeakMeter(juce::Graphics& g, float db,
                   juce::Rectangle<float> bounds, bool available, bool fresh)
{
    constexpr int segments = 28;
    constexpr float gap = 3.0f;
    const float segmentHeight = (bounds.getHeight() - gap * (segments - 1)) / segments;
    const float amount = available ? dbPosition(db) : 0.0f;
    const int lit = juce::roundToInt(amount * segments);

    for (int n = 0; n < segments; ++n)
    {
        const auto y = bounds.getBottom() - segmentHeight - n * (segmentHeight + gap);
        const auto segment = juce::Rectangle<float>(bounds.getX(), y,
                                                     bounds.getWidth(), segmentHeight);
        g.setColour(juce::Colour(0xff24303a));
        g.fillRoundedRectangle(segment, 2.0f);

        if (n < lit)
        {
            const auto colour = n > 24 ? juce::Colour(warningColour)
                : n > 20 ? juce::Colour(yellowColour)
                : juce::Colour(greenColour);
            g.setColour(fresh ? colour : colour.withAlpha(0.35f));
            g.fillRoundedRectangle(segment, 2.0f);
        }
    }
}
}

GainZero2AudioProcessorEditor::GainZero2AudioProcessorEditor(
    GainZero2AudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setResizable(true, true);
    setResizeLimits(900, 600, 1800, 1200);
    if (auto* editorBounds = getConstrainer())
        editorBounds->setFixedAspectRatio(1.5);
    setSize(1080, 720);

    title.setText("GAINZERO", juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centredLeft);
    title.setFont(juce::Font(juce::FontOptions(42.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colour(textColour));

    subtitle.setText("TABELA DE MIX  •  PICO ALVO POR ELEMENTO",
                     juce::dontSendNotification);
    subtitle.setJustificationType(juce::Justification::centredLeft);
    subtitle.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    subtitle.setColour(juce::Label::textColourId, juce::Colour(mutedColour));

    byline.setText("by Nizzorhouxxy Beatz", juce::dontSendNotification);
    byline.setJustificationType(juce::Justification::centredRight);
    byline.setFont(juce::Font(juce::FontOptions(13.0f)));
    byline.setColour(juce::Label::textColourId, juce::Colour(textColour));

    referenceTitle.setText("KICK REFERÊNCIA (PICO)", juce::dontSendNotification);
    inputTitle.setText("PICO DO CANAL", juce::dontSendNotification);
    for (auto* label : { &referenceTitle, &inputTitle })
    {
        label->setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        label->setColour(juce::Label::textColourId, juce::Colour(mutedColour));
    }

    for (auto* label : { &referenceValue, &inputValue })
    {
        label->setFont(juce::Font(juce::FontOptions(27.0f, juce::Font::bold)));
        label->setColour(juce::Label::textColourId, juce::Colour(greenColour));
    }

    elementLabel.setText("ELEMENTO A MEDIR", juce::dontSendNotification);
    groupLabel.setText("REFERENCE GROUP", juce::dontSendNotification);
    for (auto* label : { &elementLabel, &groupLabel })
    {
        label->setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        label->setColour(juce::Label::textColourId, juce::Colour(mutedColour));
        addAndMakeVisible(*label);
    }

    juce::StringArray names;
    for (const auto& element : gainzero::elements)
        names.add(element.name);
    configureCombo(elementBox, names);

    configureCombo(uiScaleBox,
        { "65%", "70%", "75%", "80%", "90%", "100%", "110%", "120%", "125%", "CUSTOM" });
    uiScaleBox.setSelectedId(3, juce::dontSendNotification);
    uiScaleBox.onChange = [this]
    {
        constexpr std::array<int, 9> scales {{ 65, 70, 75, 80, 90, 100, 110, 120, 125 }};
        const auto id = uiScaleBox.getSelectedId();
        if (id >= 1 && id <= static_cast<int>(scales.size()))
        {
            const auto scale = static_cast<float>(scales[static_cast<std::size_t>(id - 1)])
                / 100.0f;
            setSize(juce::roundToInt(designWidth * scale),
                    juce::roundToInt(designHeight * scale));
        }
    };

    groupSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    groupSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 26);
    groupSlider.setRange(1, 16, 1);
    groupSlider.setColour(juce::Slider::trackColourId, juce::Colour(greenColour));
    groupSlider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff293943));
    groupSlider.setColour(juce::Slider::thumbColourId, juce::Colour(textColour));
    groupSlider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(textColour));
    groupSlider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff17232b));
    groupSlider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(panelEdgeColour));
    addAndMakeVisible(groupSlider);

    styleButton(manualButton);
    styleButton(sidechainButton);
    styleButton(compareButton);
    styleButton(focusButton);
    styleButton(resetButton);

    resetButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff39232a));
    resetButton.setColour(juce::TextButton::textColourOffId, juce::Colour(warningColour));
    resetButton.onClick = [this]
    {
        const auto mode = juce::roundToInt(parameterValue(processor, "mode"));
        const auto group = static_cast<std::uint32_t>(juce::jlimit(
            0, 15, juce::roundToInt(parameterValue(processor, "referenceGroup")) - 1));
        const auto registryMode = mode == 0
            ? gainzero::RegistryMode::Manual : gainzero::RegistryMode::Sidechain;

        gainzero::ReferenceBus::instance().resetPeakHolds(registryMode, group);
        resetMeterHistory();
        refreshMeters();
        repaint();
    };

    manualButton.onClick = [this] { setChoiceParameter("mode", 0); };
    sidechainButton.onClick = [this] { setChoiceParameter("mode", 1); };
    compareButton.onClick = [this] { setChoiceParameter("view", 0); };
    focusButton.onClick = [this] { setChoiceParameter("view", 1); };

    elementAttachment = std::make_unique<ComboAttachment>(
        processor.parameters, "element", elementBox);
    groupAttachment = std::make_unique<SliderAttachment>(
        processor.parameters, "referenceGroup", groupSlider);

    resetMeterHistory();
    resized();
    startTimerHz(30);
}

void GainZero2AudioProcessorEditor::styleButton(juce::TextButton& button)
{
    button.setClickingTogglesState(false);
    button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff18232b));
    button.setColour(juce::TextButton::buttonOnColourId,
                     juce::Colour(greenColour).withAlpha(0.20f));
    button.setColour(juce::TextButton::textColourOffId, juce::Colour(textColour));
    button.setColour(juce::TextButton::textColourOnId, juce::Colour(greenColour));
    button.setColour(juce::ComboBox::outlineColourId, juce::Colour(panelEdgeColour));
    button.setLookAndFeel(nullptr);
    addAndMakeVisible(button);
}

void GainZero2AudioProcessorEditor::configureCombo(
    juce::ComboBox& box, const juce::StringArray& items)
{
    box.addItemList(items, 1);
    box.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff17232b));
    box.setColour(juce::ComboBox::textColourId, juce::Colour(textColour));
    box.setColour(juce::ComboBox::outlineColourId, juce::Colour(panelEdgeColour));
    box.setColour(juce::ComboBox::arrowColourId, juce::Colour(greenColour));
    addAndMakeVisible(box);
}

juce::String GainZero2AudioProcessorEditor::dbText(float value)
{
    return value <= -99.9f ? "-inf dBFS" : juce::String(value, 1) + " dBFS";
}

void GainZero2AudioProcessorEditor::setChoiceParameter(const char* parameterId,
                                                        int choice)
{
    if (auto* parameter = processor.parameters.getParameter(parameterId))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(
            static_cast<float>(choice)));
}

void GainZero2AudioProcessorEditor::resetMeterHistory() noexcept
{
    peakDb.fill(-100.0f);
    targetDb.fill(-100.0f);
    referenceDb.fill(-100.0f);
    deviationDb.fill(0.0f);
    peakAvailable.fill(false);
    targetAvailable.fill(false);
    peakFresh.fill(false);
    targetFresh.fill(false);
    peakSequences.fill(0);
    referenceSequences.fill(0);
    peakLastSeenMs.fill(0);
    referenceLastSeenMs.fill(0);

    inputSequenceSeen = 0;
    inputLastSeenMs = 0;
    inputAvailable = false;
    inputFresh = false;
    inputDb = leftDb = rightDb = -100.0f;

    const auto mode = juce::roundToInt(parameterValue(processor, "mode"));
    const auto group = static_cast<std::uint32_t>(juce::jlimit(
        0, 15, juce::roundToInt(parameterValue(processor, "referenceGroup")) - 1));
    const auto registryMode = mode == 0
        ? gainzero::RegistryMode::Manual : gainzero::RegistryMode::Sidechain;
    lastHoldGeneration = gainzero::ReferenceBus::instance().getHoldGeneration(
        registryMode, group);
}

void GainZero2AudioProcessorEditor::refreshMeters()
{
    const auto mode = juce::roundToInt(parameterValue(processor, "mode"));
    const auto view = juce::roundToInt(parameterValue(processor, "view"));
    const auto group = juce::jlimit(
        0, 15, juce::roundToInt(parameterValue(processor, "referenceGroup")) - 1);
    const auto registryMode = mode == 0
        ? gainzero::RegistryMode::Manual : gainzero::RegistryMode::Sidechain;

    auto& bus = gainzero::ReferenceBus::instance();
    if (bus.getHoldGeneration(registryMode, static_cast<std::uint32_t>(group))
        != lastHoldGeneration)
        resetMeterHistory();

    if (mode != lastMode || group != lastGroup)
    {
        resetMeterHistory();
        lastMode = mode;
        lastGroup = group;
    }

    manualButton.setToggleState(mode == 0, juce::dontSendNotification);
    sidechainButton.setToggleState(mode == 1, juce::dontSendNotification);
    compareButton.setToggleState(view == 0, juce::dontSendNotification);
    focusButton.setToggleState(view == 1, juce::dontSendNotification);

    const auto now = juce::Time::getMillisecondCounter();
    const auto inputSequence = processor.getInputSequence();

    if (inputSequence != inputSequenceSeen)
    {
        inputSequenceSeen = inputSequence;
        const auto inputLinear = processor.getInputPeakLinear();
        if (inputLinear >= gainzero::minimumHeldPeak)
        {
            inputAvailable = true;
            inputLastSeenMs = now;
            inputDb = juce::jmax(inputDb, gainzero::peakToDbfs(inputLinear));

            const auto leftLinear = processor.getLeftPeakLinear();
            const auto rightLinear = processor.getRightPeakLinear();
            if (leftLinear >= gainzero::minimumHeldPeak)
                leftDb = juce::jmax(leftDb, gainzero::peakToDbfs(leftLinear));
            if (rightLinear >= gainzero::minimumHeldPeak)
                rightDb = juce::jmax(rightDb, gainzero::peakToDbfs(rightLinear));
        }
    }

    inputFresh = inputAvailable
        && static_cast<std::uint32_t>(now - inputLastSeenMs) <= staleAfterMs;
    for (std::size_t i = 0; i < gainzero::elementCount; ++i)
    {
        const auto peak = bus.readElementPeak(
            registryMode, static_cast<std::uint32_t>(group), i);

        if (peak.available)
        {
            peakAvailable[i] = true;
            if (peak.sequence != peakSequences[i])
            {
                peakSequences[i] = peak.sequence;
                peakLastSeenMs[i] = now;
                peakDb[i] = gainzero::peakToDbfs(peak.linearPeak);
            }
        }

        peakFresh[i] = peakAvailable[i]
            && static_cast<std::uint32_t>(now - peakLastSeenMs[i]) <= staleAfterMs;

        gainzero::PeakSnapshot reference;
        if (mode == 0)
        {
            reference = bus.readElementPeak(
                gainzero::RegistryMode::Manual, static_cast<std::uint32_t>(group),
                static_cast<std::size_t>(gainzero::ElementId::Kick));
        }
        else
        {
            reference = bus.readSidechainReference(
                static_cast<std::uint32_t>(group), i);
        }

        if (reference.available)
        {
            targetAvailable[i] = true;
            if (reference.sequence != referenceSequences[i])
            {
                referenceSequences[i] = reference.sequence;
                referenceLastSeenMs[i] = now;
                referenceDb[i] = gainzero::peakToDbfs(reference.linearPeak);
            }
        }

        targetFresh[i] = targetAvailable[i]
            && static_cast<std::uint32_t>(now - referenceLastSeenMs[i]) <= staleAfterMs;

        if (targetAvailable[i])
        {
            const auto element = static_cast<gainzero::ElementId>(i);
            targetDb[i] = gainzero::calculateTargetDb(
                referenceDb[i], gainzero::getTargetOffsetDb(element));
            deviationDb[i] = peakAvailable[i] ? peakDb[i] - targetDb[i] : 0.0f;
        }
    }

    const auto selected = static_cast<std::size_t>(juce::jlimit(
        0, static_cast<int>(gainzero::elementCount) - 1,
        juce::roundToInt(parameterValue(processor, "element"))));

    const auto refText = targetAvailable[selected]
        ? dbText(referenceDb[selected]) : "A aguardar sinal";
    referenceValue.setText(refText, juce::dontSendNotification);
    inputValue.setText(inputAvailable ? dbText(inputDb) : "A aguardar sinal",
                       juce::dontSendNotification);
}

bool GainZero2AudioProcessorEditor::targetReached(std::size_t index) const noexcept
{
    return index < gainzero::elementCount
        && peakAvailable[index] && targetAvailable[index]
        && std::abs(deviationDb[index]) <= 1.0f;
}

void GainZero2AudioProcessorEditor::drawElementList(juce::Graphics& g,
                                                     int selected)
{
    g.setColour(juce::Colour(textColour));
    g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    g.drawText("SELECCIONAR ELEMENTO", 1165, 405, 235, 24,
               juce::Justification::centredLeft);

    constexpr int rowTop = 442;
    constexpr int rowHeight = 41;

    for (std::size_t i = 0; i < gainzero::elementCount; ++i)
    {
        const int y = rowTop + static_cast<int>(i) * rowHeight;
        const auto colour = elementColour(i);
        const bool active = static_cast<int>(i) == selected;

        if (active)
        {
            g.setColour(colour.withAlpha(0.10f));
            g.fillRoundedRectangle(1155.0f, static_cast<float>(y),
                                   250.0f, 38.0f, 7.0f);
            g.setColour(colour);
            g.drawRoundedRectangle(1155.0f, static_cast<float>(y),
                                   250.0f, 38.0f, 7.0f, 1.5f);
        }
        else
        {
            g.setColour(juce::Colour(0xff29343c));
            g.drawLine(1162.0f, static_cast<float>(y + 39),
                       1400.0f, static_cast<float>(y + 39), 0.7f);
        }

        g.setColour(colour);
        g.fillEllipse(1167.0f, static_cast<float>(y + 13), 11.0f, 11.0f);

        g.setColour(active ? colour : juce::Colour(textColour));
        g.setFont(juce::Font(juce::FontOptions(11.5f,
            active ? juce::Font::bold : juce::Font::plain)));
        g.drawText(gainzero::elements[i].name, 1187, y + 4, 150, 17,
                   juce::Justification::centredLeft);

        g.setColour(juce::Colour(mutedColour));
        g.setFont(juce::Font(juce::FontOptions(9.5f)));
        const auto targetText = targetAvailable[i]
            ? "Alvo: " + juce::String(targetDb[i], 1) + " dB"
            : "Alvo: —";
        g.drawText(targetText, 1187, y + 21, 133, 14,
                   juce::Justification::centredLeft);

        g.setColour(peakAvailable[i]
            ? (peakFresh[i] ? juce::Colour(textColour) : juce::Colour(mutedColour))
            : juce::Colour(0xff46525b));
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText(peakAvailable[i] ? juce::String(peakDb[i], 1) + " dB"
                                    : "—",
                   1305, y + 10, 78, 20, juce::Justification::centredRight);

        const auto reached = targetReached(i);
        const auto glow = 0.35f + 0.65f
            * (0.5f + 0.5f * std::sin(targetPulsePhase));
        if (reached)
        {
            g.setColour(juce::Colour(greenColour).withAlpha(0.22f * glow));
            g.fillEllipse(1383.0f, static_cast<float>(y + 6), 25.0f, 25.0f);
        }
        g.setColour(reached ? juce::Colour(greenColour).withAlpha(glow)
                            : juce::Colour(0xff38464f));
        g.fillEllipse(1390.0f, static_cast<float>(y + 13), 11.0f, 11.0f);
        g.setColour(reached ? juce::Colour(textColour)
                            : juce::Colour(panelColour));
        g.drawEllipse(1390.0f, static_cast<float>(y + 13), 11.0f, 11.0f, 1.0f);
    }
}

void GainZero2AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(backgroundColour));

    const auto sx = static_cast<float>(getWidth()) / designWidth;
    const auto sy = static_cast<float>(getHeight()) / designHeight;
    g.addTransform(juce::AffineTransform::scale(sx, sy));

    // Branded header from the approved GainZero neon dashboard concept.
    g.setColour(juce::Colour(greenColour));
    g.fillRoundedRectangle(25.0f, 24.0f, 9.0f, 72.0f, 4.0f);
    g.setColour(juce::Colour(greenColour).withAlpha(0.14f));
    g.fillRoundedRectangle(23.0f, 22.0f, 13.0f, 76.0f, 5.0f);

    g.setColour(juce::Colour(textColour));
    g.setFont(juce::Font(juce::FontOptions(46.0f, juce::Font::bold)));
    g.drawText("GAIN", 55, 20, 135, 52, juce::Justification::centredLeft);
    g.setColour(juce::Colour(greenColour));
    g.drawText("ZERO", 188, 20, 145, 52, juce::Justification::centredLeft);

    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("TABELA DE MIX  •  PICO ALVO POR ELEMENTO",
               58, 70, 600, 22, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xff1b4a43));
    g.fillRoundedRectangle(25.0f, 108.0f, 1390.0f, 2.0f, 1.0f);

    g.setColour(juce::Colour(textColour));
    g.setFont(juce::Font(juce::FontOptions(13.0f)));
    g.drawText("by Nizzorhouxxy Beatz", 1120, 26, 285, 25,
               juce::Justification::centredRight);
    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    g.drawText("UI SIZE", 1180, 70, 75, 22, juce::Justification::centredRight);

    // Three live summary cards.
    drawPanel(g, { 25.0f, 126.0f, 520.0f, 140.0f });
    drawPanel(g, { 560.0f, 126.0f, 475.0f, 140.0f });
    drawPanel(g, { 1050.0f, 126.0f, 365.0f, 140.0f });

    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("MODO DE OPERAÇÃO", 48, 137, 460, 18,
               juce::Justification::centredLeft);
    g.drawText("VISUALIZAÇÃO", 48, 205, 460, 16,
               juce::Justification::centredLeft);

    const auto mode = juce::roundToInt(parameterValue(processor, "mode"));
    const auto view = juce::roundToInt(parameterValue(processor, "view"));
    drawPill(g, { 48.0f, 158.0f, 226.0f, 38.0f },
             juce::Colour(greenColour), mode == 0);
    drawPill(g, { 284.0f, 158.0f, 226.0f, 38.0f },
             juce::Colour(cyanColour), mode == 1);
    drawPill(g, { 48.0f, 226.0f, 226.0f, 30.0f },
             juce::Colour(greenColour), view == 0);
    drawPill(g, { 284.0f, 226.0f, 226.0f, 30.0f },
             juce::Colour(yellowColour), view == 1);

    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("KICK REFERÊNCIA (PICO)", 588, 142, 420, 20,
               juce::Justification::centredLeft);

    g.setColour(juce::Colour(greenColour));
    g.setFont(juce::Font(juce::FontOptions(36.0f, juce::Font::bold)));
    g.drawText(referenceValue.getText(), 590, 171, 285, 55,
               juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xff263d3a));
    g.drawEllipse(900.0f, 167.0f, 74.0f, 74.0f, 4.0f);
    g.setColour(juce::Colour(greenColour));
    g.drawLine(937.0f, 178.0f, 937.0f, 194.0f, 2.0f);

    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("PICO DO CANAL", 1078, 142, 310, 20,
               juce::Justification::centredLeft);
    g.setColour(juce::Colour(greenColour));
    g.setFont(juce::Font(juce::FontOptions(31.0f, juce::Font::bold)));
    g.drawText(inputValue.getText(), 1078, 176, 315, 50,
               juce::Justification::centredLeft);

    // Compact assignment strip.
    drawPanel(g, { 25.0f, 280.0f, 1390.0f, 78.0f });
    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText("ELEMENTO A MEDIR", 50, 289, 400, 18,
               juce::Justification::centredLeft);
    g.drawText("REFERENCE GROUP", 720, 289, 490, 18,
               juce::Justification::centredLeft);

    // Main graph/table, dual peak meter and selector panel.
    drawPanel(g, { 25.0f, 374.0f, 955.0f, 500.0f });
    drawPanel(g, { 992.0f, 374.0f, 130.0f, 500.0f });
    drawPanel(g, { 1135.0f, 374.0f, 280.0f, 500.0f });

    g.setColour(juce::Colour(textColour));
    g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    g.drawText(view == 0 ? "BALANÇO DA MISTURA  /  TODOS OS ELEMENTOS"
                         : "FOCO INDIVIDUAL",
               50, 391, 700, 26, juce::Justification::centredLeft);

    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(9.5f)));
    g.drawText("PICO ACTUAL  •  ALVO FIXO  •  DESVIO EM dB",
               50, 419, 640, 18, juce::Justification::centredLeft);

    const int selected = juce::jlimit(
        0, static_cast<int>(gainzero::elementCount) - 1,
        juce::roundToInt(parameterValue(processor, "element")));

    if (view == 0)
    {
        g.setColour(juce::Colour(mutedColour));
        g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
        g.drawText("ELEMENTO", 52, 443, 180, 18, juce::Justification::centredLeft);
        g.drawText("NÍVEL / PICO (dBFS)", 260, 443, 560, 18,
                   juce::Justification::centredLeft);
        g.drawText("ALVO", 816, 443, 65, 18, juce::Justification::centredRight);
        g.drawText("Δ", 884, 443, 52, 18, juce::Justification::centredRight);
        g.drawText("OK", 935, 443, 25, 18, juce::Justification::centred);

        constexpr int rowHeight = 39;
        constexpr int rowTop = 467;
        const float barX = 262.0f;
        const float barWidth = 545.0f;

        // Vertical dBFS grid: -36 to 0 dBFS in 6 dB steps.
        for (int tick = 0; tick <= 6; ++tick)
        {
            const auto db = -36.0f + 6.0f * static_cast<float>(tick);
            const auto x = barX + barWidth * dbPosition(db);
            g.setColour(juce::Colour(0xff50606b).withAlpha(0.34f));
            g.drawLine(x, 464.0f, x, 858.0f, 0.7f);
            g.setColour(juce::Colour(mutedColour));
            g.setFont(juce::Font(juce::FontOptions(8.0f)));
            g.drawText(juce::String(static_cast<int>(db)),
                       static_cast<int>(x - 17.0f), 449, 34, 14,
                       juce::Justification::centred);
        }

        for (std::size_t i = 0; i < gainzero::elementCount; ++i)
        {
            const int y = rowTop + static_cast<int>(i) * rowHeight;
            const auto colour = elementColour(i);
            const bool active = static_cast<int>(i) == selected;

            if (active)
            {
                g.setColour(juce::Colour(0xff263039));
                g.fillRoundedRectangle(43.0f, static_cast<float>(y),
                                       916.0f, 35.0f, 6.0f);
                g.setColour(colour.withAlpha(0.75f));
                g.drawRoundedRectangle(43.0f, static_cast<float>(y),
                                       916.0f, 35.0f, 6.0f, 1.0f);
            }

            g.setColour(colour);
            g.fillRoundedRectangle(54.0f, static_cast<float>(y + 4),
                                   184.0f, 27.0f, 7.0f);
            g.setColour(juce::Colour(0xff091117));
            g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
            g.drawText(gainzero::elements[i].name, 64, y + 5, 164, 25,
                       juce::Justification::centredLeft);

            const float barY = static_cast<float>(y + 14);
            g.setColour(juce::Colour(0xff26343d));
            g.fillRoundedRectangle(barX, barY, barWidth, 8.0f, 4.0f);

            // Fixed target line and current peak are separate visual layers.
            if (targetAvailable[i])
            {
                const auto targetX = barX + barWidth * dbPosition(targetDb[i]);
                g.setColour(colour.withAlpha(0.90f));
                const float targetDashes[] { 4.0f, 3.0f };
                g.drawDashedLine(juce::Line<float>(targetX, barY - 7.0f,
                                                   targetX, barY + 15.0f),
                                 targetDashes, 2, 1.6f);
            }

            if (peakAvailable[i])
            {
                const auto currentX = barX + barWidth * dbPosition(peakDb[i]);
                g.setColour(colour.withAlpha(peakFresh[i] ? 0.85f : 0.32f));
                g.fillRoundedRectangle(barX, barY,
                    juce::jmax(2.0f, currentX - barX), 8.0f, 4.0f);
                g.setColour(juce::Colour(textColour));
                g.fillEllipse(currentX - 5.0f, barY - 2.5f, 13.0f, 13.0f);
                g.setColour(colour);
                g.fillEllipse(currentX - 2.5f, barY, 8.0f, 8.0f);
            }

            g.setColour(targetAvailable[i] ? colour : juce::Colour(mutedColour));
            g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
            g.drawText(targetAvailable[i] ? juce::String(targetDb[i], 1)
                                          : "—",
                       816, y + 5, 65, 24, juce::Justification::centredRight);

            const auto deltaColour = !targetAvailable[i] || !peakAvailable[i]
                ? juce::Colour(mutedColour)
                : std::abs(deviationDb[i]) <= 1.0f
                    ? juce::Colour(greenColour)
                    : std::abs(deviationDb[i]) <= 3.0f
                        ? juce::Colour(yellowColour)
                        : juce::Colour(warningColour);
            g.setColour(deltaColour);
            g.drawText(targetAvailable[i] && peakAvailable[i]
                ? signedDb(deviationDb[i]) : "—",
                884, y + 5, 52, 24, juce::Justification::centredRight);

            const auto reached = targetReached(i);
            const auto glow = 0.35f + 0.65f
                * (0.5f + 0.5f * std::sin(targetPulsePhase));
            if (reached)
            {
                g.setColour(juce::Colour(greenColour).withAlpha(0.24f * glow));
                g.fillEllipse(934.0f, static_cast<float>(y + 3), 24.0f, 24.0f);
            }
            g.setColour(reached ? juce::Colour(greenColour).withAlpha(glow)
                                : juce::Colour(0xff38464f));
            g.fillEllipse(940.0f, static_cast<float>(y + 10), 12.0f, 12.0f);
            g.setColour(reached ? juce::Colour(textColour)
                                : juce::Colour(panelColour));
            g.drawEllipse(940.0f, static_cast<float>(y + 10), 12.0f, 12.0f, 1.0f);
        }
    }
    else
    {
        const auto i = static_cast<std::size_t>(selected);
        const auto colour = elementColour(i);

        g.setColour(colour);
        g.setFont(juce::Font(juce::FontOptions(26.0f, juce::Font::bold)));
        g.drawText(gainzero::elements[i].name, 90, 490, 820, 42,
                   juce::Justification::centred);

        g.setColour(juce::Colour(mutedColour));
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText("PICO ACTUAL", 95, 555, 220, 20, juce::Justification::centred);
        g.drawText("ALVO RECOMENDADO", 390, 555, 220, 20,
                   juce::Justification::centred);
        g.drawText("DESVIO", 690, 555, 220, 20, juce::Justification::centred);

        g.setColour(juce::Colour(textColour));
        g.setFont(juce::Font(juce::FontOptions(31.0f, juce::Font::bold)));
        g.drawText(peakAvailable[i] ? dbText(peakDb[i]) : "—",
                   95, 580, 220, 50, juce::Justification::centred);

        g.setColour(colour);
        g.drawText(targetAvailable[i] ? dbText(targetDb[i]) : "—",
                   390, 580, 220, 50, juce::Justification::centred);

        const auto deltaColour = !targetAvailable[i] || !peakAvailable[i]
            ? juce::Colour(mutedColour)
            : std::abs(deviationDb[i]) <= 1.0f
                ? juce::Colour(greenColour)
                : juce::Colour(warningColour);
        g.setColour(deltaColour);
        g.drawText(targetAvailable[i] && peakAvailable[i]
            ? signedDb(deviationDb[i]) : "—",
            690, 580, 220, 50, juce::Justification::centred);

        const auto reached = targetReached(i);
        const auto glow = 0.35f + 0.65f
            * (0.5f + 0.5f * std::sin(targetPulsePhase));
        if (reached)
        {
            g.setColour(juce::Colour(greenColour).withAlpha(0.25f * glow));
            g.fillEllipse(816.0f, 542.0f, 42.0f, 42.0f);
        }
        g.setColour(reached ? juce::Colour(greenColour).withAlpha(glow)
                            : juce::Colour(0xff38464f));
        g.fillEllipse(828.0f, 554.0f, 18.0f, 18.0f);
        g.setColour(reached ? juce::Colour(textColour)
                            : juce::Colour(panelColour));
        g.drawEllipse(828.0f, 554.0f, 18.0f, 18.0f, 1.5f);
        g.setColour(reached ? juce::Colour(greenColour)
                            : juce::Colour(mutedColour));
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText(reached ? "ALVO ATINGIDO" : "A AJUSTAR",
                   690, 640, 220, 20, juce::Justification::centred);

        const juce::Rectangle<float> bar(95.0f, 700.0f, 820.0f, 22.0f);
        g.setColour(juce::Colour(0xff26343d));
        g.fillRoundedRectangle(bar, 11.0f);

        if (peakAvailable[i])
        {
            g.setColour(colour.withAlpha(peakFresh[i] ? 1.0f : 0.32f));
            g.fillRoundedRectangle(bar.withWidth(bar.getWidth()
                * dbPosition(peakDb[i])), 11.0f);
        }
        if (targetAvailable[i])
        {
            const auto markerX = bar.getX() + bar.getWidth() * dbPosition(targetDb[i]);
            g.setColour(juce::Colour(textColour));
            g.drawLine(markerX, bar.getY() - 12.0f,
                       markerX, bar.getBottom() + 12.0f, 2.0f);
        }

        g.setColour(juce::Colour(mutedColour));
        g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.drawText("-36 dBFS", 95, 732, 100, 18,
                   juce::Justification::centredLeft);
        g.drawText("0 dBFS", 815, 732, 100, 18,
                   juce::Justification::centredRight);
    }

    // Stereo L/R peak meter, driven by the actual main input channels.
    g.setColour(juce::Colour(textColour));
    g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    g.drawText("PICO", 1005, 398, 105, 22, juce::Justification::centred);
    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("L", 1012, 430, 42, 18, juce::Justification::centred);
    g.drawText("R", 1060, 430, 42, 18, juce::Justification::centred);

    drawPeakMeter(g, leftDb, { 1016.0f, 456.0f, 34.0f, 350.0f },
                  inputAvailable, inputFresh);
    drawPeakMeter(g, rightDb, { 1064.0f, 456.0f, 34.0f, 350.0f },
                  inputAvailable, inputFresh);

    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(9.0f)));
    g.drawText(inputAvailable ? dbText(inputDb) : "—",
               1000, 815, 115, 22, juce::Justification::centred);

    drawElementList(g, selected);

    // Footer and product identity.
    g.setColour(juce::Colour(0xff1b4a43));
    g.fillRoundedRectangle(25.0f, 890.0f, 1390.0f, 2.0f, 1.0f);
    g.setColour(juce::Colour(greenColour));
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawText("〽  GAINZERO", 48, 905, 260, 38,
               juce::Justification::centredLeft);

    g.setColour(juce::Colour(mutedColour));
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    const auto statusText = !inputAvailable ? "A aguardar sinal de áudio"
        : !inputFresh ? "PICOS RETIDOS  •  clique RESET PICOS para limpar"
        : mode == 1 && !targetAvailable[static_cast<std::size_t>(selected)]
            ? "Ligue o Kick ao bus Sidechain para receber a referência"
            : "Peak Hold activo  •  luz verde = alvo encontrado";
    g.drawText(statusText, 360, 910, 700, 25,
               juce::Justification::centred);

    g.setColour(juce::Colour(greenColour));
    g.drawRoundedRectangle(1190.0f, 902.0f, 68.0f, 31.0f, 5.0f, 1.4f);
    g.setColour(juce::Colour(textColour));
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText("VST3", 1190, 902, 68, 31, juce::Justification::centred);

    g.setColour(juce::Colour(greenColour));
    g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
    g.drawText("X", 1280, 899, 34, 34, juce::Justification::centred);
    g.setColour(juce::Colour(textColour));
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText("X-Skwad Muzik", 1313, 905, 95, 24,
               juce::Justification::centredLeft);
}

void GainZero2AudioProcessorEditor::resized()
{
    const auto sx = static_cast<float>(getWidth()) / designWidth;
    const auto sy = static_cast<float>(getHeight()) / designHeight;
    const auto setScaledBounds = [sx, sy](juce::Component& component,
                                          int x, int y, int w, int h)
    {
        component.setBounds(juce::roundToInt(x * sx),
                            juce::roundToInt(y * sy),
                            juce::roundToInt(w * sx),
                            juce::roundToInt(h * sy));
    };

    setScaledBounds(elementLabel, 50, 289, 400, 18);
    setScaledBounds(elementBox, 50, 310, 565, 36);
    setScaledBounds(groupLabel, 720, 289, 490, 18);
    setScaledBounds(groupSlider, 720, 310, 660, 36);

    setScaledBounds(manualButton, 48, 158, 226, 38);
    setScaledBounds(sidechainButton, 284, 158, 226, 38);
    setScaledBounds(compareButton, 48, 226, 226, 30);
    setScaledBounds(focusButton, 284, 226, 226, 30);
    setScaledBounds(resetButton, 1068, 902, 108, 31);
    setScaledBounds(uiScaleBox, 1260, 66, 145, 28);

    constexpr std::array<int, 9> scales {{ 65, 70, 75, 80, 90, 100, 110, 120, 125 }};
    const auto currentScale = static_cast<float>(getWidth()) / designWidth * 100.0f;
    int selectedId = 10; // CUSTOM
    for (std::size_t i = 0; i < scales.size(); ++i)
    {
        if (std::abs(currentScale - static_cast<float>(scales[i])) < 0.6f)
        {
            selectedId = static_cast<int>(i) + 1;
            break;
        }
    }
    uiScaleBox.setSelectedId(selectedId, juce::dontSendNotification);
}

void GainZero2AudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    const auto x = event.position.x * static_cast<float>(designWidth)
        / static_cast<float>(getWidth());
    const auto y = event.position.y * static_cast<float>(designHeight)
        / static_cast<float>(getHeight());

    // The right-hand element list is also a direct selector.
    if (x >= 1150.0f && x <= 1410.0f && y >= 442.0f && y < 852.0f)
    {
        const auto index = juce::jlimit(0, static_cast<int>(gainzero::elementCount) - 1,
            static_cast<int>((y - 442.0f) / 41.0f));

        if (auto* parameter = processor.parameters.getParameter("element"))
            parameter->setValueNotifyingHost(
                parameter->convertTo0to1(static_cast<float>(index)));
    }
}

void GainZero2AudioProcessorEditor::timerCallback()
{
    refreshMeters();
    targetPulsePhase += 0.10f;
    if (targetPulsePhase >= juce::MathConstants<float>::twoPi)
        targetPulsePhase -= juce::MathConstants<float>::twoPi;
    repaint();
}
