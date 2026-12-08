#include "Params.h"

namespace n91
{
namespace
{
juce::String format (const ParamDef& d, float v)
{
    using juce::String;
    const String u (d.unit);
    if (u == "hz")
    {
        if (v >= 1000.f) return String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz";
        if (v < 10.f) return String (v, v < 1.f ? 2 : 1) + " Hz";
        return String (juce::roundToInt (v)) + " Hz";
    }
    if (u == "s")
    {
        if (d.index == GLIDE && v < .001f) return "OFF";
        return v < 1.f ? String (juce::roundToInt (v * 1000.f)) + " ms" : String (v, 2) + " s";
    }
    if (u == "%")
    {
        if (d.lo < 0) return (v > 0 ? "+" : "") + String (juce::roundToInt (v * 100.f)) + "%";
        return String (juce::roundToInt (v * 100.f)) + "%";
    }
    if (u == "ct") return (v > 0 ? "+" : "") + String (juce::roundToInt (v)) + " ct";
    if (u == "st") return (v > 0 && d.lo < 0 ? "+" : "") + String (juce::roundToInt (v)) + " st";
    if (u == "oct") return (v > 0 ? "+" : "") + String (juce::roundToInt (v));
    if (u == "bpm") return String (juce::roundToInt (v)) + " BPM";
    if (u == "x") return String (v, 2) + "x";
    if (u == "w")
    {
        if (v < .12f) return "TRI";
        if (v < .22f) return "TRI-SAW";
        if (v < .45f) return "SAW";
        if (v < .55f) return "SAW-SQR";
        if (v < .78f) return "SQR";
        return "PULSE";
    }
    return String (juce::roundToInt (v));
}
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& d : paramDefs())
    {
        const ParameterID id { d.id, 1 };
        switch (d.kind)
        {
            case Kind::flt:
            {
                NormalisableRange<float> r (d.lo, d.hi);
                if (d.centre > 0) r.setSkewForCentre (d.centre);
                const auto def = d;
                auto attr = AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([def] (float v, int) { return format (def, v); })
                    .withValueFromStringFunction ([def] (const String& t)
                    {
                        float v = t.retainCharacters ("-0123456789.").getFloatValue();
                        const String u (def.unit);
                        if (u == "%") v /= 100.f;
                        if (u == "hz" && t.containsIgnoreCase ("k")) v *= 1000.f;
                        if (u == "s" && t.containsIgnoreCase ("ms")) v /= 1000.f;
                        return v;
                    });
                l.add (std::make_unique<AudioParameterFloat> (id, d.name, r, d.def, attr));
                break;
            }
            case Kind::integer:
            {
                const auto def = d;
                auto attr = AudioParameterIntAttributes()
                    .withStringFromValueFunction ([def] (int v, int) { return format (def, (float) v); });
                l.add (std::make_unique<AudioParameterInt> (id, d.name, (int) d.lo, (int) d.hi, (int) d.def, attr));
                break;
            }
            case Kind::choice:
                l.add (std::make_unique<AudioParameterChoice> (id, d.name, StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
                break;
        }
    }
    return l;
}

ParamReader::ParamReader (juce::AudioProcessorValueTreeState& s)
{
    for (const auto& d : paramDefs()) ptr[(size_t) d.index] = s.getRawParameterValue (d.id);
}

void ParamReader::read (Values& v) const noexcept
{
    for (size_t i = 0; i < (size_t) COUNT; ++i) v[i] = ptr[i]->load (std::memory_order_relaxed);
}

void applyValues (juce::AudioProcessorValueTreeState& s, const Values& v)
{
    for (const auto& d : paramDefs())
        if (auto* p = s.getParameter (d.id))
            p->setValueNotifyingHost (p->convertTo0to1 (v[(size_t) d.index]));
}
}
