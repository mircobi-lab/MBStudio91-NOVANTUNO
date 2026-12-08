// NOVANTUNO - finestra della SCENA (drone e sequenza), sopra le sezioni del pannello
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"

class ScenaPanel : public juce::Component, private juce::Timer
{
public:
    explicit ScenaPanel (NovantunoProcessor&);
    ~ScenaPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;

private:
    struct K
    {
        juce::String id, label;
        bool combo = false;
        juce::Slider slider;
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
        juce::Component& comp() { return combo ? (juce::Component&) box : (juce::Component&) slider; }
    };
    K* add (const char* id, const char* label);
    void timerCallback() override;
    void placeRow (std::vector<K*>& row, juce::Rectangle<int> area);
    void paintLabels (juce::Graphics&, std::vector<K*>&);
    void paintChord (juce::Graphics&, juce::Rectangle<float>);
    void paintSteps (juce::Graphics&, juce::Rectangle<float>);

    NovantunoProcessor& proc;
    juce::OwnedArray<K> knobs;
    std::vector<K*> top, drone, seq;
    juce::TextButton playButton { "PLAY" }, newButton { "NUOVA" }, closeButton { "CHIUDI" };
    juce::Rectangle<int> topArea, infoArea, droneArea, chordArea, seqArea, stepArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScenaPanel)
};
