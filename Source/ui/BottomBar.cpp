#include "BottomBar.h"

namespace katachi::ui
{
BottomBar::BottomBar (KatachiAudioProcessor& p)
{
    const auto& refs = p.getRefs();

    addAndMakeVisible (phasePanel);
    addAndMakeVisible (outputPanel);
    phasePanel.addAndMakeVisible (phase);
    outputPanel.addAndMakeVisible (output);

    phase.attach (*refs.phaseMode);
    output.attach (refs.outputGain);
    output.formatValue = [] (float v) { return params::formatGain (v); };
    output.parseValue = [] (const juce::String& t) { return params::parseNumber (t); };
}

void BottomBar::resized()
{
    using namespace kotoba;
    auto area = getLocalBounds();

    outputPanel.setBounds (area.removeFromRight (280));
    area.removeFromRight (space::md);
    phasePanel.setBounds (area);

    for (auto* panel : { &phasePanel, &outputPanel })
        panel->setHeaderHeight (panel->getHeight() - 1); // header only: the frame closes under it

    const auto phaseRow = phasePanel.getHeaderAccessoryArea (phase.getIdealWidth());
    phase.setBounds (phaseRow.withSizeKeepingCentre (phaseRow.getWidth(), size::controlHeightCompact));

    output.setBounds (outputPanel.getHeaderAccessoryArea (120));
}
} // namespace katachi::ui
