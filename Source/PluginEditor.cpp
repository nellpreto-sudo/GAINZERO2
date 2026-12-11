#include "PluginEditor.h"
#include "GainZeroModel.h"

namespace
{
juce::String dbText(float value)
{
    return value <= -99.9f ? "-inf dBFS" : juce::String(value, 1) + " dBFS";
}

float parameterValue(const GainZero2AudioProcessor& processor, const char* id)
{
    if (auto* value = processor.parameters.getRawParameterValue(id))
        return value->load(std::memory_order_relaxed);
    return 0.0f;
}
}

GainZero2AudioProcessorEditor::GainZero2AudioProcessorEditor(GainZero2AudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    title.setText("GAINZERO2", juce::dontSendNotification);
    title.setJustificationType(juce::Justification::centredLeft);
    title.setFont(juce::Font(juce::FontOptions(26.0f, juce::Font::bold)));
    addAndMakeVisible(title);

    inputMeter.setJustificationType(juce::Justification::centredLeft);
    inputMeter.setFont(juce::Font(juce::FontOptions(15.0f)));
    addAndMakeVisible(inputMeter);

    referenceMeter.setJustificationType(juce::Justification::centredLeft);
    referenceMeter.setFont(juce::Font(juce::FontOptions(15.0f)));
    addAndMakeVisible(referenceMeter);

    modeLabel.setText("OPERATION", juce::dontSendNotification);
    viewLabel.setText("VIEW", juce::dontSendNotification);
    elementLabel.setText("ELEMENT", juce::dontSendNotification);
    groupLabel.setText("REFERENCE GROUP", juce::dontSendNotification);

    for (auto* label : { &modeLabel, &viewLabel, &elementLabel, &groupLabel })
    {
        label->setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        label->setColour(juce::Label::textColourId, juce::Colour(0xff9aa4b2));
        addAndMakeVisible(*label);
    }

    configureCombo(modeBox, { "Manual Intelligent", "Sidechain" });
    configureCombo(viewBox, { "Compare All", "Individual Focus" });

    juce::StringArray names;
    for (const auto& element : gainzero::elements)
        names.add(element.name);
    configureCombo(elementBox, names);

    groupSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    groupSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
    groupSlider.setRange(1, 16, 1);
    addAndMakeVisible(groupSlider);

    modeAttachment = std::make_unique<ComboAttachment>(processor.parameters, "mode", modeBox);
    viewAttachment = std::make_unique<ComboAttachment>(processor.parameters, "view", viewBox);
    elementAttachment = std::make_unique<ComboAttachment>(processor.parameters, "element", elementBox);
    groupAttachment = std::make_unique<SliderAttachment>(processor.parameters, "referenceGroup", groupSlider);

    setSize(780, 590);
    startTimerHz(30);
}

void GainZero2AudioProcessorEditor::configureCombo(juce::ComboBox& box,
                                                    const juce::StringArray& items)
{
    box.addItemList(items, 1);
    box.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff202630));
    box.setColour(juce::ComboBox::textColourId, juce::Colour(0xffedf1f7));
    box.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff3a4350));
    addAndMakeVisible(box);
}

