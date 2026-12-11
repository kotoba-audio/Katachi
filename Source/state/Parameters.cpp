#include "Parameters.h"

namespace katachi::params
{
juce::String bandId (int bandIndex, const char* name)
{
    return "b" + juce::String (bandIndex + 1) + "_" + name;
}

double defaultFreqFor (int bandIndex) noexcept
{
    static constexpr std::array<double, kMaxBands> freqs { 50.0, 120.0, 300.0, 750.0, 1800.0, 4000.0, 8000.0, 15000.0 };
    return freqs[(size_t) std::clamp (bandIndex, 0, kMaxBands - 1)];
}

const juce::StringArray& typeNames()
{
    static const juce::StringArray names { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" };
    return names;
}

const juce::StringArray& slopeNames()
{
    static const juce::StringArray names { "12 dB/oct", "24 dB/oct", "48 dB/oct" };
    return names;
}

const juce::StringArray& phaseModeNames()
{
    static const juce::StringArray names { "Zero Latency", "Natural Phase", "Linear Phase" };
    return names;
}

const juce::StringArray& analyzerModeNames()
{
    static const juce::StringArray names { "Pre", "Post", "Off" };
    return names;
}

const juce::StringArray& displayRangeNames()
{
    static const juce::StringArray names { "6 dB", "12 dB", "18 dB", "30 dB" };
    return names;
}

//==================================================================================================
juce::String formatFreq (double hz)
{
    if (hz >= 10000.0) return juce::String (hz / 1000.0, 1) + " kHz";
    if (hz >= 1000.0)  return juce::String (hz / 1000.0, 2) + " kHz";
    if (hz >= 100.0)   return juce::String (juce::roundToInt (hz)) + " Hz";
    return juce::String (hz, 1) + " Hz";
}

juce::String formatGain (double dB)
{
    const double rounded = std::round (dB * 10.0) / 10.0;
    const auto text = juce::String (std::abs (rounded), 1) + " dB";

    if (rounded > 0.0) return "+" + text;
    if (rounded < 0.0) return juce::String::fromUTF8 ("\xe2\x88\x92") + text; // minus sign
    return text;
}

juce::String formatQ (double q)
{
    return juce::String (q, 2);
}

std::optional<double> parseNumber (const juce::String& text)
{
    auto t = text.trim().toLowerCase()
                 .replace (juce::String::fromUTF8 ("\xe2\x88\x92"), "-")
                 .replace (",", ".")
                 .removeCharacters (" ");

    for (const char* unit : { "khz", "hz", "db", "q" })
        if (t.endsWith (unit))
            t = t.dropLastCharacters ((int) std::strlen (unit));

    double multiplier = 1.0;

    if (t.endsWith ("k"))
    {
        multiplier = 1000.0;
        t = t.dropLastCharacters (1);
    }

    if (t.isEmpty() || ! t.containsOnly ("0123456789.+-e"))
        return std::nullopt;

    return t.getDoubleValue() * multiplier;
}

std::optional<double> parseFreq (const juce::String& text)
{
    const auto lower = text.trim().toLowerCase();
    auto value = parseNumber (lower);

    if (value && lower.contains ("khz"))
        *value *= 1000.0;

    return value;
}

//==================================================================================================
namespace
{
    juce::NormalisableRange<float> logRange (float minValue, float maxValue)
    {
        const float ratio = std::log (maxValue / minValue);

        return { minValue, maxValue,
                 [=] (float, float, float x) { return minValue * std::exp (ratio * x); },
                 [=] (float, float, float v) { return std::log (v / minValue) / ratio; },
                 [=] (float, float, float v) { return juce::jlimit (minValue, maxValue, v); } };
    }

    juce::AudioParameterFloatAttributes floatAttributes (std::function<juce::String (double)> format,
                                                         std::function<std::optional<double> (const juce::String&)> parse)
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([format] (float v, int) { return format ((double) v); })
            .withValueFromStringFunction ([parse] (const juce::String& s) { return (float) parse (s).value_or (0.0); });
    }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int b = 0; b < kMaxBands; ++b)
    {
        const auto prefix = "Band " + juce::String (b + 1) + " ";
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("band" + juce::String (b + 1),
                                                                           "Band " + juce::String (b + 1), " | ");

        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { bandId (b, kUsed), 1 },
                                                                     prefix + "Used", false));
        group->addChild (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { bandId (b, kEnabled), 1 },
                                                                     prefix + "On", true));
        group->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bandId (b, kType), 1 },
                                                                       prefix + "Shape", typeNames(), 0));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { bandId (b, kFreq), 1 }, prefix + "Freq", logRange ((float) kMinFreq, (float) kMaxFreq),
            (float) defaultFreqFor (b),
            floatAttributes (formatFreq, parseFreq).withLabel ("Hz")));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { bandId (b, kGain), 1 }, prefix + "Gain",
            juce::NormalisableRange<float> ((float) kMinGain, (float) kMaxGain, 0.01f), 0.0f,
            floatAttributes (formatGain, parseNumber).withLabel ("dB")));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { bandId (b, kQ), 1 }, prefix + "Q", logRange ((float) kMinQ, (float) kMaxQ),
            (float) defaultQFor (FilterType::Bell),
            floatAttributes (formatQ, parseNumber)));
        group->addChild (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bandId (b, kSlope), 1 },
                                                                       prefix + "Slope", slopeNames(), 0));
        layout.add (std::move (group));
    }

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kOutputGain, 1 }, "Output Gain", juce::NormalisableRange<float> (-18.0f, 18.0f, 0.01f), 0.0f,
        floatAttributes (formatGain, parseNumber).withLabel ("dB")));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kPhaseMode, 1 }, "Phase Mode",
                                                              phaseModeNames(), 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kAnalyzerMode, 1 }, "Analyzer",
                                                              analyzerModeNames(), 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kDisplayRange, 1 }, "Display Range",
                                                              displayRangeNames(), 1));
    return layout;
}

