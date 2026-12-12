#include "EqPanel.h"

namespace katachi::ui
{
namespace
{
    juce::StringArray rangeLabels()
    {
        juce::StringArray labels;

        for (const int r : params::kDisplayRanges)
            labels.add (juce::String::fromUTF8 ("\xc2\xb1") + juce::String (r));

        return labels;
    }

    constexpr int kTitleGap = kotoba::space::xl;
} // namespace

EqPanel::EqPanel (KatachiAudioProcessor& p)
    : kotoba::Panel ("EQ", "01"), refs (p.getRefs()), graph (p), range (rangeLabels())
{
    addAndMakeVisible (graph);
    addAndMakeVisible (analyzer);
    addAndMakeVisible (range);

    analyzer.attach (*refs.analyzerMode);
    range.attach (*refs.displayRange);

    refresh();
}

void EqPanel::refresh()
{
    const int used = params::countUsedBands (refs);

    if (used != usedBands)
    {
        usedBands = used;
        repaint (counterArea);
    }
}

void EqPanel::paint (juce::Graphics& g)
{
    kotoba::Panel::paint (g);

    const auto& p = kotoba::paletteFor (*this);
    using namespace kotoba;

    // Band counter after the title: "4 / 8" in mono, then the word.
    auto counter = counterArea;
    const auto count = juce::String (usedBands) + " / " + juce::String (kMaxBands);
    g.setColour (p.text);
    drawText (g, *this, type::valueSm, count, counter, juce::Justification::centredLeft);
    counter.removeFromLeft (textWidth (*this, type::valueSm, count) + space::sm);
    g.setColour (p.textMuted);
    drawText (g, *this, type::label, "Bands", counter, juce::Justification::centredLeft);

    g.setColour (p.textMuted);
    drawText (g, *this, type::label, "Analyzer", analyzerLabel, juce::Justification::centredRight);
    drawText (g, *this, type::label, "Range", rangeLabel, juce::Justification::centredRight);
}

void EqPanel::resized()
{
    using namespace kotoba;

    // Header: number, title, counter on the left; analyzer and range on the right.
    const auto header = getHeaderArea();
    const int titleRight = header.getX() + space::lg - 1 + textWidth (*this, type::valueSm, "01") + space::sm
                           + textWidth (*this, type::heading, "EQ");
    counterArea = header.withLeft (titleRight + kTitleGap).withWidth (160);

    auto row = getHeaderAccessoryArea (header.getWidth() / 2);
    row = row.withSizeKeepingCentre (row.getWidth(), size::controlHeightCompact);

    range.setBounds (row.removeFromRight (range.getIdealWidth()));
    row.removeFromRight (space::sm);
    rangeLabel = row.removeFromRight (textWidth (*this, type::label, "Range"));
    row.removeFromRight (space::xl);
    analyzer.setBounds (row.removeFromRight (analyzer.getIdealWidth()));
    row.removeFromRight (space::sm);
    analyzerLabel = row.removeFromRight (textWidth (*this, type::label, "Analyzer"));

    graph.setBounds (getContentArea().reduced (space::md));
}
} // namespace katachi::ui
