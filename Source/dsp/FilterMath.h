#pragma once

// FilterMath: the single source of truth for every filter in Katachi.
//
// The audio engines (BandProcessor, LinearPhaseEngine) and the UI (ResponseGraph) compute their
// coefficients and responses from the functions below, so what is drawn is exactly what is heard.
//
//  * Zero Latency  : TPT state-variable filters (Andrew Simper, Cytomic). Their response is the analog
//                    prototype evaluated at the bilinear-warped frequency.
//  * Natural Phase : "matched" biquads (Martin Vicanek, "Matched Second Order Digital Filters", 2016).
//                    Poles by impulse invariance, numerator fitted so that the magnitude equals the
//                    analog prototype at DC, at the centre frequency and at Nyquist: no cramping.
//  * Linear Phase  : FIR whose magnitude is the analog prototype itself (see LinearPhaseEngine).
//
// Everything here is header-only, allocation-free and safe to call from the audio thread.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace katachi
{
constexpr int kMaxBands  = 8;
constexpr int kMaxStages = 4; // 48 dB/oct = four cascaded second-order sections

enum class FilterType : int { Bell = 0, LowShelf, HighShelf, LowCut, HighCut, Notch };
constexpr int kNumFilterTypes = 6;

enum class PhaseMode : int { ZeroLatency = 0, NaturalPhase, LinearPhase };

// Slope choice index -> dB/oct.
constexpr std::array<int, 3> kSlopes { 12, 24, 48 };

constexpr double kMinFreq = 20.0, kMaxFreq = 20000.0;
constexpr double kMinGain = -30.0, kMaxGain = 30.0;
constexpr double kMinQ = 0.1, kMaxQ = 10.0;

inline constexpr bool typeUsesGain (FilterType t) noexcept
{
    return t == FilterType::Bell || t == FilterType::LowShelf || t == FilterType::HighShelf;
}

inline constexpr bool typeUsesSlope (FilterType t) noexcept
{
    return t == FilterType::LowCut || t == FilterType::HighCut;
}

/** Default Q: 0.71 for cuts and shelves, 1.0 for bells (and notches). */
inline constexpr double defaultQFor (FilterType t) noexcept
{
    return (t == FilterType::Bell || t == FilterType::Notch) ? 1.0 : 0.71;
}

/** Everything that defines one band, in plain values (no JUCE types). */
struct BandParams
{
    bool used = false;    // the band exists (shown as a node)
    bool enabled = true;  // the band's power switch
    FilterType type = FilterType::Bell;
    double freq = 1000.0;
    double gainDb = 0.0;
    double q = 1.0;
    int slopeDb = 12;

    bool isAudible() const noexcept { return used && enabled; }

    bool operator== (const BandParams&) const = default;
};

using EqSnapshot = std::array<BandParams, kMaxBands>;

//==================================================================================================
// Second-order sections
//==================================================================================================

/** The role of one second-order section in the analog domain. */
enum class StageKind : int { Peak, LowShelf, HighShelf, HighPass, LowPass, Notch };

struct Stage
{
    StageKind kind = StageKind::Peak;
    double freq = 1000.0;  // Hz
    double q = 1.0;
    double gainDb = 0.0;
};

struct StageList
{
    std::array<Stage, kMaxStages> stages {};
    int count = 0;
};

inline int numStagesFor (const BandParams& p) noexcept
{
    return typeUsesSlope (p.type) ? std::clamp (p.slopeDb / 12, 1, kMaxStages) : 1;
}

/** Q of section k (0-based) of an order-2n Butterworth cascade. */
inline double butterworthQ (int k, int n) noexcept
{
    return 1.0 / (2.0 * std::cos ((2.0 * k + 1.0) * std::numbers::pi / (4.0 * n)));
}

/** Splits a band into its second-order sections.
    Cuts: n = slope / 12 sections. Section k gets the Butterworth Q for the cascade scaled by
    (Q / 0.7071)^(1/n), so Q = 0.7071 gives an exact Butterworth response and a single section
    gets exactly the band's Q. */
inline StageList stagesFor (const BandParams& p) noexcept
{
    StageList list;

    switch (p.type)
    {
        case FilterType::Bell:      list.stages[0] = { StageKind::Peak,      p.freq, p.q, p.gainDb }; list.count = 1; break;
        case FilterType::LowShelf:  list.stages[0] = { StageKind::LowShelf,  p.freq, p.q, p.gainDb }; list.count = 1; break;
        case FilterType::HighShelf: list.stages[0] = { StageKind::HighShelf, p.freq, p.q, p.gainDb }; list.count = 1; break;
        case FilterType::Notch:     list.stages[0] = { StageKind::Notch,     p.freq, p.q, 0.0 };      list.count = 1; break;
        case FilterType::LowCut:
        case FilterType::HighCut:
        {
            const int n = numStagesFor (p);
            const double scale = std::pow (p.q * std::numbers::sqrt2, 1.0 / n); // (Q / 0.7071)^(1/n)
            const auto kind = p.type == FilterType::LowCut ? StageKind::HighPass : StageKind::LowPass;

            for (int k = 0; k < n; ++k)
                list.stages[(size_t) k] = { kind, p.freq, butterworthQ (k, n) * scale, 0.0 };

            list.count = n;
            break;
        }
    }

    return list;
}

//==================================================================================================
// Analog prototypes, in the variable s normalised to the stage's centre frequency.
//==================================================================================================

/** H(s) = (b2 s^2 + b1 s + b0) / (a2 s^2 + a1 s + a0), s = j f / fc. */
struct AnalogBiquad
{
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

    std::complex<double> at (std::complex<double> s) const noexcept
    {
        return (b2 * s * s + b1 * s + b0) / (a2 * s * s + a1 * s + a0);
    }

    /** |H(j w)|^2 for a real normalised frequency w. */
    double magnitudeSquared (double w) const noexcept
    {
        const double w2 = w * w;
        const double nr = b0 - b2 * w2, ni = b1 * w;
        const double dr = a0 - a2 * w2, di = a1 * w;
        return (nr * nr + ni * ni) / (dr * dr + di * di);
    }
};

/** Shelf / peak amplitude A = 10^(dB/40), so that A^2 is the linear gain of the shelf or peak. */
inline double amplitudeFromDb (double dB) noexcept { return std::pow (10.0, dB / 40.0); }

inline AnalogBiquad analogPrototype (const Stage& st) noexcept
{
    const double q = std::max (st.q, 1.0e-3);
    AnalogBiquad h;

    switch (st.kind)
    {
        case StageKind::Peak:
        {
            const double A = amplitudeFromDb (st.gainDb);
            h = { 1.0, A / q, 1.0, 1.0, 1.0 / (A * q), 1.0 };
            break;
        }
        case StageKind::LowShelf:
        {
            const double A = amplitudeFromDb (st.gainDb), sa = std::sqrt (A);
            h = { A * A, A * sa / q, A, 1.0, sa / q, A };
            break;
        }
        case StageKind::HighShelf:
        {
            const double A = amplitudeFromDb (st.gainDb), sa = std::sqrt (A);
            h = { A, A * sa / q, A * A, A, sa / q, 1.0 };
            break;
        }
        case StageKind::HighPass: h = { 0.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 }; break;
        case StageKind::LowPass:  h = { 1.0, 0.0, 0.0, 1.0, 1.0 / q, 1.0 }; break;
        case StageKind::Notch:    h = { 1.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 }; break;
    }

    return h;
}

/** Ideal (analog) magnitude of a whole band at frequency f, linear. Used by the linear-phase FIR. */
inline double analogMagnitude (const BandParams& p, double f) noexcept
{
    const auto list = stagesFor (p);
    double m2 = 1.0;

    for (int i = 0; i < list.count; ++i)
    {
        const auto& st = list.stages[(size_t) i];
        m2 *= analogPrototype (st).magnitudeSquared (f / st.freq);
    }

    return std::sqrt (m2);
}

//==================================================================================================
// Zero Latency: TPT SVF (Simper). out = m0 * v0 + m1 * v1 (band) + m2 * v2 (low)
//==================================================================================================

struct SvfCoeffs
{
    double g = 0, k = 1, a1 = 1, a2 = 0, a3 = 0;
    double m0 = 1, m1 = 0, m2 = 0;

    /** Exact digital response at w (radians / sample). */
    std::complex<double> response (double w) const noexcept
    {
        const std::complex<double> s (0.0, std::tan (0.5 * std::clamp (w, 0.0, 3.14159)) / g);
        const auto den = s * s + k * s + 1.0;
        return m0 + m1 * (s / den) + m2 * (1.0 / den);
    }
};

/** The highest centre frequency a section may have, as a fraction of the sample rate. */
constexpr double kMaxNormalisedFreq = 0.49;

inline double clampFreq (double f, double sampleRate) noexcept
{
    return std::clamp (f, 1.0, kMaxNormalisedFreq * sampleRate);
}

inline SvfCoeffs makeSvf (const Stage& st, double sampleRate) noexcept
{
    SvfCoeffs c;
    const double q = std::max (st.q, 1.0e-3);
    double g = std::tan (std::numbers::pi * clampFreq (st.freq, sampleRate) / sampleRate);

    switch (st.kind)
    {
        case StageKind::Peak:
        {
            const double A = amplitudeFromDb (st.gainDb);
            c.k = 1.0 / (q * A);
            c.m0 = 1.0; c.m1 = c.k * (A * A - 1.0); c.m2 = 0.0;
            break;
        }
        case StageKind::LowShelf:
        {
            const double A = amplitudeFromDb (st.gainDb);
            g /= std::sqrt (A);
            c.k = 1.0 / q;
            c.m0 = 1.0; c.m1 = c.k * (A - 1.0); c.m2 = A * A - 1.0;
            break;
        }
        case StageKind::HighShelf:
        {
            const double A = amplitudeFromDb (st.gainDb);
            g *= std::sqrt (A);
            c.k = 1.0 / q;
            c.m0 = A * A; c.m1 = c.k * (1.0 - A) * A; c.m2 = 1.0 - A * A;
            break;
        }
        case StageKind::LowPass:  c.k = 1.0 / q; c.m0 = 0.0; c.m1 = 0.0;   c.m2 = 1.0;  break;
        case StageKind::HighPass: c.k = 1.0 / q; c.m0 = 1.0; c.m1 = -c.k;  c.m2 = -1.0; break;
        case StageKind::Notch:    c.k = 1.0 / q; c.m0 = 1.0; c.m1 = -c.k;  c.m2 = 0.0;  break;
    }

    c.g = g;
    c.a1 = 1.0 / (1.0 + g * (g + c.k));
    c.a2 = g * c.a1;
    c.a3 = g * c.a2;
    return c;
}

//==================================================================================================
// Natural Phase: matched biquads (Vicanek)
//==================================================================================================

/** H(z) = (b0 + b1 z^-1 + b2 z^-2) / (1 + a1 z^-1 + a2 z^-2) */
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    std::complex<double> response (double w) const noexcept
    {
        const auto z1 = std::polar (1.0, -w);
        const auto z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }
};

