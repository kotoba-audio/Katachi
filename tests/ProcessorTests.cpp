// Processor-level tests: state (with A/B), linear-phase latency and FIR, analyzer, band editing.

#include "TestHelpers.h"
#include "dsp/Analyzer.h"
#include "state/Presets.h"

#include <atomic>
#include <chrono>
#include <thread>

using namespace katachi;
using namespace katachi::test;

namespace
{
void setParam (KatachiAudioProcessor& p, const juce::String& id, float value)
{
    auto* param = p.getState().getParameter (id);
    REQUIRE (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

float getParam (KatachiAudioProcessor& p, const juce::String& id)
{
    auto* param = p.getState().getParameter (id);
    REQUIRE (param != nullptr);
    return param->convertFrom0to1 (param->getValue());
}

/** Processes blocks until the linear-phase engine runs the filter matching the parameters. */
void waitForLinearPhase (KatachiAudioProcessor& p, int blockSize = 512)
{
    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;

    for (int i = 0; i < 400 && ! p.getLinearPhaseEngine().isUpToDate(); ++i)
    {
        buffer.clear();
        p.processBlock (buffer, midi);
        std::this_thread::sleep_for (std::chrono::milliseconds (5));
    }

    REQUIRE (p.getLinearPhaseEngine().isUpToDate());
}

/** Impulse response of the whole processor (stereo, left channel returned). */
std::vector<float> processorImpulse (KatachiAudioProcessor& p, int length, int blockSize = 480)
{
    std::vector<float> out ((size_t) length, 0.0f);
    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;

    for (int start = 0; start < length; start += blockSize)
    {
        const int n = std::min (blockSize, length - start);
        buffer.setSize (2, n, false, false, true);
        buffer.clear();

        if (start == 0)
        {
            buffer.setSample (0, 0, 1.0f);
            buffer.setSample (1, 0, 1.0f);
        }

        p.processBlock (buffer, midi);
        std::copy_n (buffer.getReadPointer (0), n, out.data() + start);
    }

    return out;
}
} // namespace

//==================================================================================================
TEST_CASE ("State is saved and restored, including both A/B slots", "[state]")
{
    ensureJuce();

    juce::MemoryBlock saved;

    {
        KatachiAudioProcessor p;
        auto& refs = p.getRefs();

        // Slot A: one bell at +6 dB.
        const int bandA = params::addBand (refs, FilterType::Bell, 1000.0, 6.0);
        REQUIRE (bandA == 0);
        setParam (p, params::kOutputGain, -3.0f);
        setParam (p, params::kPhaseMode, 1.0f); // Natural Phase (global, not part of A/B)

        // Slot B starts as a copy of A, then diverges.
        p.getABSlots().switchTo (1, p.getState());
        CHECK (getParam (p, params::bandId (0, params::kGain)) == Catch::Approx (6.0f));
        setParam (p, params::bandId (0, params::kGain), -4.5f);
        params::addBand (refs, FilterType::LowCut, 80.0, 0.0);
        setParam (p, params::bandId (1, params::kSlope), 2.0f); // 48 dB/oct

        p.editorScale = 1.25f;
        p.getStateInformation (saved);
    }

    KatachiAudioProcessor restored;
    restored.setStateInformation (saved.getData(), (int) saved.getSize());

    // Live parameters = slot B.
    CHECK (restored.getABSlots().getActive() == 1);
    CHECK (getParam (restored, params::bandId (0, params::kGain)) == Catch::Approx (-4.5f));
    CHECK (getParam (restored, params::bandId (1, params::kUsed)) == Catch::Approx (1.0f));
    CHECK (getParam (restored, params::bandId (1, params::kType)) == Catch::Approx ((float) FilterType::LowCut));
    CHECK (getParam (restored, params::bandId (1, params::kSlope)) == Catch::Approx (2.0f));
    CHECK (getParam (restored, params::kOutputGain) == Catch::Approx (-3.0f));
    CHECK (getParam (restored, params::kPhaseMode) == Catch::Approx (1.0f));
    CHECK (restored.editorScale.load() == Catch::Approx (1.25f));

    // Back to A.
    restored.getABSlots().switchTo (0, restored.getState());
    CHECK (getParam (restored, params::bandId (0, params::kGain)) == Catch::Approx (6.0f));
    CHECK (getParam (restored, params::bandId (1, params::kUsed)) == Catch::Approx (0.0f));
    CHECK (getParam (restored, params::kOutputGain) == Catch::Approx (-3.0f));
    CHECK (getParam (restored, params::kPhaseMode) == Catch::Approx (1.0f)); // global: unchanged

    // Copy A -> B, then B equals A.
    restored.getABSlots().copyActiveToOther (restored.getState());
    restored.getABSlots().switchTo (1, restored.getState());
    CHECK (getParam (restored, params::bandId (0, params::kGain)) == Catch::Approx (6.0f));
    CHECK (getParam (restored, params::bandId (1, params::kUsed)) == Catch::Approx (0.0f));
}

TEST_CASE ("Restoring a state without A/B data resets the slots", "[state]")
{
    ensureJuce();
    KatachiAudioProcessor p;
    p.getABSlots().switchTo (1, p.getState());

    auto tree = p.getState().copyState();
    juce::MemoryBlock block;
    p.copyXmlToBinary (*tree.createXml(), block);

    KatachiAudioProcessor q;
    q.getABSlots().switchTo (1, q.getState());
    q.setStateInformation (block.getData(), (int) block.getSize());
    CHECK (q.getABSlots().getActive() == 0);

    // Garbage is ignored.
    const char junk[] = "not a state";
    q.setStateInformation (junk, (int) sizeof (junk));
    CHECK (q.getABSlots().getActive() == 0);
}

//==================================================================================================
TEST_CASE ("Linear Phase declares its latency and the signal arrives exactly then", "[linear][latency]")
{
    ensureJuce();

    for (const double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        KatachiAudioProcessor p;
        p.setPlayConfigDetails (2, 2, fs, 480);
        p.prepareToPlay (fs, 480);
        CHECK (p.getLatencySamples() == 0); // Zero Latency by default

        setParam (p, params::kPhaseMode, 2.0f);
        waitForLinearPhase (p);

        const int expected = LinearPhaseEngine::firSizeFor (fs) / 2;
        INFO ("fs " << fs);
        CHECK (p.getLatencySamples() == expected);
        CHECK (expected == (fs < 60000.0 ? 4096 : (fs < 120000.0 ? 8192 : 16384)));

        p.reset();
        const auto h = processorImpulse (p, expected * 3);
        const auto peak = std::distance (h.begin(), std::max_element (h.begin(), h.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); }));
        CHECK (peak == expected);
        CHECK (h[(size_t) expected] == Catch::Approx (1.0f).margin (1.0e-4));

        // Back to Zero Latency: no latency.
        setParam (p, params::kPhaseMode, 0.0f);
        juce::AudioBuffer<float> buffer (2, 64);
        juce::MidiBuffer midi;
        p.processBlock (buffer, midi);
        CHECK (p.getLatencySamples() == 0);
        p.releaseResources();
    }
}

