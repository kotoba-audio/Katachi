// Magnitude responses of every filter shape, measured on the real DSP and compared with the
// analytic (textbook) values. Tolerance: 0.1 dB.

#include "TestHelpers.h"

using namespace katachi;
using namespace katachi::test;

namespace
{
constexpr double kToleranceDb = 0.1;

/** Expected analog |H|^2 for a band, from the independent formulas in TestHelpers.h. */
double expectedAnalog (const BandParams& p, double w)
{
    switch (p.type)
    {
        case FilterType::Bell:      return analytic::bell (w, p.gainDb, p.q);
        case FilterType::LowShelf:  return analytic::lowShelf (w, p.gainDb, p.q);
        case FilterType::HighShelf: return analytic::highShelf (w, p.gainDb, p.q);
        case FilterType::Notch:     return analytic::notch (w, p.q);
        case FilterType::LowCut:
            return std::abs (p.q - 1.0 / std::sqrt (2.0)) < 1.0e-9 ? analytic::butterHighPass (w, p.slopeDb / 6)
                                                                     : analytic::highPass2 (w, p.q);
        case FilterType::HighCut:
            return std::abs (p.q - 1.0 / std::sqrt (2.0)) < 1.0e-9 ? analytic::butterLowPass (w, p.slopeDb / 6)
                                                                     : analytic::lowPass2 (w, p.q);
    }

    return 1.0;
}

const double kButterworthQ = 1.0 / std::sqrt (2.0);

std::vector<BandParams> allShapes()
{
    return {
        band (FilterType::Bell, 1000.0, 6.0, 1.0),
        band (FilterType::Bell, 200.0, -12.0, 4.0),
        band (FilterType::Bell, 6000.0, 15.0, 0.5),
        band (FilterType::LowShelf, 300.0, 9.0, 0.71),
        band (FilterType::LowShelf, 120.0, -6.0, 1.5),
        band (FilterType::HighShelf, 5000.0, -6.0, 0.71),
        band (FilterType::HighShelf, 2000.0, 12.0, 0.5),
        band (FilterType::LowCut, 120.0, 0.0, kButterworthQ, 12),
        band (FilterType::LowCut, 120.0, 0.0, kButterworthQ, 24),
        band (FilterType::LowCut, 120.0, 0.0, kButterworthQ, 48),
        band (FilterType::LowCut, 400.0, 0.0, 2.0, 12),
        band (FilterType::HighCut, 6000.0, 0.0, kButterworthQ, 12),
        band (FilterType::HighCut, 6000.0, 0.0, kButterworthQ, 24),
        band (FilterType::HighCut, 6000.0, 0.0, kButterworthQ, 48),
        band (FilterType::HighCut, 2500.0, 0.0, 3.0, 12),
        band (FilterType::Notch, 1000.0, 0.0, 2.0),
    };
}

std::string describe (const BandParams& p, double f)
{
    return "type " + std::to_string ((int) p.type) + ", fc " + std::to_string (p.freq) + " Hz, gain "
         + std::to_string (p.gainDb) + " dB, Q " + std::to_string (p.q) + ", slope " + std::to_string (p.slopeDb)
         + " at " + std::to_string (f) + " Hz";
}
} // namespace

TEST_CASE ("Zero Latency (TPT SVF) matches the analytic bilinear response", "[filters][zero-latency]")
{
    for (const double fs : { 44100.0, 48000.0, 96000.0 })
    {
        for (const auto& p : allShapes())
        {
            const auto h = bandImpulse (p, PhaseMode::ZeroLatency, fs);

            for (const double f : testFrequencies())
            {
                const double expected = analytic::db (expectedAnalog (p, analytic::warped (f, p.freq, fs)));

                if (expected < -80.0)
                    continue; // deep stop band: below float noise, not a meaningful comparison

                INFO (describe (p, f) << " @ " << fs);
                CHECK_THAT (measuredDb (h, f, fs), Catch::Matchers::WithinAbs (expected, kToleranceDb));
            }
        }
    }
}

