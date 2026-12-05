// MBStudio91 NOVANTUNO - processore audio
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Params.h"
#include "Limiter.h"
#include "MBStudioMidi.h"

class NovantunoProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    NovantunoProcessor();
    ~NovantunoProcessor() override = default;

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

    juce::AudioProcessorValueTreeState state;
    mbstudio::midi::MidiMapper midiMap;               // MIDI Learn e profili controller
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> voicesPlaying { 0 };
    std::atomic<float> limiterGain { 1.f };            // 1 = il limitatore non interviene
    std::atomic<float> outputPeak { 0.f };
    std::function<void()> onProgramChanged;

private:
    void handleAsyncUpdate() override;

    n91::ParamReader reader;
    n91::Values values = n91::defaultValues();
    n91::Engine engine;
    otto::Limiter limiter;
    int currentProgram = 0;
    std::atomic<bool> panicRequested { false };
    std::atomic<int> pendingProgram { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NovantunoProcessor)
};
