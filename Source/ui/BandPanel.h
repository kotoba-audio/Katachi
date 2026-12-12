#pragma once

#include "Controls.h"
#include "Dropdown.h"
#include "Knob.h"
#include "PluginProcessor.h"

namespace katachi::ui
{
/** Floating panel of the selected band: on/off switch, band / shape / slope menus,
    FREQ / GAIN / Q knobs, "more" menu and close button. Menus open upwards.
    Drawn like a design-system module: paper, ink frame, hairline column dividers. */
class BandPanel final : public juce::Component
{
public:
    static constexpr int kWidth = 620, kHeight = 124;

    BandPanel (KatachiAudioProcessor& processor, MenuHost& menus);

    /** Shows the given band (or hides the panel with -1). */
    void setBand (int band);
    int getBand() const noexcept { return band; }

    /** Per-frame update of labels that follow the parameters. */
    void refresh();

    std::function<void (int)> onSelectBand; // -1 closes the panel

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showBandMenu();
    void showShapeMenu();
    void showSlopeMenu();
    void showMoreMenu();
    void updateLabels();

    const params::Refs& refs;
    MenuHost& menus;
    int band = -1;

    juce::ToggleButton power;
    DropdownButton bandButton, shapeButton, slopeButton;
    Knob freqKnob { "Freq", kotoba::Knob::Size::medium, false };
    Knob gainKnob { "Gain", kotoba::Knob::Size::medium, true };
    Knob qKnob { "Q", kotoba::Knob::Size::medium, false };

    int leftDivider = 0, rightDivider = 0;
    IconButton more { IconButton::Icon::More }, close { IconButton::Icon::Close };

    BandParams shown;
    bool shownValid = false;
};
} // namespace katachi::ui