void GainZero2AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff111318));
    g.setColour(juce::Colour(0xff252a33));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(12.0f), 12.0f, 1.0f);

    auto chart = juce::Rectangle<int>(28, 270, getWidth() - 56, 270);
    g.setColour(juce::Colour(0xff1a2029));
    g.fillRoundedRectangle(chart.toFloat(), 10.0f);

    const auto group = static_cast<std::uint32_t>(
        juce::jlimit(1, 16, juce::roundToInt(parameterValue(processor, "referenceGroup"))) - 1);
    const auto view = juce::roundToInt(parameterValue(processor, "view"));
    const auto selected = juce::jlimit(0, static_cast<int>(gainzero::elementCount) - 1,
                                       juce::roundToInt(parameterValue(processor, "element")));

    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    const int rows = view == 0 ? static_cast<int>(gainzero::elementCount) : 1;
    const int rowHeight = 23;
    const int top = chart.getY() + 14;

    for (int row = 0; row < rows; ++row)
    {
        const auto index = view == 0 ? row : selected;
        float peak = 0.0f;
        const bool hasPeak = gainzero::ReferenceBus::instance().readElementPeak(
            group, static_cast<std::size_t>(index), peak);
        const float db = hasPeak ? gainzero::peakToDbfs(peak) : -100.0f;
        const int y = top + row * rowHeight;
        const bool highlighted = index == selected;

        g.setColour(highlighted ? juce::Colour(0xffe0a84b) : juce::Colour(0xffaab4c2));
        g.drawText(gainzero::getElementInfo(static_cast<gainzero::ElementId>(index)).name,
                   chart.getX() + 14, y, 145, rowHeight, juce::Justification::centredLeft);

        const auto barX = chart.getX() + 165;
        const auto barWidth = chart.getWidth() - 255;
        g.setColour(juce::Colour(0xff303946));
        g.fillRoundedRectangle(static_cast<float>(barX), static_cast<float>(y + 6),
                               static_cast<float>(barWidth), 10.0f, 4.0f);

        if (hasPeak)
        {
            const auto normalised = juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f);
            g.setColour(highlighted ? juce::Colour(0xffe0a84b) : juce::Colour(0xff55b6a8));
            g.fillRoundedRectangle(static_cast<float>(barX), static_cast<float>(y + 6),
                                   barWidth * normalised, 10.0f, 4.0f);
        }

        g.setColour(juce::Colour(0xffdce3ec));
        g.drawText(hasPeak ? dbText(db) : "—", barX + barWidth + 10, y,
                   78, rowHeight, juce::Justification::centredRight);
    }

    g.setColour(juce::Colour(0xff8f9baa));
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.drawText("LIVE PEAKS • dBFS • AUDIO IS NOT MODIFIED",
               chart.getX() + 14, chart.getBottom() - 24, chart.getWidth() - 28, 14,
               juce::Justification::centredLeft);
}

void GainZero2AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(28);
    title.setBounds(area.removeFromTop(48));
    area.removeFromTop(8);

    auto meterRow = area.removeFromTop(30);
    inputMeter.setBounds(meterRow.removeFromLeft(getWidth() / 2 - 30));
    referenceMeter.setBounds(meterRow);

    area.removeFromTop(16);
    auto row1 = area.removeFromTop(62);
    modeLabel.setBounds(row1.removeFromTop(18));
    modeBox.setBounds(row1.removeFromTop(34).removeFromLeft(330));

    auto row2 = area.removeFromTop(62);
    viewLabel.setBounds(row2.removeFromTop(18));
    viewBox.setBounds(row2.removeFromTop(34).removeFromLeft(330));

    auto row3 = area.removeFromTop(62);
    elementLabel.setBounds(row3.removeFromTop(18));
    elementBox.setBounds(row3.removeFromTop(34).removeFromLeft(330));

    auto row4 = area.removeFromTop(50);
    groupLabel.setBounds(row4.removeFromTop(18));
    groupSlider.setBounds(row4.removeFromTop(30).removeFromLeft(330));
}

void GainZero2AudioProcessorEditor::timerCallback()
{
    inputMeter.setText("INPUT  " + dbText(processor.getInputPeakDbfs()),
                       juce::dontSendNotification);

    float referenceDb = -100.0f;
    if (processor.getReferencePeakDbfs(referenceDb))
        referenceMeter.setText("KICK REFERENCE  " + dbText(referenceDb),
                               juce::dontSendNotification);
    else
        referenceMeter.setText("KICK REFERENCE  waiting for signal",
                               juce::dontSendNotification);

    repaint(20, 250, getWidth() - 40, 300);
}
