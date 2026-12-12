#include "Theme.h"

namespace katachi::ui
{
void drawChevron (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
{
    const auto c = box.getCentre();
    juce::Path chevron;
    chevron.startNewSubPath (c.x - 4.0f, c.y - 2.0f);
    chevron.lineTo (c.x, c.y + 2.0f);
    chevron.lineTo (c.x + 4.0f, c.y - 2.0f);

    g.setColour (colour);
    g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
}

void drawText (juce::Graphics& g, const juce::Component& c, const kotoba::TextStyle& style, const juce::String& text,
               juce::Rectangle<int> area, juce::Justification justification)
{
    g.setFont (kotoba::fontFor (c, style));
    g.drawText (kotoba::applyCase (text, style), area, justification, false);
}

int textWidth (const juce::Component& c, const kotoba::TextStyle& style, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt (kotoba::fontFor (c, style), kotoba::applyCase (text, style));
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
} // namespace katachi::ui
