#include "Presets.h"

#include "ABSlots.h"

namespace katachi::presets
{
using FT = FilterType;

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list {
        { "Default", {}, 0.0 },
        { "Vocal Presence",
          { { FT::LowCut, 80.0, 0.0, 0.71, 24 },
            { FT::Bell, 300.0, -2.5, 1.2 },
            { FT::Bell, 3200.0, 2.5, 1.0 },
            { FT::HighShelf, 10000.0, 2.0, 0.71 } } },
        { "Kick Punch",
          { { FT::LowCut, 30.0, 0.0, 0.71, 24 },
            { FT::Bell, 60.0, 3.0, 1.4 },
            { FT::Bell, 400.0, -4.0, 1.5 },
            { FT::Bell, 3500.0, 2.5, 2.0 } } },
        { "Acoustic Guitar",
          { { FT::LowCut, 90.0, 0.0, 0.71, 12 },
            { FT::Bell, 200.0, -3.0, 1.0 },
            { FT::Bell, 5000.0, 2.0, 0.8 },
            { FT::HighShelf, 12000.0, 1.5, 0.71 } } },
        { "Gentle Master",
          { { FT::LowCut, 20.0, 0.0, 0.71, 48 },
            { FT::LowShelf, 80.0, 1.0, 0.71 },
            { FT::Bell, 250.0, -0.8, 0.8 },
            { FT::HighShelf, 12000.0, 1.2, 0.71 } } },
        { "De-Mud",
          { { FT::Bell, 250.0, -4.0, 1.4 },
            { FT::Bell, 500.0, -2.0, 2.0 } } },
        { "Air & Weight",
          { { FT::LowShelf, 100.0, 2.5, 0.71 },
            { FT::HighShelf, 14000.0, 3.0, 0.71 } } },
        { "Telephone",
          { { FT::LowCut, 400.0, 0.0, 0.71, 48 },
            { FT::Bell, 1500.0, 4.0, 1.2 },
            { FT::HighCut, 3400.0, 0.0, 0.71, 48 } } },
        { "Hum Removal 50 Hz",
          { { FT::LowCut, 30.0, 0.0, 0.71, 24 },
            { FT::Notch, 50.0, 0.0, 8.0 },
            { FT::Notch, 100.0, 0.0, 8.0 },
            { FT::Notch, 150.0, 0.0, 8.0 } } },
    };

    return list;
}

void apply (const FactoryPreset& preset, const params::Refs& refs)
{
    for (int b = 0; b < kMaxBands; ++b)
    {
        BandParams p;
        p.freq = params::defaultFreqFor (b);

        if (b < (int) preset.bands.size())
        {
            const auto& src = preset.bands[(size_t) b];
            p.used = true;
            p.type = src.type;
            p.freq = src.freq;
            p.gainDb = src.gainDb;
            p.q = src.q;
            p.slopeDb = src.slopeDb;
        }

        params::writeBand (refs, b, p);
    }

    params::setValue (*refs.outputGain, (float) preset.outputDb);
}

juce::File userPresetDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Kotoba Audio")
        .getChildFile ("Katachi")
        .getChildFile ("Presets");
}

bool saveUserPreset (const juce::File& file, juce::AudioProcessorValueTreeState& state)
{
    auto tree = ABSlots::capture (state);
    tree.setProperty ("plugin", "Katachi", nullptr);

    if (auto xml = tree.createXml())
    {
        file.getParentDirectory().createDirectory();
        return xml->writeTo (file);
    }

    return false;
}

bool loadUserPreset (const juce::File& file, juce::AudioProcessorValueTreeState& state)
{
    const auto xml = juce::XmlDocument::parse (file);

    if (xml == nullptr)
        return false;

    const auto tree = juce::ValueTree::fromXml (*xml);

    if (! tree.hasType ("Slot"))
        return false;

    ABSlots::apply (tree, state);
    return true;
}
} // namespace katachi::presets
