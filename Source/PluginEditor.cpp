#include "PluginEditor.h"

using namespace katachi;
using namespace katachi::ui;

KatachiMainView::KatachiMainView (KatachiAudioProcessor& p)
    : processor (p), topBar (p, menus), eqPanel (p), bandPanel (p, menus), bottomBar (p)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);

    addAndMakeVisible (topBar);
    addAndMakeVisible (eqPanel);
    addChildComponent (bandPanel);
    addAndMakeVisible (bottomBar);

    auto& graph = eqPanel.getGraph();
    graph.onSelectBand = [this] (int band) { selectBand (band); };
    graph.onInteraction = [this] { menus.close(); };
    bandPanel.onSelectBand = [this] (int band) { selectBand (band); };
    topBar.onStateReplaced = [this] { refresh(); };

    setSize (kBaseWidth, kBaseHeight);
    selectBand (processor.selectedBand);
}

void KatachiMainView::selectBand (int band)
{
    const auto& refs = processor.getRefs();

    if (! juce::isPositiveAndBelow (band, kMaxBands) || ! refs.bands[(size_t) band].used->get())
        band = -1;

    processor.selectedBand = band;
    bandPanel.setBand (band);
    bandPanel.toFront (false);
}

void KatachiMainView::refresh()
{
    // The selected band may have disappeared (A/B switch, preset, automation, undo...).
    const int selected = processor.selectedBand;

    if (selected >= 0 && ! processor.getRefs().bands[(size_t) selected].used->get())
        selectBand (-1);
    else if (selected != bandPanel.getBand())
        selectBand (selected);

    eqPanel.getGraph().refresh();
    eqPanel.refresh();
    bandPanel.refresh();
    topBar.refresh();
}

void KatachiMainView::paint (juce::Graphics& g)
{
    g.fillAll (kotoba::paletteFor (*this).bg);
}

void KatachiMainView::resized()
{
    using namespace kotoba;
    constexpr int bottomRowHeight = 48;

    auto area = getLocalBounds();
    topBar.setBounds (area.removeFromTop (PluginHeader::preferredHeight));

    area = area.reduced (space::lg, space::md);
    bottomBar.setBounds (area.removeFromBottom (bottomRowHeight));
    area.removeFromBottom (space::md);
    eqPanel.setBounds (area);

    // Floating band panel: centred on the graph, just above its frequency labels.
    const auto& graph = eqPanel.getGraph();
    const auto graphArea = getLocalArea (&graph, graph.getLocalBounds());
    bandPanel.setBounds (graphArea.getCentreX() - BandPanel::kWidth / 2, graphArea.getBottom() - 30 - BandPanel::kHeight,
                         BandPanel::kWidth, BandPanel::kHeight);
}

bool KatachiMainView::keyPressed (const juce::KeyPress& key)
{
    const int selected = processor.selectedBand;

    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && selected >= 0)
    {
        params::deleteBand (processor.getRefs(), selected);
        selectBand (-1);
        return true;
    }

    if (key == juce::KeyPress::escapeKey)
    {
        if (menus.isOpen())
            menus.close();
        else
            selectBand (-1);

        return true;
    }

    return false;
}

//==================================================================================================
KatachiAudioProcessorEditor::KatachiAudioProcessorEditor (KatachiAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      view (p),
      vblank (this, [this] { view.refresh(); })
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (view);

    // Fixed aspect ratio, from 75 % to 200 % of the reference size.
    setResizable (true, true);
    setResizeLimits (kBaseWidth * 3 / 4, kBaseHeight * 3 / 4, kBaseWidth * 2, kBaseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) kBaseWidth / (double) kBaseHeight);

    const float scale = juce::jlimit (0.75f, 2.0f, processor.editorScale.load());
    setSize (juce::roundToInt ((float) kBaseWidth * scale), juce::roundToInt ((float) kBaseHeight * scale));
}

KatachiAudioProcessorEditor::~KatachiAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void KatachiAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (lookAndFeel.palette().bg);
}

void KatachiAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) kBaseWidth;
    view.setTransform (juce::AffineTransform::scale (scale));
    view.setBounds (0, 0, kBaseWidth, kBaseHeight);
    processor.editorScale = scale;
}
