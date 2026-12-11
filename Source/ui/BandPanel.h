#pragma once

#include "Controls.h"
#include "Dropdown.h"
#include "Knob.h"
#include "PluginProcessor.h"

namespace katachi::ui
{
/** Floating panel of the selected band (580 x 120): power, band / shape / slope menus,
    FREQ / GAIN / Q knobs, "more" menu and close button. Menus open upwards. */
class BandPanel final : public juce::Component
{
public:
    static constexpr int kWidth = 580, kHeight = 120;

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

    KatachiAudioProcessor& processor;
    const params::Refs& refs;
    MenuHost& menus;
    int band = -1;

    IconButton power { IconButton::Icon::Power };
    DropdownButton bandButton, shapeButton, slopeButton;
    Knob freqKnob { "FREQ", 50.0f, false };
    Knob gainKnob { "GAIN", 64.0f, true };
    Knob qKnob { "Q", 50.0f, false };
    IconButton more { IconButton::Icon::More }, close { IconButton::Icon::Close };

    BandParams shown;
    bool shownValid = false;
};
} // namespace katachi::ui
