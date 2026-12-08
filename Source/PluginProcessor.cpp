#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"
#include "FactoryImprints.h"

// lavoro dell'IMITATOR: analisi e ricerca fuori dal thread dei messaggi e da quello audio
class NovantunoProcessor::ImitationJob : public juce::Thread
{
public:
    ImitationJob (NovantunoProcessor& p, std::vector<n91::Sound> s) : juce::Thread ("NOVANTUNO IMITATOR"), owner (p), sounds (std::move (s)) {}
    void run() override
    {
        // due core restano liberi per l'audio della DAW
        const int threads = juce::jmax (1, juce::SystemStats::getNumCpus() - 2);
        auto r = n91::imitate (sounds, owner.imitationProgress, 25.0, threads);
        if (threadShouldExit() || owner.imitationProgress.cancel) return;
        owner.result = std::move (r);
        owner.resultReady = true;
    }
private:
    NovantunoProcessor& owner;
    std::vector<n91::Sound> sounds;
};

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

NovantunoProcessor::~NovantunoProcessor() { cancelImitation(); }

bool NovantunoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NovantunoProcessor::prepareToPlay (double sampleRate, int)
{
    hostRate = sampleRate;
    engine.prepare (sampleRate);
    scena.prepare (sampleRate);
    scenaEvents.reserve (512);
    merged.ensureSize (8192);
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
    engine.setImprint (imprint.load());
    if (panicRequested.exchange (false))
    {
        scenaEvents.clear();
        scena.stop (scenaEvents, 0);     // gli eventi si buttano: il PANIC spegne gia' tutto
        scenaPlay = false;
        engine.panic(); limiter.reset();
    }

    // posizione della DAW
    double bpm = 0, ppq = 0;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue() && bpm > 0;
        }
    hostIsPlaying = playing;
    hostTempo = (float) bpm;

    // SCENA: con TRASPONE i tasti scelgono la tonica (e avviano la scena) invece di suonare
    merged.clear();
    const bool scenaOn = values[n91::SCMODE] > .5f;
    const bool transpose = scenaOn && values[n91::SCKEYS] < .5f;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (transpose && (m.isNoteOn() || m.isNoteOff()))
        {
            if (m.isNoteOn()) { scena.setKeyRoot (m.getNoteNumber()); scenaPlay = true; }
            continue;
        }
        merged.addEvent (m, meta.samplePosition);
    }
    scenaEvents.clear();
    scena.process (n, values, bpm, ppq, playing, scenaPlay || playing, scenaEvents);
    for (auto& e : scenaEvents)
        merged.addEvent (e.vel > 0 ? juce::MidiMessage::noteOn (1, e.note, e.vel) : juce::MidiMessage::noteOff (1, e.note), e.offset);
    engine.setBreath (scena.breath());

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    int done = 0;
    auto renderTo = [&] (int until)
    {
        if (until > done) { engine.render (L + done, R + done, until - done); done = until; }
    };
    for (const auto meta : merged)
    {
        renderTo (juce::jlimit (0, n, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isSustainPedalOn()) engine.sustain (true);
        else if (m.isSustainPedalOff()) engine.sustain (false);
        else if (m.isChannelPressure()) engine.aftertouch ((float) m.getChannelPressureValue() / 127.f);
        else if (m.isAllSoundOff() || m.isResetAllControllers()) { engine.panic(); scenaPlay = false; }
        else if (m.isAllNotesOff()) engine.allNotesOff();
        else if (m.isController() && m.getControllerNumber() == 1) engine.modWheel ((float) m.getControllerValue() / 127.f);
        else if (m.isProgramChange()) { pendingProgram = m.getProgramChangeNumber(); triggerAsyncUpdate(); }
    }
    renderTo (n);
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (auditionOn) renderAudition (buffer, n);

    limiter.process (L, R, n);
    limiterGain = limiter.reduction();
    outputPeak = juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n));
    voicesPlaying = engine.activeVoices();
    lastVelocity = engine.lastVelocity;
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
    customLabel.clear();
    if (ps[(size_t) index].imprint >= 0)
    {
        imprint = &n91::factoryImprints()[(size_t) ps[(size_t) index].imprint];
        imprintIsUser = false;
    }
    n91::applyValues (state, n91::presetValues (ps[(size_t) index]));
    if (onProgramChanged) onProgramChanged();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void NovantunoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = state.copyState();
    st.setProperty ("program", currentProgram, nullptr);
    st.setProperty ("label", customLabel, nullptr);
    st.setProperty ("scenaRoot", scena.getKeyRoot(), nullptr);
    st.removeChild (st.getChildWithName ("MIDIMAP"), nullptr);
    st.appendChild (midiMap.toValueTree(), nullptr);
    // impronta: quella dell'utente va salvata intera, quella di fabbrica basta il numero
    st.removeChild (st.getChildWithName ("IMPRINT"), nullptr);
    if (auto t = imprintTree(); t.isValid()) st.appendChild (t, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}

void NovantunoProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (state.state.getType())) return;
    auto st = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) st.getProperty ("program", 0));
    customLabel = st.getProperty ("label", "").toString();
    st.removeProperty ("label", nullptr);
    scena.setKeyRoot (juce::jlimit (12, 108, (int) st.getProperty ("scenaRoot", 50)));
    st.removeProperty ("scenaRoot", nullptr);
    if (auto mm = st.getChildWithName ("MIDIMAP"); mm.isValid())
    {
        midiMap.fromValueTree (mm);
        st.removeChild (mm, nullptr);
    }
    if (auto t = st.getChildWithName ("IMPRINT"); t.isValid())
    {
        restoreImprint (t);
        st.removeChild (t, nullptr);
    }
    state.replaceState (st);
    if (onProgramChanged) onProgramChanged();
}

juce::ValueTree NovantunoProcessor::imprintTree() const
{
    auto* im = imprint.load();
    if (im == nullptr) return {};
    juce::ValueTree t ("IMPRINT");
    if (imprintIsUser)
        t.setProperty ("data", juce::MemoryBlock (im, sizeof (n91::Imprint)).toBase64Encoding(), nullptr);
    else
        for (size_t i = 0; i < n91::factoryImprints().size(); ++i)
            if (&n91::factoryImprints()[i] == im) t.setProperty ("factory", (int) i, nullptr);
    return t;
}

void NovantunoProcessor::restoreImprint (const juce::ValueTree& t)
{
    juce::MemoryBlock mb;
    if (t.hasProperty ("data") && mb.fromBase64Encoding (t.getProperty ("data").toString()) && mb.getSize() == sizeof (n91::Imprint))
    {
        n91::Imprint im;
        std::memcpy (&im, mb.getData(), sizeof im);
        if (im.valid()) setUserImprint (im);
    }
    else if (t.hasProperty ("factory"))
    {
        const int i = t.getProperty ("factory");
        if (i >= 0 && i < (int) n91::factoryImprints().size()) { imprint = &n91::factoryImprints()[(size_t) i]; imprintIsUser = false; }
    }
}

// ================================================================================================ preset dell'utente
juce::File NovantunoProcessor::userPresetFolder()
{
   #if JUCE_MAC
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support");
   #else
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #endif
    return base.getChildFile ("MBStudio91").getChildFile ("NOVANTUNO").getChildFile ("Preset");
}

juce::Array<juce::File> NovantunoProcessor::userPresets() const
{
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.n91");
    files.sort();
    return files;
}

juce::String NovantunoProcessor::saveUserPreset (const juce::String& rawName)
{
    // nome del file: solo lettere, cifre, spazi, punto, trattino e trattino basso
    juce::String name;
    for (auto c : rawName.trim())
        if (juce::CharacterFunctions::isLetterOrDigit (c) || c == ' ' || c == '-' || c == '_' || c == '.') name << juce::String::charToString (c);
    name = name.trim();
    if (name.isEmpty()) return juce::String::fromUTF8 ("SCRIVI UN NOME");
    auto folder = userPresetFolder();
    if (! folder.createDirectory()) return juce::String::fromUTF8 ("NON RIESCO A CREARE LA CARTELLA DEI PRESET");
    juce::ValueTree p ("NOVANTUNO_PRESET");
    p.setProperty ("version", 1, nullptr);
    p.setProperty ("name", name, nullptr);
    p.setProperty ("scenaRoot", scena.getKeyRoot(), nullptr);
    auto params = state.copyState();
    params.removeChild (params.getChildWithName ("MIDIMAP"), nullptr);
    params.removeChild (params.getChildWithName ("IMPRINT"), nullptr);
    p.appendChild (params, nullptr);
    if (auto t = imprintTree(); t.isValid()) p.appendChild (t, nullptr);
    auto xml = p.createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + ".n91"))) return juce::String::fromUTF8 ("SALVATAGGIO NON RIUSCITO");
    customLabel = mbstudio::ui::upper (name);
    if (onProgramChanged) onProgramChanged();
    return {};
}

bool NovantunoProcessor::loadUserPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("NOVANTUNO_PRESET")) return false;
    auto p = juce::ValueTree::fromXml (*xml);
    auto params = p.getChildWithName (state.state.getType());
    if (! params.isValid()) return false;
    // prima i valori iniziali: un preset di una versione vecchia non lascia parametri nuovi a meta'
    n91::applyValues (state, n91::defaultValues());
    params = params.createCopy();
    params.removeChild (params.getChildWithName ("MIDIMAP"), nullptr);
    if (auto mm = state.state.getChildWithName ("MIDIMAP"); mm.isValid()) params.appendChild (mm.createCopy(), nullptr);
    state.replaceState (params);
    if (auto t = p.getChildWithName ("IMPRINT"); t.isValid()) restoreImprint (t);
    scena.setKeyRoot (juce::jlimit (12, 108, (int) p.getProperty ("scenaRoot", 50)));
    customLabel = mbstudio::ui::upper (p.getProperty ("name", f.getFileNameWithoutExtension()).toString());
    if (onProgramChanged) onProgramChanged();
    return true;
}

