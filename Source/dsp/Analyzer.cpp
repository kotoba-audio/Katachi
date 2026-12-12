#include "Analyzer.h"

#include <algorithm>
#include <numbers>

namespace katachi
{
SpectrumAnalyzer::SpectrumAnalyzer()
    : window ((size_t) kSize),
      ring ((size_t) kSize, 0.0f),
      frame ((size_t) kSize * 2, 0.0f),
      scratch ((size_t) kSize, 0.0f),
      smoothedDb ((size_t) kNumBins, kFloorDb)
{
    double sum = 0.0;

    for (int i = 0; i < kSize; ++i)
    {
        // Periodic Hann window.
        window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * std::numbers::pi * i / kSize));
        sum += window[(size_t) i];
    }

    // Amplitude normalisation: a full-scale sine on a bin centre reads 0 dB.
    windowGain = (float) (2.0 / sum);
}

void SpectrumAnalyzer::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f);
    std::fill (smoothedDb.begin(), smoothedDb.end(), kFloorDb);
    ringWrite = 0;
    samplesSinceFrame = 0;
}

bool SpectrumAnalyzer::pushSamples (const float* samples, int numSamples)
{
    bool produced = false;

    for (int i = 0; i < numSamples; ++i)
    {
        ring[(size_t) ringWrite] = samples[i];
        ringWrite = (ringWrite + 1) % kSize;

        if (++samplesSinceFrame >= kHop)
        {
            samplesSinceFrame = 0;
            computeFrame();
            produced = true;
        }
    }

    return produced;
}

bool SpectrumAnalyzer::update (AnalyzerFifo& fifo)
{
    // Snapshot of what is queued now: samples the audio thread adds meanwhile wait for the next
    // update. Draining "until empty" never ends when the producer outpaces the FFTs.
    int remaining = fifo.getNumReady();

    // Only the newest samples reach the screen: skip a backlog (stalled UI, offline host).
    if (remaining > kMaxSamplesPerUpdate)
    {
        fifo.discard (remaining - kMaxSamplesPerUpdate);
        remaining = kMaxSamplesPerUpdate;
    }

    bool produced = false;

    while (remaining > 0)
    {
        const int read = fifo.pull (scratch.data(), std::min (remaining, (int) scratch.size()));

        if (read <= 0)
            break;

        remaining -= read;
        produced = pushSamples (scratch.data(), read) || produced;
    }

    return produced;
}

void SpectrumAnalyzer::computeFrame()
{
    // Oldest sample first, windowed.
    for (int i = 0; i < kSize; ++i)
        frame[(size_t) i] = ring[(size_t) ((ringWrite + i) % kSize)] * window[(size_t) i];

    std::fill (frame.begin() + kSize, frame.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (frame.data(), true);

    // Temporal smoothing in dB: fast attack, slower release.
    constexpr float attack = 0.7f, release = 0.25f;

    for (int k = 0; k < kNumBins; ++k)
    {
        const float magnitude = frame[(size_t) k] * windowGain;
        const float db = magnitude > 1.0e-7f ? 20.0f * std::log10 (magnitude) : kFloorDb;
        auto& s = smoothedDb[(size_t) k];
        s += (db - s) * (db > s ? attack : release);
    }
}
} // namespace katachi
