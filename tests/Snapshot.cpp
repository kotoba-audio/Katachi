// Renders the editor to a PNG (README screenshots, visual checks), without opening a window.
//   KatachiSnapshot <out.png> [preset index] [selected band, 1-8 or 0] [scale] [phase mode 0-2]
//                   [menu to open: bandMenu, shapeMenu, slopeMenu, moreMenu, presetMenu] [range index 0-3]

#include "PluginEditor.h"
#include "state/Presets.h"
#include "ui/Controls.h"
#include "ui/Dropdown.h"

static juce::Component* findById (juce::Component& root, const juce::String& id)
{
    if (root.getComponentID() == id)
        return &root;

    for (auto* child : root.getChildren())
        if (auto* found = findById (*child, id))
            return found;

    return nullptr;
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;

    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "katachi.png"));
    const int preset = argc > 2 ? juce::String (argv[2]).getIntValue() : 1;
    const int band = argc > 3 ? juce::String (argv[3]).getIntValue() : 3;
    const float scale = argc > 4 ? juce::String (argv[4]).getFloatValue() : 2.0f;
    const int phase = argc > 5 ? juce::String (argv[5]).getIntValue() : 1;
    const juce::String menu = argc > 6 ? juce::String (argv[6]) : juce::String();
    const int range = argc > 7 ? juce::String (argv[7]).getIntValue() : 1;

    constexpr double fs = 48000.0;
    constexpr int block = 512;

    KatachiAudioProcessor processor;
    processor.setPlayConfigDetails (2, 2, fs, block);
    processor.loadFactoryPreset (preset);

    if (auto* p = processor.getState().getParameter (katachi::params::kPhaseMode))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) phase));

    if (auto* p = processor.getState().getParameter (katachi::params::kDisplayRange))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) range));

    processor.prepareToPlay (fs, block);
    processor.selectedBand = band - 1;

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (katachi::ui::kBaseWidth, katachi::ui::kBaseHeight);
    auto& view = dynamic_cast<KatachiAudioProcessorEditor&> (*editor).getMainView();
    view.selectBand (band - 1);

    // Two seconds of pink-ish noise with a little low end, so the analyzer has something to show.
    juce::Random rng (7);
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    float b0 = 0, b1 = 0, b2 = 0, phaseAcc = 0;

    for (int n = 0; n < (int) (2.0 * fs / block); ++n)
    {
        for (int i = 0; i < block; ++i)
        {
            const float white = rng.nextFloat() * 2.0f - 1.0f;
            b0 = 0.99765f * b0 + white * 0.0990460f;
            b1 = 0.96300f * b1 + white * 0.2965164f;
            b2 = 0.57000f * b2 + white * 1.0526913f;
            phaseAcc += 2.0f * juce::MathConstants<float>::pi * 55.0f / (float) fs;
            const float v = 0.06f * (b0 + b1 + b2 + white * 0.1848f) + 0.1f * std::sin (phaseAcc);
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v);
        }

        processor.processBlock (buffer, midi);
        view.refresh();
    }

    for (int i = 0; i < 30; ++i)
        view.refresh();

    if (menu.isNotEmpty() && menu != "-")
    {
        auto* target = findById (view, menu);

        if (auto* trigger = dynamic_cast<katachi::ui::DropdownButton*> (target))
            trigger->onClick();
        else if (auto* icon = dynamic_cast<katachi::ui::IconButton*> (target))
            icon->onClick();
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;

    if (! stream.openedOk() || ! png.writeImageToStream (image, stream))
        return 1;

    editor.reset();
    processor.releaseResources();
    return 0;
}
