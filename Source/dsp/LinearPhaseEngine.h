#pragma once

#include "FilterMath.h"

#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <complex>
#include <functional>
#include <vector>

namespace katachi
{
/** Linear-phase EQ: a symmetric FIR built from the target magnitude (the product of every band's
    analog magnitude), run through a uniformly-partitioned FFT convolution.

    Timing: the FIR has M = N - 2B + 1 taps and is centred on N/2 - B; the partitioned convolution
    adds B samples of buffering. The total latency is exactly N/2 samples.

    Threading:
      * the FIR is designed on a background thread (this object is a juce::Thread) whenever the
        parameter version changes;
      * the new partition spectra are handed to the audio thread through two pre-allocated slots and
        a handshake on atomics (no lock, no allocation on the audio thread): the worker only writes
        into the slot the audio thread has explicitly freed;
      * the audio thread crossfades from the old to the new filter over one partition. */
class LinearPhaseEngine : private juce::Thread
{
public:
    using SnapshotProvider = std::function<EqSnapshot()>;

    LinearPhaseEngine();
    ~LinearPhaseEngine() override;

    /** Where the background thread reads the EQ from (must be thread-safe, e.g. reading atomics). */
    void setSnapshotProvider (SnapshotProvider provider);

    /** Allocates everything for this sample rate and designs the initial filter synchronously.
        Not real-time safe (call from prepareToPlay). */
    void prepare (double sampleRate, int numChannels);
    void release();

    /** Clears the convolution history (audio thread). */
    void reset() noexcept;

    /** Turns background redesigns on or off (audio thread, lock-free). */
    void setActive (bool shouldBeActive) noexcept { active.store (shouldBeActive); }

    /** Tells the engine the parameters changed (any thread, lock-free). */
    void parametersChanged() noexcept { parameterVersion.fetch_add (1); }

    /** Processes the block in place (audio thread). */
    void process (float* const* channels, int numChannels, int numSamples) noexcept;

    int getLatencySamples() const noexcept { return firSize / 2; }
    int getPartitionSize() const noexcept { return partitionSize; }

    /** True once the filter matching the latest parameters is in use (for tests). */
    bool isUpToDate() const noexcept;

    /** N for a sample rate: 8192 at 44.1/48 kHz, doubled at 88.2/96 kHz and again at 176.4/192 kHz. */
    static int firSizeFor (double sampleRate) noexcept;

    /** Designs the symmetric FIR (length firSize - 2 * partition + 1, centred on firSize/2 - partition).
        Exposed for the tests. Not real-time safe. */
    static std::vector<float> designFir (const EqSnapshot& eq, double sampleRate, int firSize, int partition);

private:
    using Complex = std::complex<float>;

    struct Slot
    {
        std::vector<Complex> spectra; // numPartitions * (partitionSize + 1)
        unsigned version = 0;         // parameter version the slot was designed from
    };

    struct Channel;

    void run() override;
    void designInto (Slot& slot, const EqSnapshot& eq);
    void processPartition() noexcept;
    void convolve (Channel& ch, int slot, float* buffer) noexcept;

    SnapshotProvider snapshotProvider;

    double sampleRate = 48000.0;
    int firSize = 8192, partitionSize = 256, numPartitions = 31, binCount = 257, numChannels = 2;
    std::unique_ptr<juce::dsp::FFT> partitionFft;

    // Two slots: the active one (read by the audio thread) and the one the worker owns.
    std::array<Slot, 2> slots;
    int activeSlot = 0;                  // audio thread only
    int workerSlot = 1;                  // worker only; -1 while its slot is published
    std::atomic<int> pendingSlot { -1 }; // worker -> audio: a new filter is ready in this slot
    std::atomic<int> freedSlot { -1 };   // audio -> worker: this slot is no longer read

    std::atomic<bool> active { false };
    std::atomic<unsigned> parameterVersion { 1 };
    std::atomic<unsigned> activeVersion { 0 };
    unsigned designedVersion = 0;        // worker only

    // Per-channel convolution state.
    struct Channel
    {
        std::vector<float> input;          // 2 * partitionSize: previous + current input block
        std::vector<float> output;         // partitionSize: output being played
        std::vector<Complex> fdl;          // numPartitions * binCount, frequency-domain delay line
        int fdlHead = 0;
    };

    std::vector<Channel> channelState;
    std::vector<float> fftBuffer, fftBufferOld;  // 2 * (2 * partitionSize)
    std::vector<float> crossfade;                // partitionSize
    int position = 0;                            // sample position inside the current partition
};
} // namespace katachi
