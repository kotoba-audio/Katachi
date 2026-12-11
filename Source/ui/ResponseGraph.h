#pragma once

#include "LookAndFeel.h"
#include "PluginProcessor.h"

namespace katachi::ui
{
/** The EQ graph: log frequency axis, spectrum, per-band and total curves, draggable nodes.

    Curves are computed from FilterMath (the same coefficients as the DSP), only for the bands that
    changed. refresh() is called once per frame and repaints only when something moved. */
class ResponseGraph final : public juce::Component
{
public:
    explicit ResponseGraph (KatachiAudioProcessor& processor);
    ~ResponseGraph() override;

    /** Called once per frame (vblank): pulls the analyzer, checks the parameters, repaints if needed. */
    void refresh();

    /** Called when the user selects a band on the graph (-1: none). */
    std::function<void (int)> onSelectBand;

    /** Called on any click in the graph (the editor closes the open menu). */
    std::function<void()> onInteraction;

    juce::Rectangle<float> getPlotArea() const noexcept { return plot; }

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float freqToX (double f) const noexcept;
    double xToFreq (float x) const noexcept;
    float dbToY (double dB) const noexcept;
    double yToDb (float y) const noexcept;
    float spectrumToY (float dB) const noexcept;

    juce::Point<float> nodePosition (int band) const;
    int hitTestNode (juce::Point<float> p) const;

    void rebuildColumns();
    void rebuildBand (int band);
    void rebuildCurvePaths();
    void updateSpectrum (bool newFrame);

    void drawGrid (juce::Graphics&);
    void drawNodes (juce::Graphics&);
    void drawTooltip (juce::Graphics&);

    void setBandValue (juce::RangedAudioParameter& param, float value);

    KatachiAudioProcessor& processor;
    const params::Refs& refs;

    juce::Rectangle<float> plot;

    // State the curves were computed for.
    EqSnapshot eq {};
    PhaseMode mode = PhaseMode::ZeroLatency;
    int rangeDb = 12;
    double sampleRate = 48000.0;
    int selected = -1;

    std::vector<float> columnX;
    std::vector<double> columnFreq;
    std::array<std::vector<float>, kMaxBands> bandDb;
    std::vector<float> totalDb;
    std::array<juce::Path, kMaxBands> bandPaths;
    juce::Path totalPath, selectedFill;

    // Spectrum.
    SpectrumAnalyzer analyzer;
    std::vector<float> spectrumTarget, spectrumShown;
    juce::Path spectrumFill;
    bool spectrumVisible = false;

    // Interaction.
    int hovered = -1;
    int dragBand = -1;
    bool dragFine = false;
    juce::Point<float> dragMouseStart, dragNodeStart;
};
} // namespace katachi::ui
