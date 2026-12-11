#pragma once

#include "dsp/FilterMath.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace katachi::ui
{
/** Monochrome, flat palette. White is the only accent. */
namespace palette
{
    inline const juce::Colour background    { 0xff000000 };
    inline const juce::Colour text          { 0xfff2f2f2 };
    inline const juce::Colour textSecondary { 0xff8c8c8c };
    inline const juce::Colour border        { 0xff2a2a2a };
    inline const juce::Colour borderPanel   { 0xff2e2e2e };
    inline const juce::Colour gridMinor     { 0xff131313 };
    inline const juce::Colour gridDecade    { 0xff262626 };
    inline const juce::Colour gridZero      { 0xff333333 };
    inline const juce::Colour panel         { 0xff080808 };
    inline const juce::Colour panelRaised   { 0xff0f0f0f };
    inline const juce::Colour track         { 0xff262626 };
    inline const juce::Colour accent        { 0xffffffff };
} // namespace palette

/** Reference size of the editor; everything is laid out in these logical pixels. */
constexpr int kBaseWidth = 1200;
constexpr int kBaseHeight = 720;
constexpr int kTopBarHeight = 48;
constexpr int kGraphHeight = 630;
constexpr int kBottomBarHeight = 40;

enum class Weight { Regular, Medium, SemiBold, Bold };

/** Inter, embedded. tracking is in em (0.18 = 0.18em). */
juce::Font uiFont (float height, Weight weight = Weight::Regular, float tracking = 0.0f);

/** JetBrains Mono, embedded (values). */
juce::Font monoFont (float height, bool medium = false);

/** Small stroke icon of a filter shape, drawn in the given box. */
void drawShapeIcon (juce::Graphics& g, FilterType type, juce::Rectangle<float> box, juce::Colour colour, float thickness = 1.3f);

/** Tiny down / up caret. */
void drawCaret (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour, bool pointingUp = false);

class KatachiLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    KatachiLookAndFeel();
    ~KatachiLookAndFeel() override;

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;

private:
    struct FontHolder;
    std::unique_ptr<FontHolder> fontHolder;
};
} // namespace katachi::ui
