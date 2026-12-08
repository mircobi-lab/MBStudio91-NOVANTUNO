#include <cstdio>
/*  Applicazione Standalone di NOVANTUNO con lo stile MBStudio anche per finestra, menu e dialoghi.
    - al primo avvio abilita tutti gli ingressi MIDI collegati (tastiere e controller);
    - argomenti di prova: --program N  --shot FILE.png  (salva un'immagine del pannello ed esce)        */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

class NovantunoStandaloneApp final : public juce::JUCEApplication
{
public:
    NovantunoStandaloneApp()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = juce::CharPointer_UTF8 (JucePlugin_Name);
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        o.folderName = "~/.config";
       #endif
        appProperties.setStorageParameters (o);
    }

    const juce::String getApplicationName() override     { return juce::CharPointer_UTF8 (JucePlugin_Name); }
    const juce::String getApplicationVersion() override  { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override           { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String& commandLine) override
    {
        auto* settings = appProperties.getUserSettings();
        const bool firstRun = ! settings->containsKey ("novantunoFirstRunDone");
        settings->setValue ("novantunoFirstRunDone", true);

        juce::LookAndFeel::setDefaultLookAndFeel (&hardwareLook);
        mainWindow = std::make_unique<juce::StandaloneFilterWindow> (getApplicationName(), mbstudio::ui::colours::chassisBottom,
                                                                     settings, false);
        if (firstRun)
            for (auto& dev : juce::MidiInput::getAvailableDevices())
                mainWindow->pluginHolder->deviceManager.setMidiInputDeviceEnabled (dev.identifier, true);
        mainWindow->setVisible (true);
        // profilo del controller scelto dal nome della porta MIDI (solo se non ci sono gia' assegnazioni)
        if (auto* proc = dynamic_cast<NovantunoProcessor*> (mainWindow->getAudioProcessor()))
        {
            juce::StringArray ports;
            for (auto& dev : juce::MidiInput::getAvailableDevices())
                if (mainWindow->pluginHolder->deviceManager.isMidiInputDeviceEnabled (dev.identifier)) ports.add (dev.name);
            proc->midiMap.autoSelectFromPorts (ports);
        }
        applyCommandLine (commandLine);
    }

    void applyCommandLine (const juce::String& cmd)
    {
        auto args = juce::StringArray::fromTokens (cmd, true);
        auto* proc = dynamic_cast<NovantunoProcessor*> (mainWindow->getAudioProcessor());
        if (proc == nullptr) return;
        juce::String shot;
        int delay = 1500;
        juce::Array<juce::File> imitate;
        bool openImitator = false, openScena = false, simulate = false;
        for (int i = 0; i < args.size(); ++i)
        {
            const auto a = args[i], v = i + 1 < args.size() ? args[i + 1].unquoted() : juce::String();
            if (a == "--open-imitator") openImitator = true;
            if (a == "--open-scena") openScena = true;
            if (a == "--scena-play") proc->scenaPlay = true;
            if (a == "--simulate-audio") simulate = true;
            if (i + 1 >= args.size()) continue;
            if (a == "--program") proc->setCurrentProgram (v.getIntValue() - 1);
            else if (a == "--shot") shot = v;
            else if (a == "--shot-delay") delay = v.getIntValue();
            else if (a == "--save-preset") { const auto e = proc->saveUserPreset (v); if (e.isNotEmpty()) std::fprintf (stderr, "%s\n", e.toRawUTF8()); }
            else if (a == "--load-preset") proc->loadUserPreset (NovantunoProcessor::userPresetFolder().getChildFile (v + ".n91"));
            else if (a == "--dump-values")
            {
                // valori di tutti i parametri in un file di testo (per le prove dei preset)
                juce::String t;
                for (auto* par : proc->getParameters())
                    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par)) t << rp->getParameterID() << "=" << rp->getValue() << "\n";
                t << "label=" << proc->customLabel << "\n";
                juce::File (v).replaceWithText (t);
            }
            else if (a == "--imitate") { imitate.add (juce::File (v)); openImitator = true; }
            else if (a == "--profile") proc->midiMap.applyProfile (v.getIntValue());
            else if (a == "--learn") proc->midiMap.setLearnMode (true);
        }
        // solo per le prove senza scheda audio: il motore gira lo stesso, a blocchi di 50 ms
        if (simulate)
        {
            proc->prepareToPlay (48000.0, 2400);
            simTimer = std::make_unique<SimTimer> (*proc);
            simTimer->startTimer (50);
        }
        // prova dell'IMITATOR: carica i suoni, apre la finestra e avvia l'imitazione
        if (! imitate.isEmpty()) { proc->loadSounds (imitate); proc->startImitation(); }
        if (openImitator)
            if (auto* ed = dynamic_cast<NovantunoEditor*> (mainWindow->getAudioProcessor()->getActiveEditor())) ed->openImitator();
        if (openScena)
            if (auto* ed = dynamic_cast<NovantunoEditor*> (mainWindow->getAudioProcessor()->getActiveEditor())) ed->openScena();
        if (shot.isNotEmpty())
            juce::Timer::callAfterDelay (delay, [this, shot]
            {
                if (auto* ed = mainWindow->getAudioProcessor()->getActiveEditor())
                {
                    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.f);
                    juce::File f (shot); f.deleteFile();
                    if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
                }
                systemRequestedQuit();
            });
    }

    void shutdown() override
    {
        simTimer.reset();
        mainWindow = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr) mainWindow->pluginHolder->savePluginState();
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
            juce::Timer::callAfterDelay (100, [] { if (auto app = JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

private:
    juce::ApplicationProperties appProperties;
    mbstudio::ui::HardwareLookAndFeel hardwareLook;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;
    // scheda audio finta per le prove (--simulate-audio)
    struct SimTimer : juce::Timer
    {
        explicit SimTimer (juce::AudioProcessor& p) : proc (p) {}
        void timerCallback() override
        {
            juce::AudioBuffer<float> b (2, 2400);
            juce::MidiBuffer m;
            b.clear();
            proc.processBlock (b, m);
        }
        juce::AudioProcessor& proc;
    };
    std::unique_ptr<SimTimer> simTimer;
};

JUCE_CREATE_APPLICATION_DEFINE (NovantunoStandaloneApp)
