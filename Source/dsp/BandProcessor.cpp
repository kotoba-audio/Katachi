#include "BandProcessor.h"

namespace katachi
{
void BandProcessor::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;

    freq.reset (sampleRate, kSmoothingSeconds);
    q.reset (sampleRate, kSmoothingSeconds);
    gain.reset (sampleRate, kSmoothingSeconds);
    mix.reset (sampleRate, kSmoothingSeconds);

    snapToTarget();
}

void BandProcessor::clearState() noexcept
{
    for (auto& ch : svfState)
        ch.fill ({});

    for (auto& ch : biquadState)
        ch.fill ({});
}

void BandProcessor::reset() noexcept
{
    clearState();
    coefficientsDirty = true;
}

void BandProcessor::setTarget (const BandParams& p) noexcept
{
    target = p;

    freq.setTargetValue (std::clamp (p.freq, kMinFreq, kMaxFreq));
    q.setTargetValue (std::clamp (p.q, kMinQ, kMaxQ));
    gain.setTargetValue (std::clamp (p.gainDb, kMinGain, kMaxGain));

    const bool sameStructure = p.type == activeType && (! typeUsesSlope (p.type) || p.slopeDb == activeSlope);
    mix.setTargetValue (p.isAudible() && sameStructure ? 1.0 : 0.0);
}

void BandProcessor::snapToTarget() noexcept
{
    activeType = target.type;
    activeSlope = target.slopeDb;

    freq.setCurrentAndTargetValue (std::clamp (target.freq, kMinFreq, kMaxFreq));
    q.setCurrentAndTargetValue (std::clamp (target.q, kMinQ, kMaxQ));
    gain.setCurrentAndTargetValue (std::clamp (target.gainDb, kMinGain, kMaxGain));
    mix.setCurrentAndTargetValue (target.isAudible() ? 1.0 : 0.0);

    clearState();
    coefficientsDirty = true;
}

bool BandProcessor::isIdle() const noexcept
{
    return ! mix.isSmoothing() && mix.getTargetValue() <= 0.0;
}

BandParams BandProcessor::currentParams() const noexcept
{
    BandParams p = target;
    p.used = true;
    p.enabled = true;
    p.type = activeType;
    p.slopeDb = activeSlope;
    p.freq = freq.getCurrentValue();
    p.q = q.getCurrentValue();
    p.gainDb = gain.getCurrentValue();
    return p;
}

void BandProcessor::updateCoefficients (PhaseMode mode) noexcept
{
    const auto list = stagesFor (currentParams());
    numStages = list.count;

    for (int i = 0; i < list.count; ++i)
    {
        const auto& st = list.stages[(size_t) i];

        if (mode == PhaseMode::NaturalPhase)
            biquad[(size_t) i] = makeMatched (st, sampleRate);
        else
            svf[(size_t) i] = makeSvf (st, sampleRate);
    }

    coeffMode = mode;
    coefficientsDirty = false;
}

void BandProcessor::process (float* const* channels, int numChannels, int numSamples, PhaseMode mode) noexcept
{
    numChannels = std::min (numChannels, kMaxChannels);

    if (mode != coeffMode)
    {
        clearState();
        coefficientsDirty = true;
    }

    std::array<float, kControlRate> mixRamp {};

    for (int start = 0; start < numSamples; start += kControlRate)
    {
        const int len = std::min (kControlRate, numSamples - start);

        // Structure change (shape / slope / power): wait until the band has faded out.
        if (! mix.isSmoothing() && mix.getCurrentValue() <= 0.0)
        {
            const bool structureChanged = target.type != activeType
                                       || (typeUsesSlope (target.type) && target.slopeDb != activeSlope);
            if (structureChanged)
            {
                activeType = target.type;
                activeSlope = target.slopeDb;
                clearState();
                coefficientsDirty = true;
                mix.setTargetValue (target.isAudible() ? 1.0 : 0.0);
            }
        }

        if (isIdle())
        {
            // Silent band: keep the smoothers in step so the next fade-in starts from the right place.
            freq.skip (len);
            q.skip (len);
            gain.skip (len);
            coefficientsDirty = true;
            continue;
        }

        if (freq.isSmoothing() || q.isSmoothing() || gain.isSmoothing())
        {
            freq.skip (len);
            q.skip (len);
            gain.skip (len);
            coefficientsDirty = true;
        }

        if (coefficientsDirty)
            updateCoefficients (mode);

        const bool ramping = mix.isSmoothing();

        if (ramping)
            for (int i = 0; i < len; ++i)
                mixRamp[(size_t) i] = (float) mix.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = channels[ch] + start;

            if (mode == PhaseMode::NaturalPhase)
            {
                auto& states = biquadState[(size_t) ch];

                for (int i = 0; i < len; ++i)
                {
                    const double x = data[i];
                    double y = x;

                    for (int s = 0; s < numStages; ++s)
                    {
                        const auto& c = biquad[(size_t) s];
                        auto& st = states[(size_t) s];
                        const double out = c.b0 * y + st.s1;
                        st.s1 = c.b1 * y - c.a1 * out + st.s2;
                        st.s2 = c.b2 * y - c.a2 * out;
                        y = out;
                    }

                    data[i] = ramping ? (float) (x + mixRamp[(size_t) i] * (y - x)) : (float) y;
                }
            }
            else
            {
                auto& states = svfState[(size_t) ch];

                for (int i = 0; i < len; ++i)
                {
                    const double x = data[i];
                    double y = x;

                    for (int s = 0; s < numStages; ++s)
                    {
                        const auto& c = svf[(size_t) s];
                        auto& st = states[(size_t) s];
                        const double v3 = y - st.ic2;
                        const double v1 = c.a1 * st.ic1 + c.a2 * v3;
                        const double v2 = st.ic2 + c.a2 * st.ic1 + c.a3 * v3;
                        st.ic1 = 2.0 * v1 - st.ic1;
                        st.ic2 = 2.0 * v2 - st.ic2;
                        y = c.m0 * y + c.m1 * v1 + c.m2 * v2;
                    }

                    data[i] = ramping ? (float) (x + mixRamp[(size_t) i] * (y - x)) : (float) y;
                }
            }
        }
    }
}
} // namespace katachi