//==================================================================================================
BandParams BandRefs::read() const noexcept
{
    BandParams p;
    p.used = used->get();
    p.enabled = enabled->get();
    p.type = (FilterType) std::clamp (type->getIndex(), 0, kNumFilterTypes - 1);
    p.freq = freq->get();
    p.gainDb = gain->get();
    p.q = q->get();
    p.slopeDb = kSlopes[(size_t) std::clamp (slope->getIndex(), 0, (int) kSlopes.size() - 1)];
    return p;
}

std::array<juce::RangedAudioParameter*, 7> BandRefs::all() const noexcept
{
    return { used, enabled, type, freq, gain, q, slope };
}

Refs::Refs (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&state] (const juce::String& id) { return state.getParameter (id); };

    for (int b = 0; b < kMaxBands; ++b)
    {
        auto& r = bands[(size_t) b];
        r.used = dynamic_cast<juce::AudioParameterBool*> (get (bandId (b, kUsed)));
        r.enabled = dynamic_cast<juce::AudioParameterBool*> (get (bandId (b, kEnabled)));
        r.type = dynamic_cast<juce::AudioParameterChoice*> (get (bandId (b, kType)));
        r.freq = dynamic_cast<juce::AudioParameterFloat*> (get (bandId (b, kFreq)));
        r.gain = dynamic_cast<juce::AudioParameterFloat*> (get (bandId (b, kGain)));
        r.q = dynamic_cast<juce::AudioParameterFloat*> (get (bandId (b, kQ)));
        r.slope = dynamic_cast<juce::AudioParameterChoice*> (get (bandId (b, kSlope)));

        for ([[maybe_unused]] auto* p : r.all())
            jassert (p != nullptr);
    }

    outputGain = dynamic_cast<juce::AudioParameterFloat*> (get (kOutputGain));
    phaseMode = dynamic_cast<juce::AudioParameterChoice*> (get (kPhaseMode));
    analyzerMode = dynamic_cast<juce::AudioParameterChoice*> (get (kAnalyzerMode));
    displayRange = dynamic_cast<juce::AudioParameterChoice*> (get (kDisplayRange));
    jassert (outputGain != nullptr && phaseMode != nullptr && analyzerMode != nullptr && displayRange != nullptr);
}

EqSnapshot Refs::readEq() const noexcept
{
    EqSnapshot eq;

    for (size_t b = 0; b < bands.size(); ++b)
        eq[b] = bands[b].read();

    return eq;
}

PhaseMode Refs::getPhaseMode() const noexcept
{
    return (PhaseMode) std::clamp (phaseMode->getIndex(), 0, 2);
}

