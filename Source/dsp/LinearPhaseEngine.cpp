#include "LinearPhaseEngine.h"

namespace katachi
{
namespace
{
    int log2Of (int powerOfTwo) noexcept
    {
        int order = 0;
        while ((1 << order) < powerOfTwo)
            ++order;
        return order;
    }
} // namespace

LinearPhaseEngine::LinearPhaseEngine() : juce::Thread ("Katachi FIR designer") {}

LinearPhaseEngine::~LinearPhaseEngine()
{
    stopThread (4000);
}

void LinearPhaseEngine::setSnapshotProvider (SnapshotProvider provider)
{
    const bool wasRunning = isThreadRunning();
    stopThread (4000);
    snapshotProvider = std::move (provider);

    if (wasRunning)
        startThread (juce::Thread::Priority::low);
}

int LinearPhaseEngine::firSizeFor (double rate) noexcept
{
    const int octaves = (int) std::lround (std::log2 (std::max (rate, 8000.0) / 48000.0));
    return 8192 << std::clamp (octaves, 0, 2);
}

std::vector<float> LinearPhaseEngine::designFir (const EqSnapshot& eq, double rate, int size, int partition)
{
    const int taps = size - 2 * partition + 1;
    const int delay = size / 2 - partition;

    // Zero-phase target on a fine grid (4x the FIR size), back to the time domain.
    const int gridOrder = log2Of (size) + 2;
    const int gridSize = 1 << gridOrder;
    juce::dsp::FFT fft (gridOrder);
    std::vector<float> grid ((size_t) gridSize * 2, 0.0f);

    for (int k = 0; k <= gridSize / 2; ++k)
    {
        const double f = (double) k * rate / gridSize;
        double magnitude = 1.0;

        for (const auto& band : eq)
            if (band.isAudible())
                magnitude *= analogMagnitude (band, std::max (f, 1.0e-3));

        grid[(size_t) (2 * k)] = (float) magnitude;
        grid[(size_t) (2 * k + 1)] = 0.0f;
    }

    fft.performRealOnlyInverseTransform (grid.data());

    // Centre the symmetric impulse on 'delay' and window it (Blackman).
    std::vector<float> fir ((size_t) taps);
    const double denom = (double) (taps - 1);

    for (int n = 0; n < taps; ++n)
    {
        const int index = ((n - delay) % gridSize + gridSize) % gridSize;
        const double x = 2.0 * std::numbers::pi * n / denom;
        const double window = 0.42 - 0.5 * std::cos (x) + 0.08 * std::cos (2.0 * x);
        fir[(size_t) n] = (float) (grid[(size_t) index] * window);
    }

    return fir;
}

void LinearPhaseEngine::designInto (Slot& slot, const EqSnapshot& eq)
{
    const auto fir = designFir (eq, sampleRate, firSize, partitionSize);
    std::vector<float> buffer ((size_t) partitionSize * 4);

    for (int p = 0; p < numPartitions; ++p)
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        const int begin = p * partitionSize;
        const int end = std::min ((int) fir.size(), begin + partitionSize);

        for (int n = begin; n < end; ++n)
            buffer[(size_t) (n - begin)] = fir[(size_t) n];

        partitionFft->performRealOnlyForwardTransform (buffer.data(), true);

        auto* dest = slot.spectra.data() + (size_t) p * (size_t) binCount;
        const auto* src = reinterpret_cast<const Complex*> (buffer.data());
        std::copy (src, src + binCount, dest);
    }
}

void LinearPhaseEngine::prepare (double newSampleRate, int newNumChannels)
{
    stopThread (4000);

    sampleRate = newSampleRate;
    numChannels = std::clamp (newNumChannels, 1, 2);
    firSize = firSizeFor (sampleRate);
    partitionSize = firSize / 32;
    numPartitions = firSize / partitionSize - 1;
    binCount = partitionSize + 1;
    partitionFft = std::make_unique<juce::dsp::FFT> (log2Of (2 * partitionSize));

    for (auto& slot : slots)
        slot.spectra.assign ((size_t) numPartitions * (size_t) binCount, Complex {});

    channelState.resize ((size_t) numChannels);

    for (auto& ch : channelState)
    {
        ch.input.assign ((size_t) partitionSize * 2, 0.0f);
        ch.output.assign ((size_t) partitionSize, 0.0f);
        ch.fdl.assign ((size_t) numPartitions * (size_t) binCount, Complex {});
        ch.fdlHead = 0;
    }

    fftBuffer.assign ((size_t) partitionSize * 4, 0.0f);
    fftBufferOld.assign ((size_t) partitionSize * 4, 0.0f);
    crossfade.resize ((size_t) partitionSize);

    for (int i = 0; i < partitionSize; ++i)
        crossfade[(size_t) i] = (float) (i + 1) / (float) partitionSize;

    position = 0;

    // Initial filter, designed synchronously so that the first block is already correct.
    const unsigned version = parameterVersion.load();
    const EqSnapshot eq = snapshotProvider ? snapshotProvider() : EqSnapshot {};
    designInto (slots[0], eq);
    slots[0].version = version;

    activeSlot = 0;
    workerSlot = 1;
    pendingSlot.store (-1);
    freedSlot.store (-1);
    designedVersion = version;
    activeVersion.store (version);

    startThread (juce::Thread::Priority::low);
}

