#pragma once

#include "Parameters.h"

namespace katachi::presets
{
struct PresetBand
{
    FilterType type;
    double freq;
    double gainDb;
    double q;
    int slopeDb = 12;
};

struct FactoryPreset
{
    juce::String name;
    std::vector<PresetBand> bands;
    double outputDb = 0.0;
};

/** Built-in presets (also exposed to the host as programs). The first one is the default state. */
const std::vector<FactoryPreset>& factoryPresets();

/** Replaces every band (and the output gain) with the preset's (message thread). */
void apply (const FactoryPreset& preset, const params::Refs& refs);

// User presets: XML files holding one A/B "Slot" snapshot.
inline constexpr const char* kFileExtension = ".katachi";

juce::File userPresetDirectory();
bool saveUserPreset (const juce::File& file, juce::AudioProcessorValueTreeState& state);
bool loadUserPreset (const juce::File& file, juce::AudioProcessorValueTreeState& state);
} // namespace katachi::presets
