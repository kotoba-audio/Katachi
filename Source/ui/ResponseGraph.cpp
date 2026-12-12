#include "ResponseGraph.h"

namespace katachi::ui
{
namespace
{
    constexpr float kNodeRadius = 8.0f;          // kotoba::display::paintHandle with a label
    constexpr float kHitRadius = 12.0f;
    constexpr float kColumnStep = 2.0f;
    constexpr float kSpectrumTopDb = 6.0f, kSpectrumBottomDb = -84.0f;
    constexpr float kSpectrumTiltDbPerOct = 3.0f; // pink noise reads flat
    constexpr float kSpectrumEase = 0.35f;        // per-frame display smoothing

    const double kLogRange = std::log (kMaxFreq / kMinFreq);

    int gainStepFor (int range) { return range <= 6 ? 2 : (range <= 12 ? 3 : (range <= 18 ? 6 : 10)); }
} // namespace

ResponseGraph::ResponseGraph (KatachiAudioProcessor& p)
    : processor (p), refs (p.getRefs())
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
    sampleRate = processor.getCurrentSampleRate();
    analyzer.setSampleRate (sampleRate);
}

ResponseGraph::~ResponseGraph()
{
    processor.setAnalyzerConsumerActive (false);
}

//==================================================================================================
float ResponseGraph::freqToX (double f) const noexcept
{
    return plot.getX() + plot.getWidth() * (float) (std::log (std::max (f, 1.0) / kMinFreq) / kLogRange);
}

double ResponseGraph::xToFreq (float x) const noexcept
{
    return kMinFreq * std::exp (kLogRange * (double) ((x - plot.getX()) / plot.getWidth()));
}

float ResponseGraph::dbToY (double dB) const noexcept
{
    return plot.getCentreY() - (float) (dB / rangeDb) * plot.getHeight() * 0.5f;
}

double ResponseGraph::yToDb (float y) const noexcept
{
    return (double) ((plot.getCentreY() - y) / (plot.getHeight() * 0.5f)) * rangeDb;
}

float ResponseGraph::spectrumToY (float dB) const noexcept
{
    return juce::jmap (dB, kSpectrumBottomDb, kSpectrumTopDb, plot.getBottom(), plot.getY());
}

//==================================================================================================
void ResponseGraph::resized()
{
    // The whole component is the design system's display; axis labels sit inside it.
    plot = getLocalBounds().toFloat().reduced ((float) kotoba::size::border);
    rebuildColumns();
}

void ResponseGraph::rebuildColumns()
{
    columnX.clear();
    columnFreq.clear();

    for (float x = plot.getX(); x <= plot.getRight() + 0.01f; x += kColumnStep)
    {
        columnX.push_back (x);
        columnFreq.push_back (xToFreq (x));
    }

    spectrumTarget.assign (columnX.size(), kSpectrumBottomDb - 20.0f);
    spectrumShown.assign (columnX.size(), kSpectrumBottomDb - 20.0f);

    for (int b = 0; b < kMaxBands; ++b)
        rebuildBand (b);

    rebuildCurvePaths();
}

void ResponseGraph::rebuildBand (int band)
{
    auto& db = bandDb[(size_t) band];
    const auto& p = eq[(size_t) band];

    if (! p.used)
    {
        db.clear();
        return;
    }

    db.resize (columnFreq.size());
    const BandEvaluator evaluator (p, mode, sampleRate);

    for (size_t c = 0; c < columnFreq.size(); ++c)
        db[c] = (float) toDb (std::abs (evaluator.response (columnFreq[c])));
}

