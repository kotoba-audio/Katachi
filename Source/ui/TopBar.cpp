#include "TopBar.h"

#include "state/Presets.h"

namespace katachi::ui
{
namespace
{
    enum { kSaveId = 1000, kLoadId, kFactoryBase = 1 };

    const juce::String arrow = juce::String::fromUTF8 (" \xe2\x86\x92 "); // " → "
} // namespace

TopBar::TopBar (KatachiAudioProcessor& p, MenuHost& m)
    : kotoba::PluginHeader ("Katachi", juce::String::fromUTF8 ("\xe3\x82\xab\xe3\x82\xbf\xe3\x83\x81"), // カタチ
                            "v" KATACHI_VERSION_STRING),
      processor (p), menus (m)
{
    addAndMakeVisible (presetButton);
    addAndMakeVisible (abSelector);
    addAndMakeVisible (copyButton);
    addAndMakeVisible (resetButton);

    // The editor handles Delete / Escape: buttons must not keep the keyboard focus.
    copyButton.setWantsKeyboardFocus (false);
    resetButton.setWantsKeyboardFocus (false);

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
    abSelector.setSelectedIndex (active, juce::dontSendNotification);

    const auto copyText = active == 0 ? "Copy A" + arrow + "B" : "Copy B" + arrow + "A";

    if (copyButton.getButtonText() != copyText)
        copyButton.setButtonText (copyText);

    presetButton.setText (processor.getPresetName());
}

void TopBar::resized()
{
    using namespace kotoba;
    auto row = getContentArea().withSizeKeepingCentre (getContentArea().getWidth(), size::controlHeight);

    resetButton.setBounds (row.removeFromRight (96));
    row.removeFromRight (space::xl);
    copyButton.setBounds (row.removeFromRight (148));
    row.removeFromRight (space::md);
    abSelector.setBounds (row.removeFromRight (96));
    row.removeFromRight (space::md);
    presetButton.setBounds (row.removeFromRight (std::min (240, row.getWidth())));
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
    }, MenuHost::Direction::Down, presetButton.getWidth());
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