void LinearPhaseEngine::release()
{
    stopThread (4000);
}

void LinearPhaseEngine::reset() noexcept
{
    for (auto& ch : channelState)
    {
        std::fill (ch.input.begin(), ch.input.end(), 0.0f);
        std::fill (ch.output.begin(), ch.output.end(), 0.0f);
        std::fill (ch.fdl.begin(), ch.fdl.end(), Complex {});
        ch.fdlHead = 0;
    }

    position = 0;
}

bool LinearPhaseEngine::isUpToDate() const noexcept
{
    return activeVersion.load() == parameterVersion.load();
}

void LinearPhaseEngine::run()
{
    while (! threadShouldExit())
    {
        wait (15);

        if (! active.load() || threadShouldExit())
            continue;

        if (workerSlot < 0)
        {
            // Our slot is published: wait until the audio thread gives one back.
            const int freed = freedSlot.exchange (-1);

            if (freed < 0)
                continue;

            workerSlot = freed;
        }

        const unsigned version = parameterVersion.load();

        if (version == designedVersion || ! snapshotProvider)
            continue;

        auto& slot = slots[(size_t) workerSlot];
        designInto (slot, snapshotProvider());
        slot.version = version;
        designedVersion = version;

        pendingSlot.store (workerSlot, std::memory_order_release);
        workerSlot = -1;
    }
}

void LinearPhaseEngine::convolve (Channel& ch, int slotIndex, float* buffer) noexcept
{
    auto* y = reinterpret_cast<Complex*> (buffer);
    std::fill (y, y + binCount, Complex {});

    const auto& spectra = slots[(size_t) slotIndex].spectra;

    for (int p = 0; p < numPartitions; ++p)
    {
        const int fdlIndex = (ch.fdlHead - p + numPartitions) % numPartitions;
        const Complex* x = ch.fdl.data() + (size_t) fdlIndex * (size_t) binCount;
        const Complex* h = spectra.data() + (size_t) p * (size_t) binCount;

        for (int k = 0; k < binCount; ++k)
            y[k] += x[k] * h[k];
    }

    partitionFft->performRealOnlyInverseTransform (buffer);
}

void LinearPhaseEngine::processPartition() noexcept
{
    int fadeFrom = -1;
    const int pending = pendingSlot.exchange (-1, std::memory_order_acquire);

    if (pending >= 0)
    {
        fadeFrom = activeSlot;
        activeSlot = pending;
    }

    for (auto& ch : channelState)
    {
        // Spectrum of [previous block, current block] into the frequency-domain delay line.
        std::copy (ch.input.begin(), ch.input.end(), fftBuffer.begin());
        std::fill (fftBuffer.begin() + 2 * partitionSize, fftBuffer.end(), 0.0f);
        partitionFft->performRealOnlyForwardTransform (fftBuffer.data(), true);

        ch.fdlHead = (ch.fdlHead + 1) % numPartitions;
        const auto* spectrum = reinterpret_cast<const Complex*> (fftBuffer.data());
        std::copy (spectrum, spectrum + binCount, ch.fdl.data() + (size_t) ch.fdlHead * (size_t) binCount);

        // Overlap-save: the second half of the circular convolution is the valid output.
        convolve (ch, activeSlot, fftBuffer.data());

        if (fadeFrom >= 0)
        {
            convolve (ch, fadeFrom, fftBufferOld.data());

            for (int i = 0; i < partitionSize; ++i)
            {
                const float t = crossfade[(size_t) i];
                const float fresh = fftBuffer[(size_t) (partitionSize + i)];
                const float old = fftBufferOld[(size_t) (partitionSize + i)];
                ch.output[(size_t) i] = old + t * (fresh - old);
            }
        }
        else
        {
            std::copy (fftBuffer.begin() + partitionSize, fftBuffer.begin() + 2 * partitionSize, ch.output.begin());
        }

        std::copy (ch.input.begin() + partitionSize, ch.input.end(), ch.input.begin());
    }

    if (fadeFrom >= 0)
    {
        activeVersion.store (slots[(size_t) activeSlot].version);
        freedSlot.store (fadeFrom, std::memory_order_release);
    }
}

void LinearPhaseEngine::process (float* const* channels, int numCh, int numSamples) noexcept
{
    numCh = std::min (numCh, (int) channelState.size());

    if (numCh <= 0 || partitionFft == nullptr)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        for (int c = 0; c < numCh; ++c)
        {
            auto& ch = channelState[(size_t) c];
            ch.input[(size_t) (partitionSize + position)] = channels[c][i];
            channels[c][i] = ch.output[(size_t) position];
        }

        if (++position == partitionSize)
        {
            processPartition();
            position = 0;
        }
    }
}
} // namespace katachi