// ================================================================================================ IMITATOR
void NovantunoProcessor::setUserImprint (const n91::Imprint& im)
{
    userImprints.push_back (std::make_unique<n91::Imprint> (im));
    imprint = userImprints.back().get();
    imprintIsUser = true;
}

juce::String NovantunoProcessor::imprintName() const
{
    if (auto* im = imprint.load()) return juce::String::fromUTF8 (im->name);
    return {};
}

juce::String NovantunoProcessor::loadSounds (const juce::Array<juce::File>& files)
{
    if (isImitating()) return "IMITATOR AL LAVORO";
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    juce::String err;
    for (auto& f : files)
    {
        if (loaded.size() >= 3) { err = "AL MASSIMO 3 SUONI"; break; }
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr) { err = mbstudio::ui::upper (f.getFileName()) + ": FORMATO NON LETTO"; continue; }
        const int len = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 10.0));
        juce::AudioBuffer<float> b ((int) std::min (2u, r->numChannels), len);
        r->read (&b, 0, len, 0, true, b.getNumChannels() > 1);
        LoadedSound ls;
        ls.name = f.getFileNameWithoutExtension();
        ls.sound.name = ls.name.toStdString();
        ls.sound.sr = r->sampleRate;
        ls.sound.L.assign (b.getReadPointer (0), b.getReadPointer (0) + len);
        if (b.getNumChannels() > 1) ls.sound.R.assign (b.getReadPointer (1), b.getReadPointer (1) + len);
        loaded.push_back (std::move (ls));
    }
    // ascolto: le registrazioni una dopo l'altra, mono, con mezzo secondo di pausa
    {
        const juce::SpinLock::ScopedLockType sl (auditionLock);
        auditionOn = false;
        auditionData.clear();
        auditionRate = loaded.empty() ? 48000.0 : loaded.front().sound.sr;
        for (auto& l : loaded)
        {
            const double ratio = auditionRate / l.sound.sr;
            const size_t n = (size_t) ((double) l.sound.L.size() * ratio);
            for (size_t i = 0; i < n; ++i)
            {
                const size_t j = std::min (l.sound.L.size() - 1, (size_t) ((double) i / ratio));
                auditionData.push_back (l.sound.R.empty() ? l.sound.L[j] : .5f * (l.sound.L[j] + l.sound.R[j]));
            }
            auditionData.insert (auditionData.end(), (size_t) (auditionRate * .5), 0.f);
        }
    }
    resultReady = false;
    return err;
}

void NovantunoProcessor::clearSounds()
{
    if (isImitating()) return;
    loaded.clear();
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    auditionOn = false;
    auditionData.clear();
    resultReady = false;
}

bool NovantunoProcessor::startImitation()
{
    if (loaded.empty() || isImitating()) return false;
    std::vector<n91::Sound> s;
    for (auto& l : loaded) s.push_back (l.sound);
    resultReady = false;
    imitationProgress.cancel = false;
    imitationProgress.fraction = 0;
    imitationProgress.stage = 0;
    imitationProgress.best = 0;
    job = std::make_unique<ImitationJob> (*this, std::move (s));
    job->startThread (juce::Thread::Priority::low);
    return true;
}

void NovantunoProcessor::cancelImitation()
{
    imitationProgress.cancel = true;
    if (job != nullptr) job->stopThread (30000);
    job.reset();
}

bool NovantunoProcessor::isImitating() const { return job != nullptr && job->isThreadRunning(); }

void NovantunoProcessor::applyImitation (bool spectrum)
{
    if (! resultReady) return;
    setUserImprint (result.imprint);
    n91::applyValues (state, spectrum ? result.spectrumPatch : result.synthPatch);
    customLabel = juce::String::fromUTF8 ("IMITATO: ") + mbstudio::ui::upper (juce::String::fromUTF8 (result.imprint.name)) + (spectrum ? " (SPECTRUM)" : " (SYNTH)");
    if (onProgramChanged) onProgramChanged();
}

void NovantunoProcessor::toggleAudition()
{
    const juce::SpinLock::ScopedLockType sl (auditionLock);
    if (auditionOn) { auditionOn = false; return; }
    if (auditionData.empty()) return;
    auditionPos = 0;
    auditionOn = true;
}

void NovantunoProcessor::renderAudition (juce::AudioBuffer<float>& buffer, int n)
{
    const juce::SpinLock::ScopedTryLockType sl (auditionLock);
    if (! sl.isLocked() || auditionData.empty()) return;
    const double step = auditionRate / hostRate;
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        const size_t a = (size_t) auditionPos;
        if (a + 1 >= auditionData.size()) { auditionOn = false; break; }
        const float f = (float) (auditionPos - (double) a);
        const float v = auditionData[a] + (auditionData[a + 1] - auditionData[a]) * f;
        L[i] += v; R[i] += v;
        auditionPos += step;
    }
}

juce::AudioProcessorEditor* NovantunoProcessor::createEditor() { return new NovantunoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NovantunoProcessor(); }
