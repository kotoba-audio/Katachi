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
    slopeButton.setMonospaced (true);

    // The switch shows the band's state; a click toggles the parameter, which then updates the switch.
    power.setClickingTogglesState (false);
    power.setWantsKeyboardFocus (false);
    power.setTitle ("Band on");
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

    power.setToggleState (p.enabled, juce::dontSendNotification);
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
        item.monospaced = true;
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
    const auto& p = kotoba::paletteFor (*this);
    g.fillAll (p.bg);

    g.setColour (p.line);
    g.fillRect (leftDivider, 1, 1, getHeight() - 2);
    g.fillRect (rightDivider, 1, 1, getHeight() - 2);

    g.setColour (p.frame);
    g.drawRect (getLocalBounds(), kotoba::size::border);
}

void BandPanel::resized()
{
    using namespace kotoba;
    constexpr int pad = space::md;
    constexpr int rowHeight = size::controlHeightCompact;
    auto area = getLocalBounds().reduced (1);

    // Left column: on/off switch + band menu, shape menu, slope menu.
    auto left = area.removeFromLeft (196).reduced (pad, 0);
    left = left.withSizeKeepingCentre (left.getWidth(), 3 * rowHeight + 2 * space::sm);
    auto row1 = left.removeFromTop (rowHeight);
    power.setBounds (row1.removeFromLeft (40));
    row1.removeFromLeft (space::sm);
    bandButton.setBounds (row1);
    left.removeFromTop (space::sm);
    shapeButton.setBounds (left.removeFromTop (rowHeight));
    left.removeFromTop (space::sm);
    slopeButton.setBounds (left.removeFromTop (rowHeight));
    leftDivider = area.getX();

    // Right column: more (top row) and close (bottom row), aligned with the menus.
    auto right = area.removeFromRight (56);
    rightDivider = right.getX();
    auto icons = right.withSizeKeepingCentre (32, 3 * rowHeight + 2 * space::sm);
    more.setBounds (icons.removeFromTop (rowHeight));
    close.setBounds (icons.removeFromBottom (rowHeight));

    // Centre: FREQ, GAIN, Q, on a shared label baseline.
    auto centre = area.withTrimmedLeft (1).reduced (space::sm, 0);
    const int knobHeight = gainKnob.getIdealHeight();
    centre = centre.withSizeKeepingCentre (centre.getWidth(), knobHeight);
    const int slot = centre.getWidth() / 3;

    freqKnob.setBounds (centre.removeFromLeft (slot));
    gainKnob.setBounds (centre.removeFromLeft (slot));
    qKnob.setBounds (centre);
}
} // namespace katachi::ui
