#pragma once

#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <vector>

namespace katachi
{
/** Audio thread -> UI thread sample transport (single producer, single consumer, lock-free).
    The audio thread pushes the mono sum of its channels; when the UI is not reading, new samples
    are simply dropped. Nothing allocates after construction. */
class AnalyzerFifo
{
public:
    static constexpr int kCapacity = 1 << 15;

    AnalyzerFifo() : buffer ((size_t) kCapacity, 0.0f) {}

    /** Audio thread. */
    void push (const float* const* channels, int numChannels, int numSamples) noexcept
    {
        if (numChannels <= 0 || numSamples <= 0)
            return;

        const float scale = 1.0f / (float) numChannels;
        const auto scope = fifo.write (numSamples);

        auto writeRange = [&] (int dest, int count, int sourceOffset)
        {
            for (int i = 0; i < count; ++i)
            {
                float sum = 0.0f;

                for (int ch = 0; ch < numChannels; ++ch)
                    sum += channels[ch][sourceOffset + i];

                buffer[(size_t) (dest + i)] = sum * scale;
            }
        };

        writeRange (scope.startIndex1, scope.blockSize1, 0);
        writeRange (scope.startIndex2, scope.blockSize2, scope.blockSize1);
    }

    /** UI thread: copies up to maxSamples into dest, returns how many were read. */
    int pull (float* dest, int maxSamples) noexcept
    {
        const auto scope = fifo.read (maxSamples);

        std::copy_n (buffer.data() + scope.startIndex1, scope.blockSize1, dest);
        std::copy_n (buffer.data() + scope.startIndex2, scope.blockSize2, dest + scope.blockSize1);
        return scope.blockSize1 + scope.blockSize2;
    }

    /** UI thread: samples waiting to be read. */
    int getNumReady() const noexcept { return fifo.getNumReady(); }

    /** UI thread: drops the oldest numSamples queued samples. */
    void discard (int numSamples) noexcept
    {
        const auto scope = fifo.read (numSamples);
        juce::ignoreUnused (scope);
    }

    /** UI thread: drops everything queued. */
    void clear() noexcept { discard (fifo.getNumReady()); }

private:
    juce::AbstractFifo fifo { kCapacity };
    std::vector<float> buffer;
};

/** UI-side spectrum: 4096-point FFT, Hann window, 50 % overlap, smoothed over time. */
class SpectrumAnalyzer
{
public:
    static constexpr int kOrder = 12;
    static constexpr int kSize = 1 << kOrder;   // 4096
    static constexpr int kHop = kSize / 2;      // 50 % overlap
    static constexpr int kNumBins = kSize / 2 + 1;
    static constexpr float kFloorDb = -120.0f;

    SpectrumAnalyzer();

    /** Reads what the FIFO holds and computes as many frames as are ready.
        Returns true when at least one new frame was produced. */
    /** Most samples one update() consumes: four frames. Older samples are skipped. */
    static constexpr int kMaxSamplesPerUpdate = kSize * 4;

    /** UI thread: consumes what the FIFO holds *now*, never more than kMaxSamplesPerUpdate (the
        oldest are dropped), so it returns promptly even when the audio thread runs faster than real
        time (offline rendering, validators). Returns true when a new frame was computed. */
    bool update (AnalyzerFifo& fifo);

    /** Feeds samples directly (tests / offline). Returns true when a frame was produced. */
    bool pushSamples (const float* samples, int numSamples);

    /** Smoothed magnitude of each bin, in dBFS (a full-scale sine reads 0 dB). */
    const std::vector<float>& getMagnitudesDb() const noexcept { return smoothedDb; }

    void setSampleRate (double rate) noexcept { sampleRate = rate; }
    double getSampleRate() const noexcept { return sampleRate; }

    /** Clears the history (e.g. when the analyzer is switched back on). */
    void reset();

private:
    void computeFrame();

    juce::dsp::FFT fft { kOrder };
    std::vector<float> window, ring, frame, scratch, smoothedDb;
    int ringWrite = 0, samplesSinceFrame = 0;
    double sampleRate = 48000.0;
    float windowGain = 1.0f;
};
} // namespace katachi
