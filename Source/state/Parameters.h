#pragma once

#include "dsp/FilterMath.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <optional>

namespace katachi::params
{
// Global parameter IDs.
inline constexpr const char* kOutputGain = "output_gain";
inline constexpr const char* kPhaseMode = "phase_mode";
inline constexpr const char* kAnalyzerMode = "analyzer_mode";
inline constexpr const char* kDisplayRange = "display_range";

// Per-band parameter names: the ID is "b<N>_<name>", N from 1 to 8.
inline constexpr const char* kUsed = "used";
inline constexpr const char* kEnabled = "enabled";
inline constexpr const char* kType = "type";
inline constexpr const char* kFreq = "freq";
inline constexpr const char* kGain = "gain";
inline constexpr const char* kQ = "q";
inline constexpr const char* kSlope = "slope";

enum class AnalyzerMode : int { Pre = 0, Post, Off };

constexpr std::array<int, 4> kDisplayRanges { 6, 12, 18, 30 };

juce::String bandId (int bandIndex, const char* name); // bandIndex is 0-based
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

/** Default frequency of each slot, spread over the spectrum. */
double defaultFreqFor (int bandIndex) noexcept;

const juce::StringArray& typeNames();
const juce::StringArray& slopeNames();
const juce::StringArray& phaseModeNames();
const juce::StringArray& analyzerModeNames();
const juce::StringArray& displayRangeNames();

// Value <-> text (also used by the knobs' text entry).
juce::String formatFreq (double hz);
juce::String formatGain (double dB);
juce::String formatQ (double q);
std::optional<double> parseFreq (const juce::String& text);
std::optional<double> parseNumber (const juce::String& text);

/** Typed pointers to the parameters of one band. */
struct BandRefs
{
    juce::AudioParameterBool* used = nullptr;
    juce::AudioParameterBool* enabled = nullptr;
    juce::AudioParameterChoice* type = nullptr;
    juce::AudioParameterFloat* freq = nullptr;
    juce::AudioParameterFloat* gain = nullptr;
    juce::AudioParameterFloat* q = nullptr;
    juce::AudioParameterChoice* slope = nullptr;

    /** Reads the band (lock-free: safe on any thread). */
    BandParams read() const noexcept;
    std::array<juce::RangedAudioParameter*, 7> all() const noexcept;
};

/** Typed pointers to every parameter. */
struct Refs
{
    explicit Refs (juce::AudioProcessorValueTreeState& state);

    std::array<BandRefs, kMaxBands> bands {};
    juce::AudioParameterFloat* outputGain = nullptr;
    juce::AudioParameterChoice* phaseMode = nullptr;
    juce::AudioParameterChoice* analyzerMode = nullptr;
    juce::AudioParameterChoice* displayRange = nullptr;

    EqSnapshot readEq() const noexcept;
    PhaseMode getPhaseMode() const noexcept;
    AnalyzerMode getAnalyzerMode() const noexcept;
    int getDisplayRangeDb() const noexcept;
};

/** Sets a parameter from the UI as one complete gesture (message thread). */
void setValue (juce::RangedAudioParameter& param, float denormalisedValue);

//==================================================================================================
// Band editing (message thread). These are what the UI and the presets use.
//==================================================================================================
int countUsedBands (const Refs& refs) noexcept;
int firstFreeBand (const Refs& refs) noexcept;

/** Adds a band, returns its index or -1 when all eight are in use. */
int addBand (const Refs& refs, FilterType type, double freq, double gainDb);
void deleteBand (const Refs& refs, int band);
/** Copies a band into a free slot, a third of an octave higher. Returns the new index or -1. */
int duplicateBand (const Refs& refs, int band);
/** Gain back to 0 dB, Q to the shape's default, slope 12 dB/oct, power on. Keeps shape and frequency. */
void resetBand (const Refs& refs, int band);
/** Changes the shape; a Q still at the old shape's default follows the new shape's default. */
void setBandType (const Refs& refs, int band, FilterType type);
void writeBand (const Refs& refs, int band, const BandParams& p);
/** Every band and the output gain back to their defaults (phase mode, analyzer and range are kept). */
void resetAll (const Refs& refs);
} // namespace katachi::params
