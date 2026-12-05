// NOVANTUNO - parametri della DAW costruiti dalla tabella di Patch.h
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Patch.h"

namespace n91
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// legge tutti i valori dal thread audio (solo letture atomiche)
class ParamReader
{
public:
    explicit ParamReader (juce::AudioProcessorValueTreeState&);
    void read (Values&) const noexcept;
private:
    std::array<std::atomic<float>*, COUNT> ptr {};
};

// scrive un suono intero nei parametri (thread dei messaggi: avvisa la DAW)
void applyValues (juce::AudioProcessorValueTreeState&, const Values&);
}
