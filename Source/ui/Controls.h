#pragma once

#include "LookAndFeel.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace katachi::ui
{
/** Row of mutually exclusive segments (A | B, Pre / Post / Off...). Optionally drives a choice parameter. */
class SegmentedControl final : public juce::Component
{
public:
    explicit SegmentedControl (juce::StringArray options, float fontHeight = 11.0f);

    void attach (juce::AudioParameterChoice& param);

    void setSelected (int index, juce::NotificationType notification = juce::dontSendNotification);
    int getSelected() const noexcept { return selected; }

    std::function<void (int)> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int indexAt (juce::Point<float> p) const;

    juce::StringArray options;
    float fontHeight;
    int selected = 0, hovered = -1;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Flat text button with a thin border. */
class FlatButton final : public juce::Component
{
public:
    explicit FlatButton (juce::String text = {});

    void setText (const juce::String& newText);
    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::String text;
    bool pressed = false;
};

/** Round / square icon buttons of the band panel. */
class IconButton final : public juce::Component
{
public:
    enum class Icon { Power, More, Close };

    explicit IconButton (Icon icon);

    void setOn (bool shouldBeOn);
    bool isOn() const noexcept { return on; }

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override;

private:
    Icon icon;
    bool on = false;
};
} // namespace katachi::ui
