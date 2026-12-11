#include "LookAndFeel.h"

#include "KatachiData.h"

namespace katachi::ui
{
namespace
{
    /** The embedded typefaces, shared by every editor instance. */
    struct FontSet
    {
        FontSet()
        {
            auto load = [] (const char* data, int size)
            {
                return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            };

            interRegular = load (KatachiData::InterRegular_ttf, KatachiData::InterRegular_ttfSize);
            interMedium = load (KatachiData::InterMedium_ttf, KatachiData::InterMedium_ttfSize);
            interSemiBold = load (KatachiData::InterSemiBold_ttf, KatachiData::InterSemiBold_ttfSize);
            interBold = load (KatachiData::InterBold_ttf, KatachiData::InterBold_ttfSize);
            monoRegular = load (KatachiData::JetBrainsMonoRegular_ttf, KatachiData::JetBrainsMonoRegular_ttfSize);
            monoMedium = load (KatachiData::JetBrainsMonoMedium_ttf, KatachiData::JetBrainsMonoMedium_ttfSize);
        }

        juce::Typeface::Ptr interRegular, interMedium, interSemiBold, interBold, monoRegular, monoMedium;
    };

} // namespace

/** Keeps the typefaces alive while any look-and-feel exists; a Font keeps its own reference. */
struct KatachiLookAndFeel::FontHolder
{
    juce::SharedResourcePointer<FontSet> set;
};

namespace
{
    juce::SharedResourcePointer<FontSet> fonts() { return {}; }
} // namespace

juce::Font uiFont (float height, Weight weight, float tracking)
{
    const auto holder = fonts();
    const FontSet& f = *holder;
    juce::Typeface::Ptr face = f.interRegular;

    switch (weight)
    {
        case Weight::Regular:  face = f.interRegular; break;
        case Weight::Medium:   face = f.interMedium; break;
        case Weight::SemiBold: face = f.interSemiBold; break;
        case Weight::Bold:     face = f.interBold; break;
    }

    return juce::Font (juce::FontOptions (face).withHeight (height).withKerningFactor (tracking));
}

juce::Font monoFont (float height, bool medium)
{
    const auto holder = fonts();
    const FontSet& f = *holder;
    return juce::Font (juce::FontOptions (medium ? f.monoMedium : f.monoRegular).withHeight (height));
}

void drawCaret (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour, bool pointingUp)
{
    const auto c = box.getCentre();
    const float w = std::min (box.getWidth(), 7.0f) * 0.5f, h = w * 0.55f;
    juce::Path p;

    if (pointingUp)
        p.addTriangle (c.x - w, c.y + h, c.x + w, c.y + h, c.x, c.y - h);
    else
        p.addTriangle (c.x - w, c.y - h, c.x + w, c.y - h, c.x, c.y + h);

    g.setColour (colour);
    g.fillPath (p);
}

void drawShapeIcon (juce::Graphics& g, FilterType type, juce::Rectangle<float> box, juce::Colour colour, float thickness)
{
    // Drawn from the real filter maths on a tiny log axis: the icons are the shapes themselves.
    BandParams p;
    p.used = true;
    p.type = type;
    p.freq = 632.0; // centre of 20 Hz - 20 kHz on a log axis
    p.q = type == FilterType::Notch ? 1.6 : (typeUsesGain (type) ? 0.9 : 0.71);
    p.slopeDb = 24;
    p.gainDb = type == FilterType::Bell ? 18.0 : (type == FilterType::LowShelf ? 15.0 : (type == FilterType::HighShelf ? 15.0 : 0.0));

    const float top = box.getY() + 1.0f, bottom = box.getBottom() - 1.0f;
    const float baseline = typeUsesGain (type) ? bottom - 0.25f * (bottom - top) : top + 0.3f * (bottom - top);
    juce::Path path;
    constexpr int steps = 40;

    for (int i = 0; i <= steps; ++i)
    {
        const double t = (double) i / steps;
        const double f = 20.0 * std::pow (1000.0, t);
        const double db = std::clamp (toDb (analogMagnitude (p, f)), -24.0, 24.0);
        const float x = box.getX() + (float) t * box.getWidth();
        const float y = typeUsesGain (type) ? juce::jmap ((float) db, 0.0f, 18.0f, baseline, top)
                                            : juce::jmap ((float) db, 0.0f, -24.0f, baseline, bottom);

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    g.setColour (colour);
    g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==================================================================================================
KatachiLookAndFeel::KatachiLookAndFeel() : fontHolder (std::make_unique<FontHolder>())
{
    setColour (juce::ResizableWindow::backgroundColourId, palette::background);
    setColour (juce::TextEditor::backgroundColourId, palette::panelRaised);
    setColour (juce::TextEditor::textColourId, palette::text);
    setColour (juce::TextEditor::highlightColourId, palette::text.withAlpha (0.25f));
    setColour (juce::TextEditor::highlightedTextColourId, palette::text);
    setColour (juce::TextEditor::outlineColourId, palette::borderPanel);
    setColour (juce::TextEditor::focusedOutlineColourId, palette::text);
    setColour (juce::CaretComponent::caretColourId, palette::text);
    setColour (juce::TooltipWindow::backgroundColourId, palette::panelRaised);
    setColour (juce::TooltipWindow::textColourId, palette::text);
    setColour (juce::TooltipWindow::outlineColourId, palette::borderPanel);
}

juce::Typeface::Ptr KatachiLookAndFeel::getTypefaceForFont (const juce::Font& font)
{
    if (font.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return fontHolder->set->interRegular;

    return LookAndFeel_V4::getTypefaceForFont (font);
}

KatachiLookAndFeel::~KatachiLookAndFeel() = default;

void KatachiLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor&)
{
    g.setColour (palette::panelRaised);
    g.fillRoundedRectangle (juce::Rectangle<float> ((float) width, (float) height), 4.0f);
}

void KatachiLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor&)
{
    g.setColour (palette::text);
    g.drawRoundedRectangle (juce::Rectangle<float> ((float) width, (float) height).reduced (0.5f), 4.0f, 1.0f);
}

void KatachiLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging)
{
    g.setColour (isMouseOver || isMouseDragging ? palette::textSecondary : palette::border);
    const float s = (float) std::min (w, h);

    for (float i = 0.35f; i < 1.0f; i += 0.3f)
        g.drawLine ((float) w - s * i, (float) h - 1.5f, (float) w - 1.5f, (float) h - s * i, 1.0f);
}
} // namespace katachi::ui
