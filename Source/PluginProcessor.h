#pragma once

#include "dsp/Analyzer.h"
#include "dsp/BandProcessor.h"
#include "dsp/LinearPhaseEngine.h"
#include "state/ABSlots.h"
#include "state/Parameters.h"

#include <juce_audio_processors/juce_audio_processors.h>

class KatachiAudioProcessor final : public juce::AudioProcessor,
                                    private juce::AudioProcessorValueTreeState::Listener
{
public:
    KatachiAudioProcessor();
    ~KatachiAudioProcessor() override;

    //==============================================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Katachi"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    // Programs = factory presets.
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================================
    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }
    const katachi::params::Refs& getRefs() const noexcept { return refs; }
    katachi::ABSlots& getABSlots() noexcept { return abSlots; }
    katachi::AnalyzerFifo& getAnalyzerFifo() noexcept { return analyzerFifo; }

    /** The UI turns the analyzer feed on while it is visible. */
    void setAnalyzerConsumerActive (bool isActive) noexcept { analyzerConsumer.store (isActive); }

    /** Sample rate the DSP runs at (for the display). */
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(); }

    /** Phase mode the audio thread is actually running (it follows the parameter after a short fade). */
    katachi::PhaseMode getActivePhaseMode() const noexcept { return (katachi::PhaseMode) activeMode.load(); }

    /** Linear-phase engine (exposed for the tests). */
    const katachi::LinearPhaseEngine& getLinearPhaseEngine() const noexcept { return linearPhase; }

    // UI state kept across editor instances (not automatable).
    int selectedBand = -1;                 // message thread only
    std::atomic<float> editorScale { 1.0f };

    /** Name shown on the preset button (thread-safe: hosts may save the state from any thread). */
    juce::String getPresetName() const;
    void setPresetName (const juce::String& name);

    void loadFactoryPreset (int index);
    void resetToDefaults();

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void updateLatency (katachi::PhaseMode mode);
    void processEq (float* const* channels, int numChannels, int numSamples, katachi::PhaseMode mode) noexcept;
    void pushDelayLine (float* const* channels, int numChannels, int numSamples, bool replace) noexcept;

    juce::AudioProcessorValueTreeState apvts;
    katachi::params::Refs refs;
    katachi::ABSlots abSlots;

    std::array<katachi::BandProcessor, katachi::kMaxBands> bands;
    katachi::LinearPhaseEngine linearPhase;
    katachi::AnalyzerFifo analyzerFifo;
    std::atomic<bool> analyzerConsumer { false };

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> outputGain { 1.0f };
    juce::SmoothedValue<float> modeFade { 1.0f };
    std::atomic<int> activeMode { 0 };
    std::atomic<double> currentSampleRate { 48000.0 };

    // Latency-compensated bypass (Linear Phase).
    juce::AudioBuffer<float> bypassDelay;
    int bypassWrite = 0;

    std::atomic<int> currentProgram { 0 };
    mutable juce::SpinLock presetNameLock;
    juce::String presetName { "Default" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KatachiAudioProcessor)
};