TEST_CASE ("Linear Phase magnitude matches the target (sum of bands)", "[linear][filters]")
{
    ensureJuce();
    const double fs = 48000.0;
    KatachiAudioProcessor p;
    auto& refs = p.getRefs();
    p.setPlayConfigDetails (2, 2, fs, 512);
    setParam (p, params::kPhaseMode, 2.0f);
    p.prepareToPlay (fs, 512);

    params::addBand (refs, FilterType::Bell, 1000.0, 6.0);
    params::addBand (refs, FilterType::LowShelf, 200.0, -4.0);
    params::addBand (refs, FilterType::HighCut, 12000.0, 0.0);
    params::addBand (refs, FilterType::Bell, 4000.0, -8.0);
    setParam (p, params::bandId (3, params::kQ), 3.0f);

    waitForLinearPhase (p);
    p.reset();

    const int latency = p.getLatencySamples();
    auto h = processorImpulse (p, latency * 2 + 1024);
    const auto eq = refs.readEq();

    for (const double f : { 100.0, 200.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0 })
    {
        const double expected = totalMagnitudeDb (eq, f, PhaseMode::LinearPhase, fs);
        INFO ("f = " << f);
        CHECK_THAT (measuredDb (h, f, fs), Catch::Matchers::WithinAbs (expected, 0.1));
    }

    // Linear phase: the impulse response is symmetric around the latency.
    for (int n = 1; n < 2000; n += 37)
        CHECK_THAT ((double) h[(size_t) (latency + n)], Catch::Matchers::WithinAbs ((double) h[(size_t) (latency - n)], 1.0e-4));
}

