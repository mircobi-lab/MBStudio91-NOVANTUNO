#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

NovantunoProcessor::NovantunoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "NOVANTUNO", n91::createLayout()),
      midiMap (*this, "NOVANTUNO"),
      reader (state)
{
    // banchi per i profili dei controller: A manopole principali, B seconda riga, C fader, D extra
    midiMap.setBanks ({ juce::StringArray { "cut", "res", "fenv", "calore", "mfm", "o1w", "o2w", "spazio" },
                        juce::StringArray { "aa", "ad", "as", "ar", "fa", "fd", "fs", "fr" },
                        juce::StringArray { "mvco1", "mvco2", "msub", "mnoise", "lrate", "lcut", "udet", "volume" },
                        juce::StringArray { "l1", "l2", "l3", "l4", "fmfb", "deriva", "hpf", "glide" } });
    setCurrentProgram (0);
}

bool NovantunoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NovantunoProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    limiter.prepare (sampleRate);
    setLatencySamples (limiter.latency());
    keyboardState.reset();
}

void NovantunoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    midiMap.process (midi);
    reader.read (values);
    engine.setValues (values);
    if (panicRequested.exchange (false)) { engine.panic(); limiter.reset(); }

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    int done = 0;
    auto renderTo = [&] (int until)
    {
        if (until > done) { engine.render (L + done, R + done, until - done); done = until; }
    };
    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, n, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isSustainPedalOn()) engine.sustain (true);
        else if (m.isSustainPedalOff()) engine.sustain (false);
        else if (m.isChannelPressure()) engine.aftertouch ((float) m.getChannelPressureValue() / 127.f);
        else if (m.isAllSoundOff() || m.isResetAllControllers()) engine.panic();
        else if (m.isAllNotesOff()) engine.allNotesOff();
        else if (m.isController() && m.getControllerNumber() == 1) engine.modWheel ((float) m.getControllerValue() / 127.f);
        else if (m.isProgramChange()) { pendingProgram = m.getProgramChangeNumber(); triggerAsyncUpdate(); }
    }
    renderTo (n);
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    limiter.process (L, R, n);
    limiterGain = limiter.reduction();
    outputPeak = juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n));
    voicesPlaying = engine.activeVoices();
}

void NovantunoProcessor::handleAsyncUpdate()
{
    const int p = pendingProgram.exchange (-1);
    if (p >= 0 && p < getNumPrograms()) setCurrentProgram (p);
}

int NovantunoProcessor::getNumPrograms() { return (int) n91::factoryPresets().size(); }

const juce::String NovantunoProcessor::getProgramName (int index)
{
    const auto& ps = n91::factoryPresets();
    if (index < 0 || index >= (int) ps.size()) return {};
    return juce::String::fromUTF8 (ps[(size_t) index].name);
}

void NovantunoProcessor::setCurrentProgram (int index)
{
    const auto& ps = n91::factoryPresets();
    if (index < 0 || index >= (int) ps.size()) return;
    currentProgram = index;
    n91::applyValues (state, n91::presetValues (ps[(size_t) index]));
    if (onProgramChanged) onProgramChanged();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void NovantunoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = state.copyState();
    st.setProperty ("program", currentProgram, nullptr);
    st.removeChild (st.getChildWithName ("MIDIMAP"), nullptr);
    st.appendChild (midiMap.toValueTree(), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void NovantunoProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (state.state.getType())) return;
    auto st = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) st.getProperty ("program", 0));
    if (auto mm = st.getChildWithName ("MIDIMAP"); mm.isValid())
    {
        midiMap.fromValueTree (mm);
        st.removeChild (mm, nullptr);
    }
    state.replaceState (st);
    if (onProgramChanged) onProgramChanged();
}

juce::AudioProcessorEditor* NovantunoProcessor::createEditor() { return new NovantunoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NovantunoProcessor(); }
