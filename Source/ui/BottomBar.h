#pragma once

#include "Controls.h"
#include "Knob.h"
#include "PluginProcessor.h"

namespace katachi::ui
{
/** Bottom row, after the EQ in the signal path: module 02 PHASE (Zero Latency / Natural Phase /
    Linear Phase) and module 03 OUTPUT (gain). Both are single-row panels: title and control in the header. */
class BottomBar final : public juce::Component
{
public:
    explicit BottomBar (KatachiAudioProcessor& processor);

    void resized() override;

private:
    kotoba::Panel phasePanel { "Phase", "02" }, outputPanel { "Output", "03" };
    ChoiceSegmented phase { params::phaseModeNames() };
    Knob output { "Output", 32, true };
};
} // namespace katachi::ui