TEST_CASE ("FIR design: symmetric, unit gain when flat", "[linear]")
{
    const int size = 8192, partition = 256;
    const auto fir = LinearPhaseEngine::designFir ({}, 48000.0, size, partition);
    REQUIRE ((int) fir.size() == size - 2 * partition + 1);

    const int centre = size / 2 - partition;
    CHECK (fir[(size_t) centre] == Catch::Approx (1.0f).margin (1.0e-5));

    for (size_t n = 0; n < fir.size(); ++n)
        if ((int) n != centre)
            REQUIRE (std::abs (fir[n]) < 1.0e-5f);
}

TEST_CASE ("Host bypass keeps the latency in Linear Phase", "[linear][latency]")
{
    ensureJuce();
    KatachiAudioProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 256);
    setParam (p, params::kPhaseMode, 2.0f);
    p.prepareToPlay (48000.0, 256);
    const int latency = p.getLatencySamples();
    REQUIRE (latency == 4096);

    std::vector<float> out ((size_t) latency * 2, 0.0f);
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;

    for (int start = 0; start < (int) out.size(); start += 256)
    {
        buffer.clear();

        if (start == 0)
            buffer.setSample (0, 10, 1.0f);

        p.processBlockBypassed (buffer, midi);
        std::copy_n (buffer.getReadPointer (0), 256, out.data() + start);
    }

    CHECK (out[(size_t) (10 + latency)] == Catch::Approx (1.0f));
    CHECK (std::count_if (out.begin(), out.end(), [] (float v) { return v != 0.0f; }) == 1);
}

//==================================================================================================
TEST_CASE ("Processing is stable and silent bands are transparent", "[dsp]")
{
    ensureJuce();

    for (const int mode : { 0, 1 })
    {
        KatachiAudioProcessor p;
        p.setPlayConfigDetails (1, 1, 44100.0, 333); // mono, odd block size
        p.prepareToPlay (44100.0, 333);
        setParam (p, params::kPhaseMode, (float) mode);

        juce::AudioBuffer<float> buffer (1, 333);
        juce::MidiBuffer midi;
        juce::Random rng (42);

        // No band in use: output == input (after the short phase-mode fade).
        for (int block = 0; block < 4; ++block)
            p.processBlock (buffer, midi);

        for (int i = 0; i < 333; ++i)
            buffer.setSample (0, i, rng.nextFloat() * 2.0f - 1.0f);

        juce::AudioBuffer<float> copy (buffer);
        p.processBlock (buffer, midi);

        for (int i = 0; i < 333; ++i)
            REQUIRE (buffer.getSample (0, i) == Catch::Approx (copy.getSample (0, i)).margin (1.0e-6));

        // Extreme settings with automation: never NaN / inf.
        auto& refs = p.getRefs();
        for (int b = 0; b < kMaxBands; ++b)
            params::addBand (refs, (FilterType) (b % kNumFilterTypes), 20.0 * std::pow (1000.0, b / 7.0), 30.0);

        for (int block = 0; block < 200; ++block)
        {
            for (int b = 0; b < kMaxBands; ++b)
            {
                setParam (p, params::bandId (b, params::kFreq), 20.0f + rng.nextFloat() * 19980.0f);
                setParam (p, params::bandId (b, params::kQ), 0.1f + rng.nextFloat() * 9.9f);
                setParam (p, params::bandId (b, params::kGain), rng.nextFloat() * 60.0f - 30.0f);
                setParam (p, params::bandId (b, params::kSlope), (float) rng.nextInt (3));
            }

            for (int i = 0; i < 333; ++i)
                buffer.setSample (0, i, rng.nextFloat() * 2.0f - 1.0f);

            p.processBlock (buffer, midi);

            for (int i = 0; i < 333; ++i)
                REQUIRE (std::isfinite (buffer.getSample (0, i)));
        }
    }
}

