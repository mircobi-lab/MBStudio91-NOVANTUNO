// MBStudio91 NOVANTUNO - processore audio
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Params.h"
#include "Limiter.h"
#include "MBStudioMidi.h"
#include "Imitator.h"
#include "Scena.h"

class NovantunoProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    NovantunoProcessor();
    ~NovantunoProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "NOVANTUNO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void requestPanic() noexcept { panicRequested = true; }

    // ---- IMITATOR (tutto sul thread dei messaggi, il calcolo su un thread a parte)
    struct LoadedSound { juce::String name; n91::Sound sound; };
    juce::String loadSounds (const juce::Array<juce::File>&);      // vuota se tutto bene
    const std::vector<LoadedSound>& getLoadedSounds() const { return loaded; }
    void clearSounds();
    bool startImitation();
    void cancelImitation();
    bool isImitating() const;
    n91::Progress imitationProgress;
    const n91::ImitateResult* imitationResult() const { return resultReady ? &result : nullptr; }
    void applyImitation (bool spectrum);
    void toggleAudition();                                          // ascolta le registrazioni caricate
    bool isAuditioning() const { return auditionOn.load(); }
    const n91::Imprint* currentImprint() const { return imprint.load(); }
    juce::String imprintName() const;
    juce::String customLabel;     // nome mostrato al posto del preset (imitazione o preset dell'utente)

    // ---- preset dell'utente: file .n91 nella cartella MBStudio91/NOVANTUNO/Preset
    static juce::File userPresetFolder();
    juce::Array<juce::File> userPresets() const;
    juce::String saveUserPreset (const juce::String& name);     // vuota se tutto bene, altrimenti il problema
    bool loadUserPreset (const juce::File&);

    // ---- SCENA
    n91::Scena scena;
    std::atomic<bool> scenaPlay { false };     // PLAY del pannello (oppure la DAW in riproduzione)
    std::atomic<bool> hostIsPlaying { false };
    std::atomic<float> hostTempo { 0.f };     // nome mostrato al posto del preset dopo un'imitazione

    juce::AudioProcessorValueTreeState state;
    mbstudio::midi::MidiMapper midiMap;               // MIDI Learn e profili controller
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> voicesPlaying { 0 };
    std::atomic<float> limiterGain { 1.f };            // 1 = il limitatore non interviene
    std::atomic<float> outputPeak { 0.f };
    std::atomic<float> lastVelocity { 0.f };           // dinamica dell'ultima nota, dopo la curva del TOCCO
    std::function<void()> onProgramChanged;

private:
    void handleAsyncUpdate() override;
    void setUserImprint (const n91::Imprint&);
    juce::ValueTree imprintTree() const;
    void restoreImprint (const juce::ValueTree&);
    void renderAudition (juce::AudioBuffer<float>&, int n);

    class ImitationJob;
    std::unique_ptr<ImitationJob> job;
    std::vector<LoadedSound> loaded;
    n91::ImitateResult result;
    std::atomic<bool> resultReady { false };

    // impronta in uso: di fabbrica (statica) o dell'utente (in userImprints, mai liberata mentre il plugin vive)
    std::atomic<const n91::Imprint*> imprint { nullptr };
    std::vector<std::unique_ptr<n91::Imprint>> userImprints;
    bool imprintIsUser = false;

    // ascolto delle registrazioni: una dopo l'altra, ricampionate alla frequenza dell'host
    juce::SpinLock auditionLock;
    std::vector<float> auditionData;
    double auditionRate = 48000, hostRate = 48000, auditionPos = 0;
    std::atomic<bool> auditionOn { false };

    n91::ParamReader reader;
    n91::Values values = n91::defaultValues();
    n91::Engine engine;
    std::vector<n91::ScenaEvent> scenaEvents;
    juce::MidiBuffer merged;
    otto::Limiter limiter;
    int currentProgram = 0;
    std::atomic<bool> panicRequested { false };
    std::atomic<int> pendingProgram { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NovantunoProcessor)
};
