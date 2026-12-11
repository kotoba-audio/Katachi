#include "Knob.h"

namespace katachi::ui
{
namespace
{
    constexpr float kStartAngle = -0.75f * juce::MathConstants<float>::pi; // 270 degree sweep
    constexpr float kEndAngle = 0.75f * juce::MathConstants<float>::pi;
    constexpr float kDragPixels = 220.0f;   // full range
    constexpr float kFineFactor = 0.12f;
} // namespace

Knob::Knob (juce::String n, float d, bool bp, Layout l) : name (std::move (n)), diameter (d), bipolar (bp), layout (l)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setRepaintsOnMouseActivity (true);
}

Knob::~Knob()
{
    hideTextEntry (false);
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
            repaint();
        });
        attachment->sendInitialUpdate();
    }

    repaint();
}

void Knob::setDimmed (bool shouldBeDimmed)
{
    if (dimmed != shouldBeDimmed)
    {
        dimmed = shouldBeDimmed;
        setInterceptsMouseClicks (! dimmed, false);
        repaint();
    }
}

juce::Rectangle<float> Knob::knobArea() const
{
    if (layout == Layout::Inline)
        return { 0.0f, ((float) getHeight() - diameter) * 0.5f, diameter, diameter };

    // Name and value sit on the bottom edge; the knob is centred in the space above them, so
    // knobs of different sizes with the same height share both their centre and their labels.
    const float above = (float) getHeight() - (float) kLabelsHeight;
    return { ((float) getWidth() - diameter) * 0.5f, std::max (0.0f, (above - diameter) * 0.5f), diameter, diameter };
}

juce::Rectangle<int> Knob::valueArea() const
{
    if (layout == Layout::Inline)
        return getLocalBounds().withTrimmedLeft ((int) diameter + 8);

    return { 0, getHeight() - 16, getWidth(), 16 };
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
    const auto area = knobArea().reduced (2.0f);
    const auto centre = area.getCentre();
    const float radius = area.getWidth() * 0.5f;
    const float stroke = diameter >= 60.0f ? 3.0f : (diameter >= 40.0f ? 2.5f : 2.0f);
    const float arcRadius = radius - stroke * 0.5f;
    const float alpha = dimmed ? 0.35f : 1.0f;

    const float norm = parameter != nullptr ? parameter->convertTo0to1 (value) : 0.0f;
    const float angle = kStartAngle + norm * (kEndAngle - kStartAngle);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, kStartAngle, kEndAngle, true);
    g.setColour (palette::track.withMultipliedAlpha (alpha));
    g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (parameter != nullptr)
    {
        const float from = bipolar ? 0.0f : kStartAngle;

        if (std::abs (angle - from) > 0.001f)
        {
            juce::Path arc;
            arc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, std::min (from, angle), std::max (from, angle), true);
            g.setColour (palette::accent.withMultipliedAlpha (alpha));
            g.strokePath (arc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Pointer.
        const float inner = radius * 0.28f, outer = radius - stroke * 2.2f;
        const auto dir = juce::Point<float> (std::sin (angle), -std::cos (angle));
        g.setColour (palette::text.withMultipliedAlpha (alpha));
        g.drawLine ({ centre + dir * inner, centre + dir * outer }, 1.6f);
    }

    if (isMouseOverOrDragging() && ! dimmed)
    {
        g.setColour (palette::text.withAlpha (0.06f));
        g.fillEllipse (area.reduced (stroke * 2.0f));
    }

    if (layout == Layout::Stacked)
    {
        g.setFont (uiFont (9.5f, Weight::SemiBold, 0.12f));
        g.setColour (palette::textSecondary.withMultipliedAlpha (alpha));
        g.drawText (name, juce::Rectangle<float> (0.0f, (float) getHeight() - 32.0f, (float) getWidth(), 14.0f),
                    juce::Justification::centred, false);
    }

    if (entry == nullptr)
    {
        g.setFont (monoFont (11.0f));
        g.setColour (palette::text.withMultipliedAlpha (dimmed ? 0.35f : 0.95f));
        g.drawText (valueText(), valueArea(),
                    layout == Layout::Inline ? juce::Justification::centredLeft : juce::Justification::centred, false);
    }
}

void Knob::resized()
{
    if (entry != nullptr)
        entry->setBounds (valueArea().withSizeKeepingCentre (std::min (getWidth(), 76), 18));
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
    entry->setFont (monoFont (11.0f));
    entry->setJustification (juce::Justification::centred);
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
    repaint();
}

void Knob::textEditorReturnKeyPressed (juce::TextEditor&) { hideTextEntry (true); }
void Knob::textEditorEscapeKeyPressed (juce::TextEditor&) { hideTextEntry (false); }
void Knob::textEditorFocusLost (juce::TextEditor&) { hideTextEntry (true); }
} // namespace katachi::ui
