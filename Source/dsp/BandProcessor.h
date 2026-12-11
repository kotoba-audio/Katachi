#pragma once

#include "FilterMath.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace katachi
{
/** One EQ band for the zero-latency modes (Zero Latency = TPT SVF, Natural Phase = matched biquads).

    Frequency, gain and Q are smoothed over ~20 ms, and coefficients are recomputed every
    kControlRate samples while a ramp is running. Switching the band on or off, or changing its
    shape or slope, is click-free: the band crossfades with its own input (dry) before the
    structure changes, then fades back in.

    No allocation after prepare(); process() is real-time safe. */
class BandProcessor
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kControlRate = 16;
    static constexpr double kSmoothingSeconds = 0.02;

    void prepare (double sampleRate);
    void reset() noexcept;

    /** Sets the parameters to reach. Cheap: call it once per block. */
    void setTarget (const BandParams& p) noexcept;

    /** Jumps straight to the target (no ramp). Used after prepare / state changes and in tests. */
    void snapToTarget() noexcept;

    /** Processes the block in place. mode must be ZeroLatency or NaturalPhase. */
    void process (float* const* channels, int numChannels, int numSamples, PhaseMode mode) noexcept;

    /** True when the band currently has no effect at all (faded out). */
    bool isIdle() const noexcept;

private:
    struct SvfState  { double ic1 = 0, ic2 = 0; };
    struct BiquadState { double s1 = 0, s2 = 0; };

    void updateCoefficients (PhaseMode mode) noexcept;
    void clearState() noexcept;
    BandParams currentParams() const noexcept;

    double sampleRate = 48000.0;

    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative> freq { 1000.0 }, q { 1.0 };
    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Linear> gain { 0.0 }, mix { 0.0 };

    BandParams target;               // what the host / UI asks for
    FilterType activeType = FilterType::Bell;
    int activeSlope = 12;
    bool coefficientsDirty = true;
    PhaseMode coeffMode = PhaseMode::ZeroLatency;

    int numStages = 1;
    std::array<SvfCoeffs, kMaxStages> svf {};
    std::array<BiquadCoeffs, kMaxStages> biquad {};
    std::array<std::array<SvfState, kMaxStages>, kMaxChannels> svfState {};
    std::array<std::array<BiquadState, kMaxStages>, kMaxChannels> biquadState {};
};
} // namespace katachi