TEST_CASE ("Analyzer reads a full-scale sine at 0 dBFS", "[analyzer]")
{
    SpectrumAnalyzer analyzer;
    const double fs = 48000.0;
    const int bin = 100;
    const double f = bin * fs / SpectrumAnalyzer::kSize;

    std::vector<float> sine (SpectrumAnalyzer::kSize * 8);
    for (size_t n = 0; n < sine.size(); ++n)
        sine[n] = (float) std::sin (2.0 * std::numbers::pi * f * (double) n / fs);

    AnalyzerFifo fifo;
    const float* chans[] = { sine.data() };

    for (size_t start = 0; start < sine.size(); start += 1024)
    {
        fifo.push (chans, 1, 1024);
        chans[0] += 1024;
        analyzer.update (fifo);
    }

    const auto& db = analyzer.getMagnitudesDb();
    CHECK_THAT ((double) db[(size_t) bin], Catch::Matchers::WithinAbs (0.0, 0.2));
    CHECK (db[(size_t) bin + 40] < -60.0f);
}

TEST_CASE ("Analyzer update skips a backlog instead of processing all of it", "[analyzer]")
{
    SpectrumAnalyzer analyzer;
    AnalyzerFifo fifo;

    std::vector<float> noise (AnalyzerFifo::kCapacity - 1);
    juce::Random random (7);
    for (auto& x : noise)
        x = random.nextFloat() * 2.0f - 1.0f;

    const float* chans[] = { noise.data() };
    fifo.push (chans, 1, (int) noise.size());
    REQUIRE (fifo.getNumReady() > SpectrumAnalyzer::kMaxSamplesPerUpdate);

    CHECK (analyzer.update (fifo));
    CHECK (fifo.getNumReady() == 0);
}

// Regression: pluginval's "Open editor whilst processing" runs processBlock in a tight loop, faster
// than real time. update() used to drain the FIFO "until empty", which never happened, and froze the
// message thread. A watchdog stops the producer after 10 s so a regression fails instead of hanging.
TEST_CASE ("Analyzer update returns while the audio thread outpaces it", "[analyzer]")
{
    SpectrumAnalyzer analyzer;
    AnalyzerFifo fifo;
    std::atomic<bool> stop { false }, done { false };

    std::thread producer ([&]
    {
        std::vector<float> block (512, 0.25f);
        const float* chans[] = { block.data(), block.data() };

        while (! stop.load())
            fifo.push (chans, 2, (int) block.size());
    });

    std::thread watchdog ([&]
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds (10);

        while (! done.load() && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for (std::chrono::milliseconds (10));

        stop = true;
    });

    // Start once the producer has filled the FIFO, then keep updating for 300 ms.
    while (fifo.getNumReady() < SpectrumAnalyzer::kMaxSamplesPerUpdate && ! stop.load())
        std::this_thread::yield();

    double slowestMs = 0.0;
    int updates = 0, frames = 0;
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds (300);

    while (std::chrono::steady_clock::now() < end)
    {
        const auto start = std::chrono::steady_clock::now();
        frames += analyzer.update (fifo) ? 1 : 0;
        const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;
        slowestMs = std::max (slowestMs, elapsed.count());
        ++updates;
    }

    done = true;
    stop = true;
    producer.join();
    watchdog.join();

    INFO ("updates: " << updates << ", with a new frame: " << frames << ", slowest: " << slowestMs << " ms");
    CHECK (frames > 0);
    CHECK (slowestMs < 2000.0);
}

