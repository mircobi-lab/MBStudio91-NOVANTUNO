// MBStudio91 NOVANTUNO - pannello in stile hardware MBStudio91
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"
#include "MBStudioAccess.h"
#include "MBStudioMidi.h"
#include "ImitatorPanel.h"
#include "ScenaPanel.h"

class NovantunoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NovantunoEditor (NovantunoProcessor&);
    ~NovantunoEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void openImitator() { showOverlay (1); }
    void openScena() { showOverlay (2); }

private:
    struct Ctrl
    {
        juce::String id, label;
        bool combo = false;
        juce::Slider slider;
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
        juce::Component& comp() { return combo ? (juce::Component&) box : (juce::Component&) slider; }
    };
    struct Section
    {
        juce::String title;
        std::vector<Ctrl*> ctrls;
        int chart = 0;               // 1 schema dell'algoritmo FM, 2 curva del TOCCO
        juce::Rectangle<int> bounds, chartArea;
        float units() const;
    };

    void timerCallback() override;
    void refreshPresetBox();
    void askPresetName();
    static constexpr int userBase = 1000, saveId = 9001, folderId = 9002;     // voci del menu dei preset
    Section& section (int row, const juce::String& title);
    void add (Section&, const char* id, const char* label);
    void paintAlgorithm (juce::Graphics&, juce::Rectangle<float>) const;
    void paintTouch (juce::Graphics&, juce::Rectangle<float>) const;

    NovantunoProcessor& proc;
    mbstudio::ui::HardwareLookAndFeel lnf;

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, panicButton { "PANIC" }, imitatorButton { "IMITATOR" }, scenaButton { "SCENA" };
    ImitatorPanel imitator;
    ScenaPanel scenaPanel;
    void showOverlay (int which);     // 0 nessuna, 1 IMITATOR, 2 SCENA
    juce::OwnedArray<Ctrl> ctrls;
    std::vector<Section> rows[5];
    juce::MidiKeyboardComponent keyboard;
    mbstudio::midi::MidiControls midiButtons;
    mbstudio::midi::MidiLearnOverlay midiOverlay;

    juce::Rectangle<int> header;
    int panicFlash = 0, lastVoices = -1, lastAlg = -1;
    float lastLimit = 1.f, lastPeak = 0.f, lastVel = 0.f, lastCurve = -1.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NovantunoEditor)
};
