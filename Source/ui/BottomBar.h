#pragma once

#include "Controls.h"
#include "Knob.h"
#include "PluginProcessor.h"

namespace katachi::ui
{
/** 40 px bar: ANALYZER Pre / Post / Off, RANGE, phase mode, OUTPUT. */
class BottomBar final : public juce::Component
{
public:
    explicit BottomBar (KatachiAudioProcessor& processor);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    SegmentedControl analyzer { params::analyzerModeNames() };
    SegmentedControl range;
    SegmentedControl phase { params::phaseModeNames() };
    Knob output { "OUTPUT", 24.0f, true, Knob::Layout::Inline };

    juce::Rectangle<int> analyzerLabel, rangeLabel, outputLabel;
};
} // namespace katachi::ui
