// NOVANTUNO - finestra dell'IMITATOR, sopra le sezioni del pannello
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"

class ImitatorPanel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit ImitatorPanel (NovantunoProcessor&);
    ~ImitatorPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

private:
    void timerCallback() override;
    void addFiles (const juce::Array<juce::File>&);
    void paintPartials (juce::Graphics&, juce::Rectangle<float>);
    void paintResult (juce::Graphics&, juce::Rectangle<float>, const juce::String& title, float sim, bool best, const juce::String& note);

    NovantunoProcessor& proc;
    juce::TextButton loadButton { "CARICA SUONI" }, clearButton { "SVUOTA" }, listenButton { "ASCOLTA ORIGINALE" },
                     imitateButton { "IMITA" }, cancelButton { "ANNULLA" }, closeButton { "CHIUDI" },
                     applySpectrum { "APPLICA SPECTRUM" }, applySynth { "APPLICA SYNTH" };
    mbstudio::ui::LedMeter meter { 24, mbstudio::ui::colours::ledAmber };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> filesArea, chartArea, specArea, synthArea, progressArea, textArea;
    juce::String message;
    bool dragOver = false, wasRunning = false;
    int lastStage = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImitatorPanel)
};