void ResponseGraph::rebuildCurvePaths()
{
    totalDb.assign (columnFreq.size(), 0.0f);

    for (int b = 0; b < kMaxBands; ++b)
        if (eq[(size_t) b].isAudible() && bandDb[(size_t) b].size() == totalDb.size())
            for (size_t c = 0; c < totalDb.size(); ++c)
                totalDb[c] += bandDb[(size_t) b][c];

    const float yMin = plot.getY() - 40.0f, yMax = plot.getBottom() + 40.0f;

    auto makePath = [&] (const std::vector<float>& values)
    {
        juce::Path path;

        for (size_t c = 0; c < values.size(); ++c)
        {
            const float y = juce::jlimit (yMin, yMax, dbToY (values[c]));

            if (c == 0)
                path.startNewSubPath (columnX[c], y);
            else
                path.lineTo (columnX[c], y);
        }

        return path;
    };

    for (int b = 0; b < kMaxBands; ++b)
        bandPaths[(size_t) b] = bandDb[(size_t) b].empty() ? juce::Path() : makePath (bandDb[(size_t) b]);

    totalPath = makePath (totalDb);

    selectedFill.clear();

    if (juce::isPositiveAndBelow (selected, kMaxBands) && ! bandDb[(size_t) selected].empty())
    {
        selectedFill = bandPaths[(size_t) selected];
        const float zero = dbToY (0.0);
        selectedFill.lineTo (columnX.back(), zero);
        selectedFill.lineTo (columnX.front(), zero);
        selectedFill.closeSubPath();
    }
}

//==================================================================================================
void ResponseGraph::refresh()
{
    bool needsRepaint = false;

    const auto newEq = refs.readEq();
    const auto newMode = refs.getPhaseMode();
    const int newRange = refs.getDisplayRangeDb();
    const double newRate = processor.getCurrentSampleRate();
    const int newSelected = processor.selectedBand;

    const bool everything = newMode != mode || newRate != sampleRate || newRange != rangeDb;
    mode = newMode;
    sampleRate = newRate;
    rangeDb = newRange;

    bool curvesChanged = everything;

    for (int b = 0; b < kMaxBands; ++b)
    {
        if (everything || newEq[(size_t) b] != eq[(size_t) b])
        {
            eq[(size_t) b] = newEq[(size_t) b];
            rebuildBand (b);
            curvesChanged = true;
        }
    }

    if (newSelected != selected)
    {
        selected = newSelected;
        curvesChanged = true;
    }

    if (curvesChanged)
    {
        rebuildCurvePaths();
        needsRepaint = true;
    }

    // Spectrum (refresh() only runs while the editor is on screen: vblank callbacks need a peer).
    const bool analyzerOn = refs.getAnalyzerMode() != params::AnalyzerMode::Off;
    auto& fifo = processor.getAnalyzerFifo();

    if (analyzerOn)
    {
        if (! spectrumVisible)
        {
            fifo.clear();
            analyzer.reset();
            spectrumVisible = true;
        }

        processor.setAnalyzerConsumerActive (true);
        analyzer.setSampleRate (sampleRate);
        const bool newFrame = analyzer.update (fifo);
        updateSpectrum (newFrame);
        needsRepaint = true;
    }
    else
    {
        processor.setAnalyzerConsumerActive (false);

        if (spectrumVisible)
        {
            spectrumVisible = false;
            spectrumFill.clear();
            std::fill (spectrumShown.begin(), spectrumShown.end(), kSpectrumBottomDb - 20.0f);
            needsRepaint = true;
        }
    }

    if (needsRepaint)
        repaint();
}