/** Vicanek's basis: |sum c_i z^-i|^2 = C0 phi0 + C1 phi1 + C2 phi2 with
    C0 = (c0 + c1 + c2)^2, C1 = (c0 - c1 + c2)^2, C2 = -4 c0 c2. */
struct Phi
{
    double p0, p1, p2;

    explicit Phi (double w) noexcept
    {
        const double s = std::sin (0.5 * w);
        p1 = s * s;
        p0 = 1.0 - p1;
        p2 = 4.0 * p0 * p1;
    }
};

inline BiquadCoeffs makeMatched (const Stage& st, double sampleRate) noexcept
{
    constexpr double pi = std::numbers::pi;
    const auto proto = analogPrototype (st);
    const double w0 = 2.0 * pi * clampFreq (st.freq, sampleRate) / sampleRate;

    // Poles: impulse invariance on the prototype's denominator.
    const double wnNorm = std::sqrt (proto.a0 / proto.a2);           // pole frequency / centre frequency
    const double qp = std::sqrt (proto.a0 * proto.a2) / proto.a1;     // pole Q
    const double wp = std::min (w0 * wnNorm, 0.98 * pi);              // aliased poles would resonate in-band
    const double zeta = 0.5 / qp;

    BiquadCoeffs c;
    const double r = std::exp (-zeta * wp);

    if (zeta <= 1.0)
        c.a1 = -2.0 * r * std::cos (std::sqrt (1.0 - zeta * zeta) * wp);
    else
        c.a1 = -2.0 * r * std::cosh (std::sqrt (zeta * zeta - 1.0) * wp);

    c.a2 = r * r;

    const double A0 = (1.0 + c.a1 + c.a2) * (1.0 + c.a1 + c.a2);
    const double A1 = (1.0 - c.a1 + c.a2) * (1.0 - c.a1 + c.a2);
    const double A2 = -4.0 * c.a2;

    // Numerator: match |H|^2 of the prototype at DC, at Nyquist and at the centre frequency.
    auto target = [&] (double w) { return proto.magnitudeSquared (w / w0); };

    const double B0 = target (0.0) * A0;
    const double B1 = target (pi) * A1;

    const Phi phm (w0);
    const double den = A0 * phm.p0 + A1 * phm.p1 + A2 * phm.p2;
    const double B2 = (target (w0) * den - B0 * phm.p0 - B1 * phm.p1) / phm.p2;

    // Back to b0, b1, b2: (b0+b1+b2) = sqrt(B0), (b0-b1+b2) = sqrt(B1), b0*b2 = -B2/4.
    const double W = std::sqrt (std::max (B0, 0.0));
    const double V = std::sqrt (std::max (B1, 0.0));
    const double S = 0.5 * (W + V);
    const double disc = std::max (S * S + B2, 0.0);

    c.b1 = 0.5 * (W - V);
    c.b0 = 0.5 * (S + std::sqrt (disc)); // the larger root: zeros inside the unit circle (minimum phase)
    c.b2 = S - c.b0;
    return c;
}

