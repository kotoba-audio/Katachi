#include "BottomBar.h"

namespace katachi::ui
{
namespace
{
    juce::StringArray rangeLabels()
    {
        juce::StringArray labels;

        for (const int r : params::kDisplayRanges)
            labels.add (juce::String::fromUTF8 ("\xc2\xb1") + juce::String (r));

        return labels;
    }
} // namespace

BottomBar::BottomBar (KatachiAudioProcessor& p) : range (rangeLabels())
{
    const auto& refs = p.getRefs();

    for (auto* c : std::initializer_list<juce::Component*> { &analyzer, &range, &phase, &output })
        addAndMakeVisible (c);

    analyzer.attach (*refs.analyzerMode);
    range.attach (*refs.displayRange);
    phase.attach (*refs.phaseMode);
    output.attach (refs.outputGain);
    output.formatValue = [] (float v) { return params::formatGain (v); };
    output.parseValue = [] (const juce::String& t) { return params::parseNumber (t); };
}

void BottomBar::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);
    g.setColour (palette::border);
    g.fillRect (0, 0, getWidth(), 1);

    g.setFont (uiFont (10.0f, Weight::SemiBold, 0.12f));
    g.setColour (palette::textSecondary);
    g.drawText ("ANALYZER", analyzerLabel, juce::Justification::centredLeft, false);
    g.drawText ("RANGE", rangeLabel, juce::Justification::centredLeft, false);
    g.drawText ("OUTPUT", outputLabel, juce::Justification::centredLeft, false);
}

void BottomBar::resized()
{
    const int h = 24, y = (getHeight() - h) / 2 + 1;
    auto row = juce::Rectangle<int> (20, y, getWidth() - 40, h);

    analyzerLabel = row.removeFromLeft (70);
    analyzer.setBounds (row.removeFromLeft (150));
    row.removeFromLeft (28);
    rangeLabel = row.removeFromLeft (50);
    range.setBounds (row.removeFromLeft (176));

    output.setBounds (row.removeFromRight (96).withSizeKeepingCentre (96, 32));
    row.removeFromRight (8);
    outputLabel = row.removeFromRight (56);
    row.removeFromRight (28);
    phase.setBounds (row.removeFromRight (330));
}
} // namespace katachi::ui