void ResponseGraph::updateSpectrum (bool newFrame)
{
    if (columnX.empty())
        return;

    if (newFrame)
    {
        const auto& mags = analyzer.getMagnitudesDb();
        const double binHz = sampleRate / SpectrumAnalyzer::kSize;
        const int lastBin = SpectrumAnalyzer::kNumBins - 1;

        for (size_t c = 0; c < columnX.size(); ++c)
        {
            const double f = columnFreq[c];
            const double lo = xToFreq (columnX[c] - kColumnStep * 0.5f) / binHz;
            const double hi = xToFreq (columnX[c] + kColumnStep * 0.5f) / binHz;
            float v;

            if (hi - lo < 1.0)
            {
                // Fewer than one bin per column: interpolate.
                const double b = std::min (f / binHz, (double) lastBin - 1.0);
                const int i = (int) b;
                const float t = (float) (b - i);
                v = mags[(size_t) i] + t * (mags[(size_t) i + 1] - mags[(size_t) i]);
            }
            else
            {
                // Several bins per column: keep the loudest.
                v = SpectrumAnalyzer::kFloorDb;

                for (int i = std::max (0, (int) std::ceil (lo)); i <= std::min (lastBin, (int) std::floor (hi)); ++i)
                    v = std::max (v, mags[(size_t) i]);
            }

            spectrumTarget[c] = v + kSpectrumTiltDbPerOct * (float) std::log2 (f / 1000.0);
        }
    }

    for (size_t c = 0; c < spectrumShown.size(); ++c)
        spectrumShown[c] += (spectrumTarget[c] - spectrumShown[c]) * kSpectrumEase;

    spectrumFill.clear();
    spectrumFill.startNewSubPath (columnX.front(), plot.getBottom());

    for (size_t c = 0; c < columnX.size(); ++c)
        spectrumFill.lineTo (columnX[c], juce::jlimit (plot.getY(), plot.getBottom(), spectrumToY (spectrumShown[c])));

    spectrumFill.lineTo (columnX.back(), plot.getBottom());
    spectrumFill.closeSubPath();
}

//==================================================================================================
void ResponseGraph::drawGrid (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    std::vector<kotoba::display::GridLine> verticals, horizontals;

    // Frequency lines: 1-9 x each decade, decades marked, the usual values labelled.
    for (double decade = 10.0; decade <= 10000.0; decade *= 10.0)
    {
        for (int m = 1; m <= 9; ++m)
        {
            const double f = decade * m;

            if (f <= kMinFreq || f >= kMaxFreq)
                continue;

            juce::String label;

            if (m == 1 || m == 2 || m == 5)
                label = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f);

            verticals.push_back ({ (freqToX (f) - plot.getX()) / plot.getWidth(), label, m == 1 });
        }
    }

    // Gain lines.
    const int step = gainStepFor (rangeDb);

    for (int dB = -rangeDb; dB <= rangeDb; dB += step)
    {
        const auto label = dB > 0 ? "+" + juce::String (dB)
                                  : (dB < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-dB) : juce::String ("0"));
        horizontals.push_back ({ (dbToY (dB) - plot.getY()) / plot.getHeight(), label, dB == 0 });
    }

    kotoba::display::paintGrid (g, plot, verticals, horizontals, p, kotoba::fontFor (*this, kotoba::type::valueSm));
}

juce::Point<float> ResponseGraph::nodePosition (int band) const
{
    const auto& p = eq[(size_t) band];
    const double gain = typeUsesGain (p.type) ? std::clamp (p.gainDb, (double) -rangeDb, (double) rangeDb) : 0.0;
    return { freqToX (p.freq), dbToY (gain) };
}

int ResponseGraph::hitTestNode (juce::Point<float> pos) const
{
    auto hits = [&] (int b)
    {
        return eq[(size_t) b].used && nodePosition (b).getDistanceFrom (pos) <= kHitRadius;
    };

    if (juce::isPositiveAndBelow (selected, kMaxBands) && hits (selected))
        return selected;

    for (int b = kMaxBands - 1; b >= 0; --b)
        if (hits (b))
            return b;

    return -1;
}

void ResponseGraph::drawNodes (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    const auto labelFont = kotoba::fontFor (*this, kotoba::type::valueSm);

    auto drawNode = [&] (int b)
    {
        const auto& band = eq[(size_t) b];
        const auto c = nodePosition (b);
        const bool isSelected = b == selected;
        const auto label = juce::String (b + 1);

        if (band.enabled || isSelected)
        {
            kotoba::display::paintHandle (g, c, p, isSelected, label, labelFont);
        }
        else
        {
            // Bypassed band: dashed muted ring (the design system has no "off" handle).
            const auto circle = juce::Rectangle<float> (kNodeRadius * 2.0f, kNodeRadius * 2.0f).withCentre (c);
            g.setColour (p.bg);
            g.fillEllipse (circle);

            juce::Path ring, dashed;
            ring.addEllipse (circle);
            const float dashes[] = { 2.5f, 2.5f };
            juce::PathStrokeType (1.5f).createDashedStroke (dashed, ring, dashes, 2);
            g.setColour (p.textMuted);
            g.fillPath (dashed);
            g.setFont (labelFont);
            g.drawText (label, circle, juce::Justification::centred, false);
        }

        if (b == hovered && ! isSelected)
        {
            g.setColour (p.line);
            g.drawEllipse (juce::Rectangle<float> (kNodeRadius * 2.0f + 6.0f, kNodeRadius * 2.0f + 6.0f).withCentre (c), 1.0f);
        }
    };

    for (int b = 0; b < kMaxBands; ++b)
        if (eq[(size_t) b].used && b != selected)
            drawNode (b);

    if (juce::isPositiveAndBelow (selected, kMaxBands) && eq[(size_t) selected].used)
        drawNode (selected);
}