TEST_CASE ("Band editing helpers", "[state]")
{
    ensureJuce();
    KatachiAudioProcessor p;
    const auto& refs = p.getRefs();

    CHECK (params::countUsedBands (refs) == 0);

    for (int i = 0; i < kMaxBands; ++i)
        CHECK (params::addBand (refs, FilterType::Bell, 100.0 * (i + 1), 1.0) == i);

    CHECK (params::addBand (refs, FilterType::Bell, 100.0, 1.0) == -1);
    CHECK (params::countUsedBands (refs) == 8);

    params::deleteBand (refs, 3);
    CHECK (params::countUsedBands (refs) == 7);
    CHECK (params::duplicateBand (refs, 0) == 3);
    CHECK (refs.bands[3].read().freq == Catch::Approx (100.0 * std::pow (2.0, 1.0 / 3.0)).epsilon (1.0e-4));

    // Q follows the shape's default when it was untouched.
    params::setBandType (refs, 0, FilterType::LowShelf);
    CHECK (refs.bands[0].read().q == Catch::Approx (0.71).margin (1.0e-3));
    setParam (p, params::bandId (0, params::kQ), 3.0f);
    params::setBandType (refs, 0, FilterType::Bell);
    CHECK (refs.bands[0].read().q == Catch::Approx (3.0).margin (1.0e-3));

    params::resetBand (refs, 0);
    CHECK (refs.bands[0].read().q == Catch::Approx (1.0).margin (1.0e-3));
    CHECK (refs.bands[0].read().gainDb == Catch::Approx (0.0).margin (1.0e-3));

    p.loadFactoryPreset (1);
    CHECK (params::countUsedBands (refs) == (int) presets::factoryPresets()[1].bands.size());
    p.resetToDefaults();
    CHECK (params::countUsedBands (refs) == 0);
}

TEST_CASE ("Value formatting and parsing", "[state]")
{
    CHECK (params::formatFreq (1200.0) == "1.20 kHz");
    CHECK (params::formatFreq (85.0) == "85.0 Hz");
    CHECK (params::formatFreq (440.0) == "440 Hz");
    CHECK (params::formatFreq (12500.0) == "12.5 kHz");
    CHECK (params::formatGain (3.04) == "+3.0 dB");
    CHECK (params::formatGain (0.0) == "0.0 dB");
    CHECK (params::formatQ (0.707) == "0.71");

    CHECK (params::parseFreq ("1.2k").value_or (0) == Catch::Approx (1200.0));
    CHECK (params::parseFreq ("1.2 kHz").value_or (0) == Catch::Approx (1200.0));
    CHECK (params::parseFreq ("440 Hz").value_or (0) == Catch::Approx (440.0));
    CHECK (params::parseNumber ("-3.5 dB").value_or (0) == Catch::Approx (-3.5));
    CHECK (params::parseNumber (juce::String::fromUTF8 ("\xe2\x88\x92" "6 dB")).value_or (0) == Catch::Approx (-6.0));
    CHECK_FALSE (params::parseNumber ("abc").has_value());
}

TEST_CASE ("State restores every parameter exactly, bool and choice included", "[state]")
{
    ensureJuce();
    KatachiAudioProcessor p;
    juce::Random rng (1234);

    // Like a host (or pluginval): arbitrary normalised values, even on bool / choice parameters.
    std::vector<float> original;
    for (auto* param : p.getParameters())
    {
        param->setValueNotifyingHost (rng.nextFloat());
        original.push_back (param->getValue());
    }

    juce::MemoryBlock state;
    p.getStateInformation (state);

    for (auto* param : p.getParameters())
        param->setValueNotifyingHost (rng.nextFloat());

    p.setStateInformation (state.getData(), (int) state.getSize());

    // The state stores denormalised values, snapped to each parameter's grid (a bool is 0 or 1):
    // after a restore every parameter must sit exactly on that snapped value, never on the
    // arbitrary raw value it had before.
    for (size_t i = 0; i < original.size(); ++i)
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p.getParameters()[(int) i]);
        REQUIRE (ranged != nullptr);
        const float expected = ranged->convertTo0to1 (ranged->convertFrom0to1 (original[i]));
        INFO (ranged->getName (64));
        CHECK (ranged->getValue() == Catch::Approx (expected).margin (1.0e-4));
    }
}
