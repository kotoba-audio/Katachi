#pragma once

#include "LookAndFeel.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace katachi::ui
{
/** Rotary knob drawn as a 270 degree arc: #262626 track, white value arc (from the centre when
    bipolar). Name under the knob, then the value in monospace.

    Vertical drag (Shift: fine), mouse wheel, double-click: default value, Alt+click: type a value. */
class Knob final : public juce::Component, private juce::TextEditor::Listener
{
public:
    enum class Layout
    {
        Stacked, // knob, name, value (band panel)
        Inline   // knob, value on its right, no name (output)
    };

    /** Height taken by the name and the value under a Stacked knob. */
    static constexpr int kLabelsHeight = 34;

    Knob (juce::String name, float diameter, bool bipolar, Layout layout = Layout::Stacked);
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

    void showTextEntry();
    void hideTextEntry (bool apply);
    juce::Rectangle<float> knobArea() const;
    juce::Rectangle<int> valueArea() const;
    juce::String valueText() const;
    void setNormalised (float normalised, bool asGesture);

    juce::String name;
    float diameter;
    bool bipolar;
    Layout layout;
    bool dimmed = false;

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