TEST_CASE ("FilterMath's SVF response is what the SVF processes", "[filters][zero-latency]")
{
    const double fs = 48000.0;

    for (const auto& p : allShapes())
    {
        const auto h = bandImpulse (p, PhaseMode::ZeroLatency, fs);

        for (const double f : testFrequencies())
        {
            const double drawn = bandMagnitudeDb (p, f, PhaseMode::ZeroLatency, fs);

            if (drawn < -80.0)
                continue;

            INFO (describe (p, f));
            CHECK_THAT (measuredDb (h, f, fs), Catch::Matchers::WithinAbs (drawn, 0.01));
        }
    }
}

TEST_CASE ("Natural Phase (matched biquads) follows the analog prototype without cramping", "[filters][natural]")
{
    const double fs = 48000.0;

    for (const auto& p : allShapes())
    {
        const auto h = bandImpulse (p, PhaseMode::NaturalPhase, fs);

        // 1. The DSP processes exactly what FilterMath (and therefore the display) computes.
        for (const double f : testFrequencies())
        {
            const double drawn = bandMagnitudeDb (p, f, PhaseMode::NaturalPhase, fs);

            if (drawn < -80.0)
                continue;

            INFO ("matched coefficients, " << describe (p, f));
            CHECK_THAT (measuredDb (h, f, fs), Catch::Matchers::WithinAbs (drawn, 0.01));
        }

        // 2. Exact match with the analog prototype where Vicanek's design pins it: DC, fc and Nyquist
        //    (single-section shapes; cut cascades are checked at DC / Nyquist through the stop band test).
        if (! typeUsesSlope (p.type) || p.slopeDb == 12)
        {
            for (const double f : { 1.0, p.freq })
            {
                const double expected = analytic::db (expectedAnalog (p, f / p.freq));

                if (expected < -80.0)
                    continue;

                INFO ("match point, " << describe (p, f));
                CHECK_THAT (bandMagnitudeDb (p, f, PhaseMode::NaturalPhase, fs), Catch::Matchers::WithinAbs (expected, kToleranceDb));
            }
        }

        // 3. Between the match points a second-order section can only approximate the prototype:
        //    in the pass and transition bands (above -20 dB), within 0.1 dB while the band sits well
        //    below Nyquist (fc <= fs/16, f <= fs/4) and within 1 dB everywhere up to 0.45 fs (the
        //    bilinear SVF is off by several dB there). Deep stop bands are not compared.
        for (const double f : testFrequencies())
        {
            const double expected = analytic::db (expectedAnalog (p, f / p.freq));

            if (expected < -20.0 || f > 0.45 * fs)
                continue;

            const double measured = measuredDb (h, f, fs);
            INFO ("analog prototype, " << describe (p, f));

            if (p.freq <= fs / 16.0 && f <= fs / 4.0)
                CHECK_THAT (measured, Catch::Matchers::WithinAbs (expected, kToleranceDb));
            else
                CHECK_THAT (measured, Catch::Matchers::WithinAbs (expected, 1.0));
        }
    }
}

TEST_CASE ("Natural Phase removes the cramping of the bilinear transform near Nyquist", "[filters][natural]")
{
    const double fs = 44100.0;
    const auto p = band (FilterType::Bell, 16000.0, 12.0, 2.0);
    const double analog = analytic::db (analytic::bell (1.0, 12.0, 2.0)); // +12 dB at fc

    const double natural = bandMagnitudeDb (p, 16000.0, PhaseMode::NaturalPhase, fs);
    CHECK_THAT (natural, Catch::Matchers::WithinAbs (analog, kToleranceDb));

    // Above fc the bilinear version is squeezed towards Nyquist; the matched one is not.
    const double analogAt19k = analytic::db (analytic::bell (19000.0 / 16000.0, 12.0, 2.0));
    const double naturalErr = std::abs (bandMagnitudeDb (p, 19000.0, PhaseMode::NaturalPhase, fs) - analogAt19k);
    const double svfErr = std::abs (bandMagnitudeDb (p, 19000.0, PhaseMode::ZeroLatency, fs) - analogAt19k);
    CHECK (naturalErr < svfErr);
    CHECK (naturalErr < 1.0);
}