AnalyzerMode Refs::getAnalyzerMode() const noexcept
{
    return (AnalyzerMode) std::clamp (analyzerMode->getIndex(), 0, 2);
}

int Refs::getDisplayRangeDb() const noexcept
{
    return kDisplayRanges[(size_t) std::clamp (displayRange->getIndex(), 0, (int) kDisplayRanges.size() - 1)];
}

void setValue (juce::RangedAudioParameter& param, float denormalisedValue)
{
    const float normalised = param.convertTo0to1 (denormalisedValue);

    if (std::abs (normalised - param.getValue()) < 1.0e-7f)
        return;

    param.beginChangeGesture();
    param.setValueNotifyingHost (normalised);
    param.endChangeGesture();
}

//==================================================================================================
int countUsedBands (const Refs& refs) noexcept
{
    int n = 0;

    for (const auto& b : refs.bands)
        n += b.used->get() ? 1 : 0;

    return n;
}

int firstFreeBand (const Refs& refs) noexcept
{
    for (int b = 0; b < kMaxBands; ++b)
        if (! refs.bands[(size_t) b].used->get())
            return b;

    return -1;
}

static int slopeIndexFor (int slopeDb) noexcept
{
    for (size_t i = 0; i < kSlopes.size(); ++i)
        if (kSlopes[i] == slopeDb)
            return (int) i;

    return 0;
}

void writeBand (const Refs& refs, int band, const BandParams& p)
{
    const auto& r = refs.bands[(size_t) band];
    setValue (*r.type, (float) (int) p.type);
    setValue (*r.freq, (float) std::clamp (p.freq, kMinFreq, kMaxFreq));
    setValue (*r.gain, (float) std::clamp (p.gainDb, kMinGain, kMaxGain));
    setValue (*r.q, (float) std::clamp (p.q, kMinQ, kMaxQ));
    setValue (*r.slope, (float) slopeIndexFor (p.slopeDb));
    setValue (*r.enabled, p.enabled ? 1.0f : 0.0f);
    setValue (*r.used, p.used ? 1.0f : 0.0f); // last: the band appears with every value in place
}

int addBand (const Refs& refs, FilterType type, double freq, double gainDb)
{
    const int band = firstFreeBand (refs);

    if (band < 0)
        return -1;

    BandParams p;
    p.used = true;
    p.enabled = true;
    p.type = type;
    p.freq = freq;
    p.gainDb = typeUsesGain (type) ? gainDb : 0.0;
    p.q = defaultQFor (type);
    p.slopeDb = 12;
    writeBand (refs, band, p);
    return band;
}

void deleteBand (const Refs& refs, int band)
{
    if (band >= 0 && band < kMaxBands)
        setValue (*refs.bands[(size_t) band].used, 0.0f);
}

int duplicateBand (const Refs& refs, int band)
{
    if (band < 0 || band >= kMaxBands)
        return -1;

    const int target = firstFreeBand (refs);

    if (target < 0)
        return -1;

    auto p = refs.bands[(size_t) band].read();
    const double up = p.freq * std::pow (2.0, 1.0 / 3.0);
    p.freq = up <= kMaxFreq ? up : p.freq / std::pow (2.0, 1.0 / 3.0);
    p.used = true;
    writeBand (refs, target, p);
    return target;
}

void resetBand (const Refs& refs, int band)
{
    if (band < 0 || band >= kMaxBands)
        return;

    auto p = refs.bands[(size_t) band].read();
    p.gainDb = 0.0;
    p.q = defaultQFor (p.type);
    p.slopeDb = 12;
    p.enabled = true;
    writeBand (refs, band, p);
}

void setBandType (const Refs& refs, int band, FilterType type)
{
    if (band < 0 || band >= kMaxBands)
        return;

    const auto& r = refs.bands[(size_t) band];
    const auto old = r.read();

    if (std::abs (old.q - defaultQFor (old.type)) < 0.005)
        setValue (*r.q, (float) defaultQFor (type));

    setValue (*r.type, (float) (int) type);
}

void resetAll (const Refs& refs)
{
    for (const auto& b : refs.bands)
        for (auto* p : b.all())
            setValue (*p, p->convertFrom0to1 (p->getDefaultValue()));

    setValue (*refs.outputGain, 0.0f);
}
} // namespace katachi::params
