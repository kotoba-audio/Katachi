#pragma once

#include "dsp/FilterMath.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <kotoba_ui/kotoba_ui.h>

/** Katachi's look comes entirely from the Kotoba Audio design system (module kotoba_ui):
    colours from kotoba::paletteFor(), fonts from kotoba::fontFor() and the type scale, spacing and
    sizes from kotoba::space / kotoba::size. This file only holds what is specific to Katachi. */
namespace katachi::ui
{
/** Reference size of the editor; everything is laid out in these logical pixels. */
constexpr int kBaseWidth = 1200;
constexpr int kBaseHeight = 720;

/** Small stroke icon of a filter shape, drawn in the given box. */
void drawShapeIcon (juce::Graphics& g, FilterType type, juce::Rectangle<float> box, juce::Colour colour, float thickness = 1.3f);

/** Down-pointing chevron, as on the design system's combo boxes. */
void drawChevron (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour);

/** Draws text in one of the design system's styles (case applied), for components that paint labels themselves. */
void drawText (juce::Graphics& g, const juce::Component& c, const kotoba::TextStyle& style, const juce::String& text,
               juce::Rectangle<int> area, juce::Justification justification);

/** Width of a text in one of the design system's styles (case applied). */
int textWidth (const juce::Component& c, const kotoba::TextStyle& style, const juce::String& text);
} // namespace katachi::ui