void ResponseGraph::drawTooltip (juce::Graphics& g)
{
    if (! juce::isPositiveAndBelow (selected, kMaxBands) || ! eq[(size_t) selected].used)
        return;

    const auto& band = eq[(size_t) selected];
    juce::StringArray parts;
    parts.add (params::formatFreq (band.freq));

    if (typeUsesGain (band.type))
        parts.add (params::formatGain (band.gainDb));

    if (typeUsesSlope (band.type))
        parts.add (juce::String (band.slopeDb) + " dB/oct");

    parts.add ("Q " + params::formatQ (band.q));

    // Same look as the design system's tooltips: ink box, paper text.
    const auto& p = kotoba::paletteFor (*this);
    const auto text = parts.joinIntoString (juce::String::fromUTF8 ("  \xc2\xb7  "));
    const auto font = kotoba::fontFor (*this, kotoba::type::valueSm);
    const float w = juce::GlyphArrangement::getStringWidth (font, text) + 2.0f * kotoba::space::md, h = 24.0f;
    const auto node = nodePosition (selected);

    float y = node.y - kNodeRadius - 10.0f - h;
    if (y < plot.getY() + 4.0f)
        y = node.y + kNodeRadius + 10.0f;

    const float x = juce::jlimit (plot.getX() + 4.0f, plot.getRight() - w - 4.0f, node.x - w * 0.5f);
    const auto box = juce::Rectangle<float> (x, y, w, h);

    g.setColour (p.ink);
    g.fillRect (box);
    g.setFont (font);
    g.setColour (p.inkText);
    g.drawText (text, box, juce::Justification::centred, false);
}

void ResponseGraph::paint (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    kotoba::display::paintBackground (g, getLocalBounds().toFloat(), p);

    // Spectrum under the grid, so the axis labels stay readable.
    if (spectrumVisible && ! spectrumFill.isEmpty())
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (plot.toNearestInt());
        g.setColour (p.valueFill);
        g.fillPath (spectrumFill);
        g.setColour (p.line.withAlpha (0.6f));
        g.strokePath (spectrumFill, juce::PathStrokeType (1.0f));
    }

    drawGrid (g);

    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (plot.toNearestInt());

        if (! selectedFill.isEmpty())
        {
            g.setColour (p.valueFill);
            g.fillPath (selectedFill);
        }

        for (int b = 0; b < kMaxBands; ++b)
        {
            if (bandPaths[(size_t) b].isEmpty() || b == selected)
                continue;

            g.setColour (eq[(size_t) b].enabled ? p.textMuted.withAlpha (0.7f) : p.lineSubtle);
            g.strokePath (bandPaths[(size_t) b], juce::PathStrokeType (1.0f));
        }

        if (juce::isPositiveAndBelow (selected, kMaxBands) && ! bandPaths[(size_t) selected].isEmpty())
        {
            g.setColour (eq[(size_t) selected].enabled ? p.text.withAlpha (0.6f) : p.lineSubtle);
            g.strokePath (bandPaths[(size_t) selected], juce::PathStrokeType (1.2f));
        }

        kotoba::display::paintCurve (g, totalPath, p);
    }

    if (params::countUsedBands (refs) == 0)
    {
        g.setColour (p.textMuted);
        drawText (g, *this, kotoba::type::body, "Double-click anywhere to add a band",
                  juce::Rectangle<float> (plot.getX(), plot.getY() + plot.getHeight() * 0.25f - 10.0f, plot.getWidth(), 20.0f).toNearestInt(),
                  juce::Justification::centred);
    }

    drawNodes (g);
    drawTooltip (g);
}

