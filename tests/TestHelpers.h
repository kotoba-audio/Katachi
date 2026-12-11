#pragma once

#include "PluginProcessor.h"
#include "dsp/BandProcessor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <complex>
#include <numbers>
#include <vector>

namespace katachi::test
{
/** JUCE (message manager) is initialised for the whole run by JuceListener.cpp. */
inline void ensureJuce()
{
    jassert (juce::MessageManager::getInstanceWithoutCreating() != nullptr);
}

/** Textbook analog magnitudes (squared), written independently of FilterMath.h.
    w is the frequency normalised to the centre / cutoff frequency. */
namespace analytic
{
    inline double bell (double w, double gainDb, double q)
    {
        const double A = std::pow (10.0, gainDb / 40.0), r = 1.0 - w * w;
        return (r * r + std::pow (w * A / q, 2.0)) / (r * r + std::pow (w / (A * q), 2.0));
    }

    inline double lowShelf (double w, double gainDb, double q)
    {
        const double A = std::pow (10.0, gainDb / 40.0), b = w * std::sqrt (A) / q;
        return A * A * (std::pow (A - w * w, 2.0) + b * b) / (std::pow (1.0 - A * w * w, 2.0) + b * b);
    }

    inline double highShelf (double w, double gainDb, double q)
    {
        const double A = std::pow (10.0, gainDb / 40.0), b = w * std::sqrt (A) / q;
        return A * A * (std::pow (1.0 - A * w * w, 2.0) + b * b) / (std::pow (A - w * w, 2.0) + b * b);
    }

    inline double lowPass2 (double w, double q)  { return 1.0 / (std::pow (1.0 - w * w, 2.0) + std::pow (w / q, 2.0)); }
    inline double highPass2 (double w, double q) { return std::pow (w, 4.0) * lowPass2 (w, q); }

    inline double notch (double w, double q)
    {
        const double r = std::pow (1.0 - w * w, 2.0);
        return r / (r + std::pow (w / q, 2.0));
    }

    /** Butterworth of the given order (12 dB/oct = order 2). */
    inline double butterLowPass (double w, int order)  { return 1.0 / (1.0 + std::pow (w, 2.0 * order)); }
    inline double butterHighPass (double w, int order) { return 1.0 / (1.0 + std::pow (w, -2.0 * order)); }

    /** Bilinear-transform frequency warping (what a TPT SVF does). */
    inline double warped (double f, double fc, double fs)
    {
        return std::tan (std::numbers::pi * f / fs) / std::tan (std::numbers::pi * fc / fs);
    }

    inline double db (double magnitudeSquared) { return 10.0 * std::log10 (std::max (magnitudeSquared, 1.0e-30)); }
} // namespace analytic

/** Impulse response of a single band processed by the real BandProcessor. */
inline std::vector<float> bandImpulse (const BandParams& p, PhaseMode mode, double fs, int length = 1 << 16)
{
    BandProcessor band;
    band.setTarget (p);
    band.prepare (fs);

    std::vector<float> h ((size_t) length, 0.0f);
    h[0] = 1.0f;

    for (int start = 0; start < length; start += 512)
    {
        float* ch[] = { h.data() + start };
        band.process (ch, 1, std::min (512, length - start), mode);
    }

    return h;
}

/** DFT of a real sequence at one frequency. */
inline std::complex<double> dftAt (const std::vector<float>& x, double f, double fs)
{
    std::complex<double> sum;
    const double w = 2.0 * std::numbers::pi * f / fs;

    for (size_t n = 0; n < x.size(); ++n)
        sum += (double) x[n] * std::polar (1.0, -w * (double) n);

    return sum;
}

inline double measuredDb (const std::vector<float>& h, double f, double fs)
{
    return 20.0 * std::log10 (std::max (std::abs (dftAt (h, f, fs)), 1.0e-15));
}

inline BandParams band (FilterType type, double freq, double gainDb, double q, int slope = 12)
{
    BandParams p;
    p.used = true;
    p.enabled = true;
    p.type = type;
    p.freq = freq;
    p.gainDb = gainDb;
    p.q = q;
    p.slopeDb = slope;
    return p;
}

inline const std::vector<double>& testFrequencies()
{
    static const std::vector<double> f { 25.0, 60.0, 120.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0, 16000.0, 19000.0 };
    return f;
}
} // namespace katachi::test