//==================================================================================================
// Responses used by the display (and by the tests)
//==================================================================================================

/** Coefficients of one band for one mode, computed once and evaluated at many frequencies
    (the display draws hundreds of points per band). */
class BandEvaluator
{
public:
    BandEvaluator (const BandParams& p, PhaseMode m, double fs) noexcept : mode (m), sampleRate (fs), list (stagesFor (p))
    {
        for (int i = 0; i < list.count; ++i)
        {
            const auto& st = list.stages[(size_t) i];
            proto[(size_t) i] = analogPrototype (st);

            if (mode == PhaseMode::ZeroLatency)
                svf[(size_t) i] = makeSvf (st, sampleRate);
            else if (mode == PhaseMode::NaturalPhase)
                biquad[(size_t) i] = makeMatched (st, sampleRate);
        }
    }

    /** Complex response at f (Hz). Linear Phase is real (zero phase, latency aside). */
    std::complex<double> response (double f) const noexcept
    {
        const double w = 2.0 * std::numbers::pi * f / sampleRate;
        std::complex<double> h (1.0, 0.0);

        for (int i = 0; i < list.count; ++i)
        {
            switch (mode)
            {
                case PhaseMode::ZeroLatency:  h *= svf[(size_t) i].response (w); break;
                case PhaseMode::NaturalPhase: h *= biquad[(size_t) i].response (w); break;
                case PhaseMode::LinearPhase:
                    h *= std::sqrt (proto[(size_t) i].magnitudeSquared (f / list.stages[(size_t) i].freq));
                    break;
            }
        }

        return h;
    }

private:
    PhaseMode mode;
    double sampleRate;
    StageList list;
    std::array<AnalogBiquad, kMaxStages> proto {};
    std::array<SvfCoeffs, kMaxStages> svf {};
    std::array<BiquadCoeffs, kMaxStages> biquad {};
};

/** Complex response of one band at frequency f (Hz) for the given processing mode. */
inline std::complex<double> bandResponse (const BandParams& p, double f, PhaseMode mode, double sampleRate) noexcept
{
    return BandEvaluator (p, mode, sampleRate).response (f);
}

inline double toDb (double linear) noexcept { return 20.0 * std::log10 (std::max (linear, 1.0e-12)); }

/** Magnitude in dB of one band (0 dB when the band is not audible). */
inline double bandMagnitudeDb (const BandParams& p, double f, PhaseMode mode, double sampleRate) noexcept
{
    if (! p.isAudible())
        return 0.0;

    return toDb (std::abs (bandResponse (p, f, mode, sampleRate)));
}

/** Magnitude in dB of the whole EQ: the sum (in dB) of every audible band. */
inline double totalMagnitudeDb (const EqSnapshot& bands, double f, PhaseMode mode, double sampleRate) noexcept
{
    double sum = 0.0;

    for (const auto& b : bands)
        if (b.isAudible())
            sum += bandMagnitudeDb (b, f, mode, sampleRate);

    return sum;
}
} // namespace katachi
