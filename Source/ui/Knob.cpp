#include "Knob.h"

namespace katachi::ui
{
namespace
{
    constexpr float kDragPixels = 220.0f;   // full range
    constexpr float kFineFactor = 0.12f;
} // namespace

Knob::Knob (juce::String n, kotoba::Knob::Size knobSize, bool bipolar)
    : stacked (true), dialDiameter (0), face (n, knobSize)
{
    setName (n);
    setUpDisplaySlider (face.slider);
    face.setBipolar (bipolar);
    face.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (face);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

Knob::Knob (juce::String n, int diameter, bool bipolar)
    : stacked (false), dialDiameter (diameter), face (n)
{
    setName (n);
    setUpDisplaySlider (dial);
    dial.setTitle (n);
    dial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    dial.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    dial.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    kotoba::setBipolar (dial, bipolar);
    dial.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (dial);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

Knob::~Knob()
{
    hideTextEntry (false);
}

void Knob::setUpDisplaySlider (juce::Slider& slider)
{
    // Display only: the slider shows the normalised value, this component handles the gestures.
    slider.setRange (0.0, 1.0, 0.0);
    slider.setWantsKeyboardFocus (false);
    slider.setScrollWheelEnabled (false);
    slider.textFromValueFunction = [this] (double) { return valueText(); };
}

void Knob::attach (juce::RangedAudioParameter* param)
{
    hideTextEntry (false);
    attachment.reset();
    parameter = param;

    if (parameter != nullptr)
    {
        attachment = std::make_unique<juce::ParameterAttachment> (*parameter, [this] (float v)
        {
            value = v;
            updateDisplay();
        });
        attachment->sendInitialUpdate();
    }

    updateDisplay();
}

void Knob::updateDisplay()
{
    const double norm = parameter != nullptr ? (double) parameter->convertTo0to1 (value) : 0.0;
    auto& slider = stacked ? face.slider : dial;
    slider.setValue (norm, juce::dontSendNotification);

    // kotoba::Knob draws the value text itself, and only repaints it on notifications.
    face.repaint();
    repaint();
}

void Knob::setDimmed (bool shouldBeDimmed)
{
    if (dimmed != shouldBeDimmed)
    {
        dimmed = shouldBeDimmed;
        setInterceptsMouseClicks (! dimmed, true);
        face.setEnabled (! dimmed); // the design system draws disabled knobs muted
        dial.setEnabled (! dimmed);
        repaint();
    }
}

int Knob::getIdealHeight() const
{
    return stacked ? face.getIdealHeight() : dialDiameter;
}

juce::Rectangle<int> Knob::valueArea() const
{
    if (! stacked)
        return getLocalBounds().withTrimmedLeft (dialDiameter + kotoba::space::sm);

    // kotoba::Knob: the value is its last line, 15 px high.
    return { 0, face.getBottom() - 15, getWidth(), 15 };
}

juce::String Knob::valueText() const
{
    if (parameter == nullptr)
        return "-";

    if (formatValue)
        return formatValue (value);

    return parameter->getText (parameter->convertTo0to1 (value), 32);
}

void Knob::paint (juce::Graphics& g)
{
    if (stacked || entry != nullptr)
        return;

    const auto& p = kotoba::paletteFor (*this);
    g.setColour (dimmed ? p.textMuted : p.text);
    g.setFont (kotoba::fontFor (*this, kotoba::type::value));
    g.drawText (valueText(), valueArea(), juce::Justification::centredLeft, false);
}

void Knob::resized()
{
    if (stacked)
    {
        // Name and value sit on the bottom edge, so knobs of different sizes share their label baseline.
        const int h = std::min (getHeight(), face.getIdealHeight());
        face.setBounds (getLocalBounds().removeFromBottom (h));
    }
    else
    {
        dial.setBounds (getLocalBounds().removeFromLeft (dialDiameter).withSizeKeepingCentre (dialDiameter, dialDiameter));
    }

    if (entry != nullptr)
        entry->setBounds (valueArea().withSizeKeepingCentre (std::min (valueArea().getWidth(), 84), 20));
}

void Knob::setNormalised (float normalised, bool asGesture)
{
    if (parameter == nullptr || attachment == nullptr)
        return;

    const float v = parameter->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, normalised));

    if (asGesture)
        attachment->setValueAsPartOfGesture (v);
    else
        attachment->setValueAsCompleteGesture (v);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (parameter == nullptr)
        return;

    if (e.mods.isAltDown())
    {
        showTextEntry();
        return;
    }

    dragging = true;
    fineMode = e.mods.isShiftDown();
    dragStartY = e.position.y;
    dragStartNormalised = parameter->convertTo0to1 (value);
    attachment->beginGesture();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    // Fine mode can be toggled mid-drag: re-anchor so the value never jumps.
    const bool fine = e.mods.isShiftDown();

    if (fine != fineMode)
    {
        dragStartY = e.position.y;
        dragStartNormalised = parameter->convertTo0to1 (value);
        fineMode = fine;
    }

    const float delta = (dragStartY - e.position.y) / kDragPixels * (fine ? kFineFactor : 1.0f);
    setNormalised (dragStartNormalised + delta, true);
}

void Knob::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
    {
        dragging = false;
        attachment->endGesture();
    }
}

void Knob::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (parameter == nullptr || e.mods.isAltDown())
        return;

    const float def = defaultValue ? defaultValue() : parameter->convertFrom0to1 (parameter->getDefaultValue());
    attachment->setValueAsCompleteGesture (def);
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (parameter == nullptr || dragging)
        return;

    const float step = (wheel.isReversed ? -wheel.deltaY : wheel.deltaY) * (e.mods.isShiftDown() ? 0.01f : 0.05f);
    setNormalised (parameter->convertTo0to1 (value) + step, false);
}

//==================================================================================================
void Knob::showTextEntry()
{
    if (entry != nullptr)
        return;

    entry = std::make_unique<juce::TextEditor>();
    entry->setFont (kotoba::fontFor (*this, kotoba::type::valueSm));
    entry->setJustification (stacked ? juce::Justification::centred : juce::Justification::centredLeft);
    entry->setIndents (2, 1);
    entry->setText (valueText(), false);
    entry->selectAll();
    entry->addListener (this);
    addAndMakeVisible (*entry);
    resized();
    entry->grabKeyboardFocus();
    repaint();
}

void Knob::hideTextEntry (bool apply)
{
    if (entry == nullptr)
        return;

    auto old = std::move (entry);
    old->removeListener (this);

    if (apply && parameter != nullptr)
    {
        const auto text = old->getText();
        std::optional<double> parsed;

        if (parseValue)
            parsed = parseValue (text);
        else if (text.trim().isNotEmpty())
            parsed = (double) parameter->convertFrom0to1 (parameter->getValueForText (text));

        if (parsed.has_value())
        {
            const auto range = parameter->getNormalisableRange();
            attachment->setValueAsCompleteGesture (juce::jlimit (range.start, range.end, (float) *parsed));
        }
    }

    // Safe even from the editor's own listener callbacks: JUCE checks for deletion after calling them.
    removeChildComponent (old.get());
    old.reset();
    updateDisplay();
}

void Knob::textEditorReturnKeyPressed (juce::TextEditor&) { hideTextEntry (true); }
void Knob::textEditorEscapeKeyPressed (juce::TextEditor&) { hideTextEntry (false); }
void Knob::textEditorFocusLost (juce::TextEditor&) { hideTextEntry (true); }
} // namespace katachi::ui
