#pragma once

#include "Controls.h"
#include "Dropdown.h"
#include "PluginProcessor.h"

namespace katachi::ui
{
/** 48 px bar: logo, preset menu, A | B, Copy A -> B, band counter, Reset. */
class TopBar final : public juce::Component
{
public:
    TopBar (KatachiAudioProcessor& processor, MenuHost& menus);

    /** Per-frame update (counter, A/B, preset name). */
    void refresh();

    std::function<void()> onStateReplaced; // A/B switch, preset, reset: the editor re-validates its selection

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showPresetMenu();
    void savePreset();
    void loadPreset();

    KatachiAudioProcessor& processor;
    MenuHost& menus;

    DropdownButton presetButton;
    SegmentedControl abSelector { { "A", "B" }, 12.0f };
    FlatButton copyButton, resetButton { "Reset" };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::String counterText;
    juce::Rectangle<int> counterArea;
};
} // namespace katachi::ui
