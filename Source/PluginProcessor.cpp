#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "state/Presets.h"

using namespace katachi;

KatachiAudioProcessor::KatachiAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KATACHI", params::createLayout()),
      refs (apvts)
{
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            apvts.addParameterListener (ranged->paramID, this);

    // The FIR designer reads the parameters directly (atomics: safe from its thread).
    linearPhase.setSnapshotProvider ([this] { return refs.readEq(); });
}

KatachiAudioProcessor::~KatachiAudioProcessor()
{
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            apvts.removeParameterListener (ranged->paramID, this);

    linearPhase.release();
}

void KatachiAudioProcessor::parameterChanged (const juce::String&, float)
{
    linearPhase.parametersChanged();
}

//==================================================================================================
bool KatachiAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void KatachiAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate.store (sampleRate);

    for (int b = 0; b < kMaxBands; ++b)
    {
        bands[(size_t) b].setTarget (refs.bands[(size_t) b].read());
        bands[(size_t) b].prepare (sampleRate);
    }

    const int numChannels = std::max (1, std::min (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    linearPhase.prepare (sampleRate, numChannels);

    outputGain.reset (sampleRate, BandProcessor::kSmoothingSeconds);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (refs.outputGain->get()));
    modeFade.reset (sampleRate, 0.01);
    modeFade.setCurrentAndTargetValue (1.0f);

    const auto mode = refs.getPhaseMode();
    activeMode.store ((int) mode);
    linearPhase.setActive (mode == PhaseMode::LinearPhase);

    bypassDelay.setSize (2, linearPhase.getLatencySamples() + 1);
    bypassDelay.clear();
    bypassWrite = 0;

    updateLatency (mode);
}

void KatachiAudioProcessor::releaseResources()
{
    linearPhase.release();
}

void KatachiAudioProcessor::reset()
{
    for (auto& band : bands)
        band.reset();

    linearPhase.reset();
    bypassDelay.clear();
    bypassWrite = 0;
}

void KatachiAudioProcessor::updateLatency (PhaseMode mode)
{
    const int latency = mode == PhaseMode::LinearPhase ? linearPhase.getLatencySamples() : 0;

    if (latency != getLatencySamples())
        setLatencySamples (latency);
}

double KatachiAudioProcessor::getTailLengthSeconds() const
{
    if (getActivePhaseMode() == PhaseMode::LinearPhase)
        return (double) linearPhase.getLatencySamples() * 2.0 / std::max (1.0, currentSampleRate.load());

    return 0.0;
}

//==================================================================================================
void KatachiAudioProcessor::pushDelayLine (float* const* channels, int numChannels, int numSamples, bool replace) noexcept
{
    // Writes the input into the bypass delay line; with 'replace', the buffer then holds the input
    // delayed by the latency (the line is latency + 1 samples long).
    const int size = bypassDelay.getNumSamples();

    if (size <= 0)
        return;

    numChannels = std::min (numChannels, bypassDelay.getNumChannels());
    int write = bypassWrite;

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* line = bypassDelay.getWritePointer (ch);
        write = bypassWrite;

        for (int i = 0; i < numSamples; ++i)
        {
            line[write] = channels[ch][i];
            write = (write + 1) % size;

            if (replace)
                channels[ch][i] = line[write]; // oldest sample = written 'size - 1' samples ago
        }
    }

    bypassWrite = write;
}

void KatachiAudioProcessor::processEq (float* const* channels, int numChannels, int numSamples, PhaseMode mode) noexcept
{
    if (mode == PhaseMode::LinearPhase)
    {
        linearPhase.process (channels, numChannels, numSamples);
        return;
    }

    for (auto& band : bands)
        band.process (channels, numChannels, numSamples, mode);
}

void KatachiAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();

    for (int ch = numIn; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numChannels = std::min ({ numIn, buffer.getNumChannels(), BandProcessor::kMaxChannels });

    if (numSamples == 0 || numChannels == 0)
        return;

    auto* const* channels = buffer.getArrayOfWritePointers();
    const auto analyzer = refs.getAnalyzerMode();
    const bool feedAnalyzer = analyzerConsumer.load() && analyzer != params::AnalyzerMode::Off;

    if (feedAnalyzer && analyzer == params::AnalyzerMode::Pre)
        analyzerFifo.push (channels, numChannels, numSamples);

    for (size_t b = 0; b < bands.size(); ++b)
        bands[b].setTarget (refs.bands[b].read());

    outputGain.setTargetValue (juce::Decibels::decibelsToGain (refs.outputGain->get()));

    auto mode = (PhaseMode) activeMode.load();
    const auto requested = refs.getPhaseMode();

    // Keeps the bypass delay line current, so a host bypass in Linear Phase is seamless.
    if (getLatencySamples() > 0)
        pushDelayLine (channels, numChannels, numSamples, false);

    processEq (channels, numChannels, numSamples, mode);

    if (requested != mode)
    {
        // Fade the old engine out over this block, then start the new one from silence.
        const float from = modeFade.getCurrentValue();

        for (int ch = 0; ch < numChannels; ++ch)
            buffer.applyGainRamp (ch, 0, numSamples, from, 0.0f);

        mode = requested;
        activeMode.store ((int) mode);

        if (mode == PhaseMode::LinearPhase)
            linearPhase.reset();
        else
            for (auto& band : bands)
                band.snapToTarget();

        linearPhase.setActive (mode == PhaseMode::LinearPhase);
        updateLatency (mode);

        modeFade.setCurrentAndTargetValue (0.0f);
        modeFade.setTargetValue (1.0f);
    }
    else if (modeFade.isSmoothing())
    {
        modeFade.applyGain (buffer, numSamples);
    }

    if (outputGain.isSmoothing())
        outputGain.applyGain (buffer, numSamples);
    else if (std::abs (outputGain.getCurrentValue() - 1.0f) > 1.0e-6f)
        buffer.applyGain (0, numSamples, outputGain.getCurrentValue());

    if (feedAnalyzer && analyzer == params::AnalyzerMode::Post)
        analyzerFifo.push (channels, numChannels, numSamples);
}

void KatachiAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();

    for (int ch = numIn; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // Keep the reported latency: in Linear Phase the dry signal is delayed by the same amount.
    if (getLatencySamples() > 0)
        pushDelayLine (buffer.getArrayOfWritePointers(), std::min (numIn, buffer.getNumChannels()), numSamples, true);
}

//==================================================================================================
juce::AudioProcessorEditor* KatachiAudioProcessor::createEditor()
{
    return new KatachiAudioProcessorEditor (*this);
}

int KatachiAudioProcessor::getNumPrograms()
{
    return (int) presets::factoryPresets().size();
}

int KatachiAudioProcessor::getCurrentProgram()
{
    return currentProgram;
}

void KatachiAudioProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, getNumPrograms()))
        loadFactoryPreset (index);
}

const juce::String KatachiAudioProcessor::getProgramName (int index)
{
    const auto& list = presets::factoryPresets();
    return juce::isPositiveAndBelow (index, (int) list.size()) ? list[(size_t) index].name : juce::String();
}

void KatachiAudioProcessor::loadFactoryPreset (int index)
{
    const auto& list = presets::factoryPresets();

    if (! juce::isPositiveAndBelow (index, (int) list.size()))
        return;

    currentProgram = index;
    setPresetName (list[(size_t) index].name);
    presets::apply (list[(size_t) index], refs);
}

void KatachiAudioProcessor::resetToDefaults()
{
    params::resetAll (refs);
    currentProgram = 0;
    setPresetName ("Default");
}

juce::String KatachiAudioProcessor::getPresetName() const
{
    const juce::SpinLock::ScopedLockType lock (presetNameLock);
    return presetName;
}

void KatachiAudioProcessor::setPresetName (const juce::String& name)
{
    const juce::SpinLock::ScopedLockType lock (presetNameLock);
    presetName = name;
}

//==================================================================================================
void KatachiAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    for (auto old = state.getChildWithName (ABSlots::kTreeType); old.isValid(); old = state.getChildWithName (ABSlots::kTreeType))
        state.removeChild (old, nullptr);

    state.appendChild (abSlots.toValueTree (apvts), nullptr);
    state.setProperty ("pluginVersion", KATACHI_VERSION_STRING, nullptr);
    state.setProperty ("editorScale", editorScale.load(), nullptr);
    state.setProperty ("presetName", getPresetName(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void KatachiAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    const auto slots = tree.getChildWithName (ABSlots::kTreeType);
    abSlots.fromValueTree (slots);

    if (slots.isValid())
        tree.removeChild (slots, nullptr);

    editorScale = juce::jlimit (0.75f, 2.0f, (float) tree.getProperty ("editorScale", 1.0f));
    setPresetName (tree.getProperty ("presetName", "Default").toString());

    apvts.replaceState (tree);

    // The APVTS adapters compare snapped values: a bool or choice parameter whose raw value is
    // 0.47 already "equals" a restored 0 and would be left at 0.47. Force the exact values.
    for (auto* p : getParameters())
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            if (const auto* raw = apvts.getRawParameterValue (ranged->paramID))
            {
                const float normalised = ranged->convertTo0to1 (raw->load());

                if (std::abs (ranged->getValue() - normalised) > 1.0e-6f)
                    ranged->setValueNotifyingHost (normalised);
            }
        }
    }
}

//==================================================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KatachiAudioProcessor();
}
