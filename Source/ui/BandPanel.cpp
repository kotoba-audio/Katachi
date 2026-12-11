#include "BandPanel.h"

namespace katachi::ui
{
namespace
{
    enum MoreItem { kBypass = 1, kResetBand, kDuplicate, kDelete };
    constexpr int kAddBandId = 100;

    auto shapeIcon (FilterType type)
    {
        return [type] (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
        {
            drawShapeIcon (g, type, box, colour);
        };
    }
} // namespace

BandPanel::BandPanel (KatachiAudioProcessor& p, MenuHost& m)
    : refs (p.getRefs()), menus (m)
{
    for (auto* c : std::initializer_list<juce::Component*> { &power, &bandButton, &shapeButton, &slopeButton,
                                                             &freqKnob, &gainKnob, &qKnob, &more, &close })
        addAndMakeVisible (c);

    bandButton.setComponentID ("bandMenu");
    shapeButton.setComponentID ("shapeMenu");
    slopeButton.setComponentID ("slopeMenu");
    more.setComponentID ("moreMenu");

    power.onClick = [this]
    {
        if (band >= 0)
        {
            const auto& r = refs.bands[(size_t) band];
            params::setValue (*r.enabled, r.enabled->get() ? 0.0f : 1.0f);
        }
    };

    bandButton.onClick = [this] { showBandMenu(); };
    shapeButton.onClick = [this] { showShapeMenu(); };
    slopeButton.onClick = [this] { showSlopeMenu(); };
    more.onClick = [this] { showMoreMenu(); };
    close.onClick = [this] { if (onSelectBand) onSelectBand (-1); };

    freqKnob.formatValue = [] (float v) { return params::formatFreq (v); };
    freqKnob.parseValue = [] (const juce::String& t) { return params::parseFreq (t); };
    gainKnob.formatValue = [] (float v) { return params::formatGain (v); };
    gainKnob.parseValue = [] (const juce::String& t) { return params::parseNumber (t); };
    qKnob.formatValue = [] (float v) { return params::formatQ (v); };
    qKnob.parseValue = [] (const juce::String& t) { return params::parseNumber (t); };
    qKnob.defaultValue = [this] { return band >= 0 ? (float) defaultQFor (refs.bands[(size_t) band].read().type) : 1.0f; };
    freqKnob.defaultValue = [this] { return (float) params::defaultFreqFor (std::max (band, 0)); };

    setVisible (false);
}

void BandPanel::setBand (int newBand)
{
    if (! juce::isPositiveAndBelow (newBand, kMaxBands))
        newBand = -1;

    if (newBand != band)
    {
        band = newBand;

        if (band >= 0)
        {
            const auto& r = refs.bands[(size_t) band];
            freqKnob.attach (r.freq);
            gainKnob.attach (r.gain);
            qKnob.attach (r.q);
        }
        else
        {
            freqKnob.attach (nullptr);
            gainKnob.attach (nullptr);
            qKnob.attach (nullptr);
        }

        shownValid = false;
    }

    setVisible (band >= 0);
    refresh();
}

void BandPanel::refresh()
{
    if (band < 0)
        return;

    const auto p = refs.bands[(size_t) band].read();

    if (shownValid && p == shown)
        return;

    shown = p;
    shownValid = true;
    updateLabels();
}

void BandPanel::updateLabels()
{
    const auto& p = shown;
    const auto typeIndex = (int) p.type;

    power.setOn (p.enabled);
    bandButton.setText ("Band " + juce::String (band + 1));
    shapeButton.setText (params::typeNames()[typeIndex]);
    shapeButton.setIcon (shapeIcon (p.type));
    slopeButton.setText (juce::String (p.slopeDb) + " dB/oct");
    slopeButton.setVisible (typeUsesSlope (p.type));
    gainKnob.setDimmed (! typeUsesGain (p.type));
    repaint();
}

//==================================================================================================
void BandPanel::showBandMenu()
{
    if (menus.isOpenFor (bandButton))
    {
        menus.close();
        return;
    }

    std::vector<MenuItem> items;

    for (int b = 0; b < kMaxBands; ++b)
    {
        const auto p = refs.bands[(size_t) b].read();

        if (! p.used)
            continue;

        MenuItem item;
        item.id = b + 1;
        item.text = juce::String (b + 1) + "   " + params::typeNames()[(int) p.type];
        item.detail = params::formatFreq (p.freq);
        item.icon = shapeIcon (p.type);
        item.ticked = b == band;
        items.push_back (item);
    }

    MenuItem add;
    add.id = kAddBandId;
    add.text = "Add band";
    add.enabled = params::firstFreeBand (refs) >= 0;
    add.separatorBefore = ! items.empty();
    items.push_back (add);

    menus.show (bandButton, std::move (items), [this] (int id)
    {
        if (id == kAddBandId)
        {
            // New bell half an octave above the current band (or at 1 kHz).
            const double f = band >= 0 ? std::min (refs.bands[(size_t) band].read().freq * std::sqrt (2.0), kMaxFreq) : 1000.0;
            const int added = params::addBand (refs, FilterType::Bell, f, 0.0);

            if (added >= 0 && onSelectBand)
                onSelectBand (added);
        }
        else if (onSelectBand)
        {
            onSelectBand (id - 1);
        }
    }, MenuHost::Direction::Up, 220);
}

void BandPanel::showShapeMenu()
{
    if (menus.isOpenFor (shapeButton))
    {
        menus.close();
        return;
    }

    std::vector<MenuItem> items;

    for (int t = 0; t < kNumFilterTypes; ++t)
    {
        MenuItem item;
        item.id = t + 1;
        item.text = params::typeNames()[t];
        item.icon = shapeIcon ((FilterType) t);
        item.ticked = t == (int) shown.type;
        items.push_back (item);
    }

    menus.show (shapeButton, std::move (items), [this] (int id)
    {
        if (band >= 0)
            params::setBandType (refs, band, (FilterType) (id - 1));
    }, MenuHost::Direction::Up, 170);
}

void BandPanel::showSlopeMenu()
{
    if (menus.isOpenFor (slopeButton))
    {
        menus.close();
        return;
    }

    std::vector<MenuItem> items;

    for (int s = 0; s < (int) kSlopes.size(); ++s)
    {
        MenuItem item;
        item.id = s + 1;
        item.text = params::slopeNames()[s];
        item.ticked = kSlopes[(size_t) s] == shown.slopeDb;
        items.push_back (item);
    }

    menus.show (slopeButton, std::move (items), [this] (int id)
    {
        if (band >= 0)
            params::setValue (*refs.bands[(size_t) band].slope, (float) (id - 1));
    }, MenuHost::Direction::Up, 140);
}

void BandPanel::showMoreMenu()
{
    if (menus.isOpenFor (more))
    {
        menus.close();
        return;
    }

    std::vector<MenuItem> items;
    items.push_back ({ kBypass, shown.enabled ? "Bypass" : "Enable" });
    items.push_back ({ kResetBand, "Reset band" });
    MenuItem dup { kDuplicate, "Duplicate band" };
    dup.enabled = params::firstFreeBand (refs) >= 0;
    items.push_back (dup);
    MenuItem del { kDelete, "Delete band" };
    del.separatorBefore = true;
    items.push_back (del);

    menus.show (more, std::move (items), [this] (int id)
    {
        if (band < 0)
            return;

        const auto& r = refs.bands[(size_t) band];

        switch (id)
        {
            case kBypass:    params::setValue (*r.enabled, r.enabled->get() ? 0.0f : 1.0f); break;
            case kResetBand: params::resetBand (refs, band); break;
            case kDuplicate:
            {
                const int copy = params::duplicateBand (refs, band);

                if (copy >= 0 && onSelectBand)
                    onSelectBand (copy);
                break;
            }
            case kDelete:
                params::deleteBand (refs, band);

                if (onSelectBand)
                    onSelectBand (-1);
                break;
            default: break;
        }
    }, MenuHost::Direction::Up, 170, true);
}

//==================================================================================================
void BandPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (palette::panelRaised.withAlpha (0.97f));
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (palette::borderPanel);
    g.drawRoundedRectangle (bounds, 10.0f, 1.0f);

