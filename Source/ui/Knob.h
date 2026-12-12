#pragma once

#include "Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace katachi::ui
{
/** A parameter knob drawn by the design system, with Katachi's own gestures.

    Stacked (band panel): a kotoba::Knob (dial, name, value). Inline (output): a dial drawn by
    kotoba::LookAndFeel with the value on its right. The design-system parts only display; this
    component handles the mouse:
    vertical drag (Shift: fine), mouse wheel, double-click: default value, Alt+click: type a value. */
class Knob final : public juce::Component, private juce::TextEditor::Listener
{
public:
    /** Stacked knob: dial, name, value. */
    Knob (juce::String name, kotoba::Knob::Size size, bool bipolar);

    /** Inline knob: a dial of the given diameter, the value on its right, no name. */
    Knob (juce::String name, int dialDiameter, bool bipolar);

    ~Knob() override;

    /** Binds the knob to a parameter (or unbinds it with nullptr). */
    void attach (juce::RangedAudioParameter* param);

    /** Text for the value (defaults to the parameter's own text). */
    std::function<juce::String (float)> formatValue;
    /** Parses typed text (defaults to the parameter's own parser). */
    std::function<std::optional<double> (const juce::String&)> parseValue;
    /** Value restored by a double-click (defaults to the parameter's default). */
    std::function<float()> defaultValue;

    void setDimmed (bool shouldBeDimmed);

    /** Height a stacked knob needs (dial, name, value). */
    int getIdealHeight() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void textEditorReturnKeyPressed (juce::TextEditor&) override;
    void textEditorEscapeKeyPressed (juce::TextEditor&) override;
    void textEditorFocusLost (juce::TextEditor&) override;

    void setUpDisplaySlider (juce::Slider& slider);
    void showTextEntry();
    void hideTextEntry (bool apply);
    void updateDisplay();
    juce::Rectangle<int> valueArea() const;
    juce::String valueText() const;
    void setNormalised (float normalised, bool asGesture);

    const bool stacked;
    const int dialDiameter;
    bool dimmed = false;

    kotoba::Knob face;  // stacked
    juce::Slider dial;  // inline

    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    float value = 0.0f; // denormalised

    float dragStartNormalised = 0.0f;
    float dragStartY = 0.0f;
    bool dragging = false;
    bool fineMode = false;

    std::unique_ptr<juce::TextEditor> entry;
};
} // namespace katachi::ui
