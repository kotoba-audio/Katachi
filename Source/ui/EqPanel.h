#pragma once

#include "Controls.h"
#include "PluginProcessor.h"
#include "ResponseGraph.h"

namespace katachi::ui
{
/** Module 01: the EQ. Header: band counter, ANALYZER Pre / Post / Off and display RANGE.
    Content: the response graph (the band panel floats over it, owned by the editor). */
class EqPanel final : public kotoba::Panel
{
public:
    explicit EqPanel (KatachiAudioProcessor& processor);

    ResponseGraph& getGraph() noexcept { return graph; }

    /** Per-frame update (band counter). */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    const params::Refs& refs;

    ResponseGraph graph;
    ChoiceSegmented analyzer { params::analyzerModeNames() };
    ChoiceSegmented range;

    int usedBands = -1;
    juce::Rectangle<int> counterArea, analyzerLabel, rangeLabel;
};
} // namespace katachi::ui