TEST_CASE ("Bell with 0 dB gain is transparent in every mode", "[filters]")
{
    const auto p = band (FilterType::Bell, 1000.0, 0.0, 1.0);

    for (const auto mode : { PhaseMode::ZeroLatency, PhaseMode::NaturalPhase, PhaseMode::LinearPhase })
        for (const double f : testFrequencies())
            CHECK_THAT (bandMagnitudeDb (p, f, mode, 48000.0), Catch::Matchers::WithinAbs (0.0, 1.0e-6));
}

TEST_CASE ("Cut slopes: 12, 24 and 48 dB/oct", "[filters]")
{
    const double fs = 96000.0;

    for (const int slope : { 12, 24, 48 })
    {
        // Two octaves below a high-pass cutoff (Butterworth): about slope * 2 dB down.
        const auto p = band (FilterType::LowCut, 2000.0, 0.0, kButterworthQ, slope);
        const double oneOctave = bandMagnitudeDb (p, 500.0, PhaseMode::LinearPhase, fs)
                               - bandMagnitudeDb (p, 250.0, PhaseMode::LinearPhase, fs);
        INFO ("slope " << slope);
        CHECK_THAT (oneOctave, Catch::Matchers::WithinAbs ((double) slope, 0.5));
        CHECK_THAT (bandMagnitudeDb (p, 2000.0, PhaseMode::LinearPhase, fs), Catch::Matchers::WithinAbs (-3.01, 0.01));
    }
}

TEST_CASE ("The total response is the sum of the bands", "[filters][sum]")
{
    const double fs = 48000.0;
    EqSnapshot eq {};
    eq[0] = band (FilterType::LowCut, 80.0, 0.0, kButterworthQ, 24);
    eq[1] = band (FilterType::Bell, 400.0, -4.0, 1.5);
    eq[2] = band (FilterType::Bell, 3000.0, 5.0, 0.8);
    eq[3] = band (FilterType::HighShelf, 9000.0, 3.0, 0.71);
    eq[4] = band (FilterType::Bell, 1000.0, 12.0, 1.0);
    eq[4].enabled = false;                                          // switched off: no contribution
    eq[5] = band (FilterType::Bell, 2000.0, 12.0, 1.0);
    eq[5].used = false;                                             // not in use: no contribution

    for (const auto mode : { PhaseMode::ZeroLatency, PhaseMode::NaturalPhase, PhaseMode::LinearPhase })
    {
        for (const double f : testFrequencies())
        {
            double sum = 0.0;

            for (int b = 0; b < 4; ++b)
                sum += bandMagnitudeDb (eq[(size_t) b], f, mode, fs);

            CHECK_THAT (totalMagnitudeDb (eq, f, mode, fs), Catch::Matchers::WithinAbs (sum, 1.0e-9));
        }
    }

    // And the processed chain (every band in series) matches that sum.
    std::vector<float> h (1 << 16, 0.0f);
    h[0] = 1.0f;
    std::array<BandProcessor, kMaxBands> chain;

    for (size_t b = 0; b < chain.size(); ++b)
    {
        chain[b].setTarget (eq[b]);
        chain[b].prepare (fs);
    }

    for (int start = 0; start < (int) h.size(); start += 256)
    {
        float* ch[] = { h.data() + start };

        for (auto& bp : chain)
            bp.process (ch, 1, 256, PhaseMode::ZeroLatency);
    }

    for (const double f : testFrequencies())
    {
        double expected = 0.0;

        for (int b = 0; b < 4; ++b)
        {
            const auto& p = eq[(size_t) b];
            double w = analytic::warped (f, p.freq, fs);
            double m2 = 1.0;

            switch (p.type)
            {
                case FilterType::LowCut:    m2 = analytic::butterHighPass (w, p.slopeDb / 6); break;
                case FilterType::Bell:      m2 = analytic::bell (w, p.gainDb, p.q); break;
                case FilterType::HighShelf: m2 = analytic::highShelf (w, p.gainDb, p.q); break;
                default: break;
            }

            expected += analytic::db (m2);
        }

        if (expected < -80.0)
            continue;

        INFO ("chain at " << f << " Hz");
        CHECK_THAT (measuredDb (h, f, fs), Catch::Matchers::WithinAbs (expected, kToleranceDb));
    }
}