//==================================================================================================
void ResponseGraph::setBandValue (juce::RangedAudioParameter& param, float value)
{
    param.setValueNotifyingHost (param.convertTo0to1 (value));
}

void ResponseGraph::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitTestNode (e.position);

    if (h != hovered)
    {
        hovered = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ResponseGraph::mouseExit (const juce::MouseEvent&)
{
    if (hovered >= 0)
    {
        hovered = -1;
        repaint();
    }
}

void ResponseGraph::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    if (onInteraction)
        onInteraction();

    const int hit = hitTestNode (e.position);

    if (hit < 0)
    {
        if (onSelectBand && e.getNumberOfClicks() == 1)
            onSelectBand (-1);
        return;
    }

    if (onSelectBand)
        onSelectBand (hit);

    selected = hit;
    dragBand = hit;
    dragFine = e.mods.isShiftDown();
    dragMouseStart = e.position;
    dragNodeStart = nodePosition (hit);

    const auto& r = refs.bands[(size_t) hit];
    r.freq->beginChangeGesture();

    if (typeUsesGain (eq[(size_t) hit].type))
        r.gain->beginChangeGesture();
}

void ResponseGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragBand < 0)
        return;

    // Shift: fine adjustment. Toggling it mid-drag re-anchors, so the node never jumps.
    const bool fine = e.mods.isShiftDown();

    if (fine != dragFine)
    {
        dragFine = fine;
        dragMouseStart = e.position;
        dragNodeStart = nodePosition (dragBand);
    }

    const float k = fine ? 0.15f : 1.0f;
    const auto target = dragNodeStart + (e.position - dragMouseStart) * k;
    const auto& r = refs.bands[(size_t) dragBand];

    const float x = juce::jlimit (plot.getX(), plot.getRight(), target.x);
    setBandValue (*r.freq, (float) std::clamp (xToFreq (x), kMinFreq, kMaxFreq));

    if (typeUsesGain (eq[(size_t) dragBand].type))
    {
        const double gain = std::clamp (yToDb (target.y), (double) -rangeDb, (double) rangeDb);
        setBandValue (*r.gain, (float) std::clamp (gain, kMinGain, kMaxGain));
    }
}

void ResponseGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragBand < 0)
        return;

    const auto& r = refs.bands[(size_t) dragBand];
    r.freq->endChangeGesture();

    if (typeUsesGain (eq[(size_t) dragBand].type))
        r.gain->endChangeGesture();

    dragBand = -1;
}

void ResponseGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int hit = hitTestNode (e.position);

    if (hit >= 0)
    {
        // Double-click on a node: bypass / un-bypass the band.
        const auto& r = refs.bands[(size_t) hit];
        params::setValue (*r.enabled, r.enabled->get() ? 0.0f : 1.0f);
        return;
    }

    if (! plot.contains (e.position))
        return;

    const double freq = std::clamp (xToFreq (e.position.x), kMinFreq, kMaxFreq);
    const double gain = std::clamp (yToDb (e.position.y), (double) -rangeDb, (double) rangeDb);
    const int band = params::addBand (refs, FilterType::Bell, freq, std::round (gain * 10.0) / 10.0);

    if (band >= 0 && onSelectBand)
        onSelectBand (band);
}

void ResponseGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const int hit = hitTestNode (e.position);

    if (hit < 0)
        return;

    const auto& r = refs.bands[(size_t) hit];
    const float delta = wheel.isReversed ? -wheel.deltaY : wheel.deltaY;
    const float factor = std::pow (2.0f, delta * (e.mods.isShiftDown() ? 0.5f : 2.0f));
    params::setValue (*r.q, juce::jlimit ((float) kMinQ, (float) kMaxQ, r.q->get() * factor));
}
} // namespace katachi::ui