    // Column separators.
    g.setColour (palette::border);
    g.fillRect (juce::Rectangle<float> (190.0f, 16.0f, 1.0f, bounds.getHeight() - 32.0f));
    g.fillRect (juce::Rectangle<float> (bounds.getWidth() - 56.0f, 16.0f, 1.0f, bounds.getHeight() - 32.0f));
}

void BandPanel::resized()
{
    // Left column: power + band menu, shape menu, slope menu (rows of 28 px).
    auto left = juce::Rectangle<int> (14, 12, 162, kHeight - 24);
    auto row1 = left.removeFromTop (28);
    power.setBounds (row1.removeFromLeft (28));
    row1.removeFromLeft (8);
    bandButton.setBounds (row1);
    left.removeFromTop (6);
    shapeButton.setBounds (left.removeFromTop (28));
    left.removeFromTop (6);
    slopeButton.setBounds (left.removeFromTop (28));

    // Centre: FREQ, GAIN (bigger), Q. Same height: shared centre line and label baseline.
    const int centreLeft = 204, centreRight = getWidth() - 70;
    const int slot = (centreRight - centreLeft) / 3;
    const int knobHeight = 64 + Knob::kLabelsHeight + 2;

    freqKnob.setBounds (centreLeft, 10, slot, knobHeight);
    gainKnob.setBounds (centreLeft + slot, 10, slot, knobHeight);
    qKnob.setBounds (centreLeft + 2 * slot, 10, slot, knobHeight);

    // Right: more + close.
    more.setBounds (getWidth() - 46, 12, 32, 28);
    close.setBounds (getWidth() - 46, kHeight - 40, 32, 28);
}
} // namespace katachi::ui
