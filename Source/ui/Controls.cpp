#include "Controls.h"

namespace katachi::ui
{
void ChoiceSegmented::attach (juce::AudioParameterChoice& param)
{
    attachment = std::make_unique<juce::ParameterAttachment> (param, [this] (float v)
    {
        setSelectedIndex (juce::roundToInt (v), juce::dontSendNotification);
    });

    onChange = [this] (int index) { attachment->setValueAsCompleteGesture ((float) index); };
    attachment->sendInitialUpdate();
}

//==================================================================================================
IconButton::IconButton (Icon i) : icon (i)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void IconButton::paint (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    const auto bounds = getLocalBounds().toFloat();
    const bool over = isMouseOver();
    const auto c = bounds.getCentre();

    if (over)
    {
        g.setColour (p.bgHover);
        g.fillRect (bounds);
    }

    g.setColour (over ? p.text : p.textMuted);

    if (icon == Icon::More)
    {
        for (int i = -1; i <= 1; ++i)
            g.fillRect (c.x + (float) i * 5.0f - 1.5f, c.y - 1.5f, 3.0f, 3.0f);
    }
    else
    {
        const float r = 4.5f;
        g.drawLine (c.x - r, c.y - r, c.x + r, c.y + r, 1.5f);
        g.drawLine (c.x - r, c.y + r, c.x + r, c.y - r, 1.5f);
    }
}

void IconButton::mouseUp (const juce::MouseEvent& e)
{
    if (getLocalBounds().contains (e.getPosition()) && onClick)
        onClick();
}
} // namespace katachi::ui
