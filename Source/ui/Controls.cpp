#include "Controls.h"

namespace katachi::ui
{
SegmentedControl::SegmentedControl (juce::StringArray opts, float height)
    : options (std::move (opts)), fontHeight (height)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SegmentedControl::attach (juce::AudioParameterChoice& param)
{
    attachment = std::make_unique<juce::ParameterAttachment> (param, [this] (float v)
    {
        selected = juce::roundToInt (v);
        repaint();
    });

    onChange = [this] (int index) { attachment->setValueAsCompleteGesture ((float) index); };
    attachment->sendInitialUpdate();
}

void SegmentedControl::setSelected (int index, juce::NotificationType notification)
{
    index = juce::jlimit (0, options.size() - 1, index);

    if (index == selected)
        return;

    selected = index;
    repaint();

    if (notification != juce::dontSendNotification && onChange)
        onChange (selected);
}

int SegmentedControl::indexAt (juce::Point<float> p) const
{
    if (options.isEmpty())
        return -1;

    const float w = (float) getWidth() / (float) options.size();
    return juce::jlimit (0, options.size() - 1, (int) (p.x / w));
}

void SegmentedControl::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const float corner = 5.0f;
    const float w = bounds.getWidth() / (float) options.size();

    g.setColour (palette::panel);
    g.fillRoundedRectangle (bounds, corner);

    for (int i = 0; i < options.size(); ++i)
    {
        auto seg = juce::Rectangle<float> (bounds.getX() + w * (float) i, bounds.getY(), w, bounds.getHeight());

        if (i == selected)
        {
            g.setColour (palette::accent);
            g.fillRoundedRectangle (seg.reduced (2.0f), corner - 2.0f);
        }
        else if (i > 0 && i != selected + 1)
        {
            g.setColour (palette::border);
            g.drawVerticalLine ((int) seg.getX(), seg.getY() + 6.0f, seg.getBottom() - 6.0f);
        }

        g.setFont (uiFont (fontHeight, i == selected ? Weight::SemiBold : Weight::Medium));
        g.setColour (i == selected ? palette::background : (i == hovered ? palette::text : palette::textSecondary));
        g.drawText (options[i], seg, juce::Justification::centred, false);
    }

    g.setColour (palette::border);
    g.drawRoundedRectangle (bounds, corner, 1.0f);
}

void SegmentedControl::mouseDown (const juce::MouseEvent& e)
{
    setSelected (indexAt (e.position), juce::sendNotificationSync);
}

void SegmentedControl::mouseMove (const juce::MouseEvent& e)
{
    const int h = indexAt (e.position);

    if (h != hovered)
    {
        hovered = h;
        repaint();
    }
}

void SegmentedControl::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

//==================================================================================================
FlatButton::FlatButton (juce::String t) : text (std::move (t))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void FlatButton::setText (const juce::String& newText)
{
    if (newText != text)
    {
        text = newText;
        repaint();
    }
}

void FlatButton::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const bool over = isMouseOver() && isEnabled();

    g.setColour (pressed ? palette::panelRaised : palette::panel);
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (over ? palette::textSecondary : palette::border);
    g.drawRoundedRectangle (bounds, 5.0f, 1.0f);

    g.setFont (uiFont (11.0f, Weight::Medium));
    g.setColour (! isEnabled() ? palette::textSecondary.withAlpha (0.5f) : (over ? palette::text : palette::textSecondary));
    g.drawText (text, bounds, juce::Justification::centred, false);
}

void FlatButton::mouseDown (const juce::MouseEvent&)
{
    pressed = true;
    repaint();
}

void FlatButton::mouseUp (const juce::MouseEvent& e)
{
    pressed = false;
    repaint();

    if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick)
        onClick();
}

//==================================================================================================
IconButton::IconButton (Icon i) : icon (i)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void IconButton::setOn (bool shouldBeOn)
{
    if (on != shouldBeOn)
    {
        on = shouldBeOn;
        repaint();
    }
}

void IconButton::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const bool over = isMouseOver();
    const auto c = bounds.getCentre();

    if (icon == Icon::Power)
    {
        // White disc when the band is on, outlined when it is off.
        g.setColour (on ? palette::accent : palette::panel);
        g.fillEllipse (bounds);
        g.setColour (on ? palette::accent : (over ? palette::textSecondary : palette::border));
        g.drawEllipse (bounds, 1.0f);

        const auto ink = on ? palette::background : (over ? palette::text : palette::textSecondary);
        const float r = bounds.getWidth() * 0.22f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y + 0.5f, r, r, 0.0f, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.setColour (ink);
        g.strokePath (arc, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (c.x, c.y - r - 1.5f, c.x, c.y - 0.5f, 1.5f);
        return;
    }

    if (over)
    {
        g.setColour (palette::panelRaised.brighter (0.06f));
        g.fillRoundedRectangle (bounds, 6.0f);
    }

    g.setColour (over ? palette::text : palette::textSecondary);

    if (icon == Icon::More)
    {
        for (int i = -1; i <= 1; ++i)
            g.fillEllipse (c.x + (float) i * 5.0f - 1.5f, c.y - 1.5f, 3.0f, 3.0f);
    }
    else
    {
        const float r = 4.5f;
        g.drawLine (c.x - r, c.y - r, c.x + r, c.y + r, 1.4f);
        g.drawLine (c.x - r, c.y + r, c.x + r, c.y - r, 1.4f);
    }
}

void IconButton::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()) && onClick)
        onClick();
}
} // namespace katachi::ui
