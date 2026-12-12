#pragma once

#include "Controls.h"
#include "Dropdown.h"
#include "PluginProcessor.h"

namespace katachi::ui
{
/** The design system's plugin header (K, KATACHI カタチ, version) with Katachi's own controls on
    the right: preset menu, A | B, Copy A -> B, Reset. */
class TopBar final : public kotoba::PluginHeader
{
public:
    TopBar (KatachiAudioProcessor& processor, MenuHost& menus);

    /** Per-frame update (A/B, preset name). */
    void refresh();

    std::function<void()> onStateReplaced; // A/B switch, preset, reset: the editor re-validates its selection

    void resized() override;

private:
    void showPresetMenu();
    void savePreset();
    void loadPreset();

    KatachiAudioProcessor& processor;
    MenuHost& menus;

    DropdownButton presetButton;
    kotoba::Segmented abSelector { { "A", "B" } };
    juce::TextButton copyButton, resetButton { "Reset" };
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace katachi::ui
