#pragma once

#include "Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace katachi::ui
{
/** kotoba::Segmented that drives a choice parameter (Pre / Post / Off, range, phase mode). */
class ChoiceSegmented final : public kotoba::Segmented
{
public:
    using kotoba::Segmented::Segmented;

    void attach (juce::AudioParameterChoice& param);

private:
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Square icon buttons of the band panel (ghost style: no frame, hover fill). */
class IconButton final : public juce::Component
{
public:
    enum class Icon { More, Close };

    explicit IconButton (Icon icon);

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override;

private:
    Icon icon;
};
} // namespace katachi::ui
