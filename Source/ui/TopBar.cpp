#include "TopBar.h"

#include "state/Presets.h"

namespace katachi::ui
{
namespace
{
    enum { kSaveId = 1000, kLoadId, kFactoryBase = 1 };

    const juce::String arrow = juce::String::fromUTF8 (" \xe2\x86\x92 "); // " → "
} // namespace

TopBar::TopBar (KatachiAudioProcessor& p, MenuHost& m) : processor (p), menus (m)
{
    addAndMakeVisible (presetButton);
    addAndMakeVisible (abSelector);
    addAndMakeVisible (copyButton);
    addAndMakeVisible (resetButton);

    presetButton.setComponentID ("presetMenu");
    presetButton.onClick = [this] { showPresetMenu(); };

    abSelector.onChange = [this] (int slot)
    {
        processor.getABSlots().switchTo (slot, processor.getState());

        if (onStateReplaced)
            onStateReplaced();
    };

    copyButton.onClick = [this] { processor.getABSlots().copyActiveToOther (processor.getState()); };

    resetButton.onClick = [this]
    {
        processor.resetToDefaults();

        if (onStateReplaced)
            onStateReplaced();
    };

    refresh();
}

void TopBar::refresh()
{
    const int active = processor.getABSlots().getActive();
    abSelector.setSelected (active);
    copyButton.setText (active == 0 ? "Copy A" + arrow + "B" : "Copy B" + arrow + "A");
    presetButton.setText (processor.getPresetName());

    const auto text = juce::String (params::countUsedBands (processor.getRefs())) + " / " + juce::String (kMaxBands) + " bands";

    if (text != counterText)
    {
        counterText = text;
        repaint (counterArea);
    }
}

void TopBar::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);
    g.setColour (palette::border);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    // Logo: a small white stroke curve and KATACHI in bold, tracked 0.18em.
    const float midY = (float) getHeight() * 0.5f;
    juce::Path curve;
    curve.startNewSubPath (20.0f, midY + 4.0f);
    curve.cubicTo (26.0f, midY + 4.0f, 27.0f, midY - 6.0f, 31.0f, midY - 6.0f);
    curve.cubicTo (35.0f, midY - 6.0f, 36.0f, midY + 4.0f, 42.0f, midY + 4.0f);
    g.setColour (palette::accent);
    g.strokePath (curve, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setFont (uiFont (14.0f, Weight::Bold, 0.18f));
    g.setColour (palette::text);
    g.drawText ("KATACHI", juce::Rectangle<float> (52.0f, 0.0f, 120.0f, (float) getHeight()), juce::Justification::centredLeft, false);

    g.setFont (monoFont (11.0f));
    g.setColour (palette::textSecondary);
    g.drawText (counterText, counterArea, juce::Justification::centredRight, false);
}

void TopBar::resized()
{
    const int h = 28, y = (getHeight() - h) / 2;
    presetButton.setBounds (196, y, 210, h);
    abSelector.setBounds (422, y, 76, h);
    copyButton.setBounds (508, y, 104, h);

    resetButton.setBounds (getWidth() - 20 - 64, y, 64, h);
    counterArea = { resetButton.getX() - 16 - 110, y, 110, h };
}

//==================================================================================================
void TopBar::showPresetMenu()
{
    if (menus.isOpenFor (presetButton))
    {
        menus.close();
        return;
    }

    std::vector<MenuItem> items;
    const auto& list = presets::factoryPresets();

    for (int i = 0; i < (int) list.size(); ++i)
    {
        MenuItem item;
        item.id = kFactoryBase + i;
        item.text = list[(size_t) i].name;
        item.ticked = list[(size_t) i].name == processor.getPresetName();
        items.push_back (item);
    }

    MenuItem save { kSaveId, juce::String::fromUTF8 ("Save preset\xe2\x80\xa6") };
    save.separatorBefore = true;
    items.push_back (save);
    items.push_back ({ kLoadId, juce::String::fromUTF8 ("Load preset\xe2\x80\xa6") });

    menus.show (presetButton, std::move (items), [this] (int id)
    {
        if (id == kSaveId)
            savePreset();
        else if (id == kLoadId)
            loadPreset();
        else
        {
            processor.loadFactoryPreset (id - kFactoryBase);

            if (onStateReplaced)
                onStateReplaced();
        }
    }, MenuHost::Direction::Down, 210);
}

void TopBar::savePreset()
{
    const auto dir = presets::userPresetDirectory();
    dir.createDirectory();

    chooser = std::make_unique<juce::FileChooser> ("Save Katachi preset", dir.getChildFile (processor.getPresetName() + presets::kFileExtension),
                                                   juce::String ("*") + presets::kFileExtension);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();

        if (file == juce::File())
            return;

        file = file.withFileExtension (presets::kFileExtension);

        if (presets::saveUserPreset (file, processor.getState()))
            processor.setPresetName (file.getFileNameWithoutExtension());
    });
}

void TopBar::loadPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Load Katachi preset", presets::userPresetDirectory(),
                                                   juce::String ("*") + presets::kFileExtension);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();

        if (file.existsAsFile() && presets::loadUserPreset (file, processor.getState()))
        {
            processor.setPresetName (file.getFileNameWithoutExtension());

            if (onStateReplaced)
                onStateReplaced();
        }
    });
}
} // namespace katachi::ui
