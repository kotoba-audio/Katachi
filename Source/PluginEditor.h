#pragma once

#include "PluginProcessor.h"
#include "ui/BandPanel.h"
#include "ui/BottomBar.h"
#include "ui/Dropdown.h"
#include "ui/EqPanel.h"
#include "ui/ResponseGraph.h"
#include "ui/Theme.h"
#include "ui/TopBar.h"

/** Everything, laid out in logical pixels at the reference size (1200 x 720). */
class KatachiMainView final : public juce::Component
{
public:
    explicit KatachiMainView (KatachiAudioProcessor& processor);

    void selectBand (int band);
    int getSelectedBand() const noexcept { return processor.selectedBand; }

    /** Once per frame. */
    void refresh();

    katachi::ui::ResponseGraph& getGraph() noexcept { return eqPanel.getGraph(); }
    katachi::ui::BandPanel& getBandPanel() noexcept { return bandPanel; }

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    KatachiAudioProcessor& processor;
    katachi::ui::MenuHost menus { *this };
    katachi::ui::TopBar topBar;
    katachi::ui::EqPanel eqPanel;
    katachi::ui::BandPanel bandPanel;
    katachi::ui::BottomBar bottomBar;
};

class KatachiAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit KatachiAudioProcessorEditor (KatachiAudioProcessor&);
    ~KatachiAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    KatachiMainView& getMainView() noexcept { return view; }

private:
    KatachiAudioProcessor& processor;
    kotoba::LookAndFeel lookAndFeel; // the design system; declared before the components it draws
    KatachiMainView view;
    juce::VBlankAttachment vblank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KatachiAudioProcessorEditor)
};
