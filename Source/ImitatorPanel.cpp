#include "ImitatorPanel.h"

namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
const juce::Colour zoneColour[3] = { C::ledBlue, C::ledGreen, C::ledAmber };
}

ImitatorPanel::ImitatorPanel (NovantunoProcessor& p) : proc (p)
{
    for (auto* b : { &loadButton, &clearButton, &listenButton, &imitateButton, &cancelButton, &closeButton, &applySpectrum, &applySynth })
        addAndMakeVisible (*b);
    addAndMakeVisible (meter);
    listenButton.getProperties().set ("led", true);
    imitateButton.getProperties().set ("led", true);
    imitateButton.getProperties().set ("ledColour", "ffffb020");
    applySpectrum.getProperties().set ("led", true);
    applySynth.getProperties().set ("led", true);

    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (u8 ("Suoni da imitare (note tenute e isolate)"),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& fc) { addFiles (fc.getResults()); });
    };
    clearButton.onClick = [this] { proc.clearSounds(); message.clear(); repaint(); };
    listenButton.onClick = [this] { proc.toggleAudition(); };
    imitateButton.onClick = [this]
    {
        if (proc.startImitation()) { message.clear(); wasRunning = true; }
        else message = proc.getLoadedSounds().empty() ? u8 ("PRIMA CARICA UNO, DUE O TRE SUONI") : u8 ("IMITATOR GIÀ AL LAVORO");
        repaint();
    };
    cancelButton.onClick = [this] { proc.cancelImitation(); message = u8 ("ANNULLATO"); wasRunning = false; repaint(); };
    closeButton.onClick = [this] { if (onClose) onClose(); };
    applySpectrum.onClick = [this] { proc.applyImitation (true); message = u8 ("APPLICATO: VERSIONE SPECTRUM"); repaint(); };
    applySynth.onClick = [this] { proc.applyImitation (false); message = u8 ("APPLICATO: VERSIONE SYNTH"); repaint(); };
    startTimerHz (12);
}

ImitatorPanel::~ImitatorPanel() { stopTimer(); }

void ImitatorPanel::addFiles (const juce::Array<juce::File>& files)
{
    if (files.isEmpty()) return;
    message = proc.loadSounds (files);
    repaint();
}

void ImitatorPanel::filesDropped (const juce::StringArray& names, int, int)
{
    dragOver = false;
    juce::Array<juce::File> files;
    for (auto& n : names) files.add (juce::File (n));
    addFiles (files);
}

void ImitatorPanel::timerCallback()
{
    const bool running = proc.isImitating();
    const auto* r = proc.imitationResult();
    imitateButton.setToggleState (running, juce::dontSendNotification);
    listenButton.setToggleState (proc.isAuditioning(), juce::dontSendNotification);
    cancelButton.setEnabled (running);
    imitateButton.setEnabled (! running);
    loadButton.setEnabled (! running);
    clearButton.setEnabled (! running);
    applySpectrum.setEnabled (r != nullptr && r->ok);
    applySynth.setEnabled (r != nullptr && r->ok);
    if (r != nullptr && r->ok)
    {
        applySpectrum.setToggleState (r->simSpectrum >= r->simSynth, juce::dontSendNotification);
        applySynth.setToggleState (r->simSynth > r->simSpectrum, juce::dontSendNotification);
    }
    else { applySpectrum.setToggleState (false, juce::dontSendNotification); applySynth.setToggleState (false, juce::dontSendNotification); }
    if (wasRunning && ! running)
    {
        wasRunning = false;
        if (r != nullptr && ! r->ok) message = mbstudio::ui::upper (juce::String::fromUTF8 (r->message.c_str()));
        else if (r == nullptr) message = u8 ("NESSUN RISULTATO: SERVONO NOTE TENUTE E ISOLATE");
    }
    meter.setLevel ((running ? proc.imitationProgress.fraction.load() : (r != nullptr ? 1.f : 0.f)) * .95f);   // il rosso resta per la saturazione
    repaint();
}

void ImitatorPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    auto top = r.removeFromTop (30);
    closeButton.setBounds (top.removeFromRight (100));
    r.removeFromTop (10);

    auto left = r.removeFromLeft (440);
    r.removeFromLeft (24);
    textArea = left.removeFromTop (92);
    filesArea = left.removeFromTop (150);
    left.removeFromTop (10);
    {
        auto row = left.removeFromTop (30);
        loadButton.setBounds (row.removeFromLeft (140)); row.removeFromLeft (8);
        clearButton.setBounds (row.removeFromLeft (90)); row.removeFromLeft (8);
        listenButton.setBounds (row);
    }
    left.removeFromTop (16);
    {
        auto row = left.removeFromTop (40);
        imitateButton.setBounds (row.removeFromLeft (250)); row.removeFromLeft (10);
        cancelButton.setBounds (row);
    }
    left.removeFromTop (14);
    meter.setBounds (left.removeFromTop (14));
    progressArea = left.removeFromTop (60);

    chartArea = r.removeFromTop (r.getHeight() - 200);
    r.removeFromTop (16);
    auto res = r;
    specArea = res.removeFromLeft (res.getWidth() / 2 - 8);
    res.removeFromLeft (16);
    synthArea = res;
    applySpectrum.setBounds (specArea.removeFromBottom (32).removeFromRight (200));
    applySynth.setBounds (synthArea.removeFromBottom (32).removeFromRight (200));
}

void ImitatorPanel::paintPartials (juce::Graphics& g, juce::Rectangle<float> a)
{
    ui::paintRecess (g, a);
    const auto* r = proc.imitationResult();
    auto in = a.reduced (14.f, 12.f);
    g.setFont (ui::Fonts::label (13.f));
    if (r == nullptr || ! r->ok)
    {
        g.setColour (C::printDim);
        g.drawFittedText (u8 ("QUI COMPARIRANNO LE ARMONICHE MISURATE\nPER OGNI SUONO: ALTEZZA, DURATA E INARMONICITÀ"), in.toNearestInt(), juce::Justification::centred, 3);
        return;
    }
    // scala in dB a sinistra
    auto plot = in.withTrimmedLeft (36.f).withTrimmedBottom (34.f).withTrimmedTop (22.f);
    for (int db = 0; db >= -60; db -= 20)
    {
        const float y = plot.getY() + plot.getHeight() * (float) -db / 60.f;
        g.setColour (C::engrave);
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (C::printDim);
        g.drawText (juce::String (db), juce::Rectangle<float> (in.getX(), y - 8.f, 32.f, 16.f), juce::Justification::right, false);
    }
    const int nz = (int) r->analyses.size();
    const int K = 32;
    const float slot = plot.getWidth() / (float) K;
    for (int z = 0; z < nz; ++z)
    {
        const auto& zone = r->analyses[(size_t) z].zone;
        const float bw = std::max (2.f, slot / (float) nz - 2.f);
        for (int k = 0; k < std::min (K, zone.count); ++k)
        {
            const float db = juce::jlimit (-60.f, 0.f, 20.f * std::log10 (std::max (1e-6f, zone.amp[k])));
            const float h = plot.getHeight() * (1.f + db / 60.f);
            const float x = plot.getX() + slot * (float) k + (float) z * (bw + 1.f) + 1.f;
            // luminosita' = durata: le armoniche che durano di piu' sono piu' accese
            const float life = juce::jlimit (.25f, 1.f, std::log10 (1.f + 10.f * zone.t2[k]) / 2.f);
            g.setColour (zoneColour[z].withAlpha (life));
            g.fillRect (juce::Rectangle<float> (x, plot.getBottom() - h, bw, h));
        }
    }
    g.setColour (C::printDim);
    for (int k = 1; k <= K; k += (k < 8 ? 1 : 4))
        g.drawText (juce::String (k), juce::Rectangle<float> (plot.getX() + slot * (float) (k - 1), plot.getBottom() + 2.f, slot * 2.f, 14.f), juce::Justification::left, false);
    // legenda per zona
    float lx = plot.getX();
    const float lw = plot.getWidth() / (float) std::max (1, nz);
    for (int z = 0; z < nz; ++z)
    {
        const auto& an = r->analyses[(size_t) z];
        juce::String t = juce::String::fromUTF8 (an.message.c_str());
        t << "  B " << juce::String (an.zone.B * 1.0e4f, 1) << "E-4";
        ui::paintLed (g, { lx + 5.f, in.getBottom() - 8.f }, 4.f, zoneColour[z], 1.f);
        g.setColour (C::print);
        g.drawText (t, juce::Rectangle<float> (lx + 14.f, in.getBottom() - 16.f, lw - 20.f, 16.f), juce::Justification::left, true);
        lx += lw;
    }
    g.drawText (u8 ("ARMONICHE MISURATE (LUMINOSITÀ = DURATA)"), juce::Rectangle<float> (plot.getX(), in.getY(), plot.getWidth(), 16.f), juce::Justification::left, false);
}

void ImitatorPanel::paintResult (juce::Graphics& g, juce::Rectangle<float> a, const juce::String& title, float sim, bool best, const juce::String& note)
{
    ui::paintRecess (g, a);
    auto in = a.reduced (14.f, 10.f);
    ui::paintChip (g, juce::Rectangle<float> (in.getX(), in.getY(), ui::chipWidth (title, 15.f), 15.f), title);
    if (best) ui::paintPrinted (g, juce::Rectangle<float> (in.getX() + ui::chipWidth (title, 15.f) + 10.f, in.getY(), 200.f, 16.f), u8 ("LA PIÙ SIMILE"), 13.f, juce::Justification::left, C::ledGreen);
    g.setColour (sim > 0 ? C::print : C::printDim);
    g.setFont (ui::Fonts::thin (56.f));
    g.drawText (sim > 0 ? juce::String (juce::roundToInt (sim)) + "%" : "--", juce::Rectangle<float> (in.getX(), in.getY() + 22.f, 160.f, 60.f), juce::Justification::left, false);
    g.setColour (C::printDim);
    g.setFont (ui::Fonts::label (13.f));
    g.drawFittedText (note, juce::Rectangle<float> (in.getX() + 170.f, in.getY() + 26.f, in.getWidth() - 170.f, 56.f).toNearestInt(), juce::Justification::topLeft, 3);
}

void ImitatorPanel::paint (juce::Graphics& g)
{
    ui::paintChassis (g, getLocalBounds());
    auto b = getLocalBounds().toFloat().reduced (16.f, 12.f);
    ui::paintEngravedLine (g, b.getTopLeft(), b.getTopRight());
    ui::paintChip (g, juce::Rectangle<float> (b.getX(), b.getY() + 7.f, ui::chipWidth ("IMITATOR", 17.f), 17.f), "IMITATOR", 17.f);
    ui::paintPrinted (g, juce::Rectangle<float> (b.getX() + 110.f, b.getY() + 6.f, 600.f, 20.f), u8 ("ASCOLTA UNO STRUMENTO E LO RIFÀ CON NOVANTUNO"), 15.f, juce::Justification::left, C::printDim);

    // istruzioni
    g.setColour (C::print);
    g.setFont (ui::Fonts::label (14.f));
    g.drawFittedText (u8 ("1. CARICA O TRASCINA DA 1 A 3 REGISTRAZIONI DELLO STESSO STRUMENTO,\n"
                          "    UNA NOTA TENUTA E ISOLATA PER FILE (MEGLIO: GRAVE, CENTRALE, ACUTA)\n"
                          "2. PREMI IMITA: ANALISI, RISINTESI E RICERCA DURANO CIRCA 30 SECONDI\n"
                          "3. CONFRONTA LE DUE VERSIONI E APPLICA QUELLA CHE PREFERISCI"),
                      textArea, juce::Justification::topLeft, 4, 1.f);

    // suoni caricati
    ui::paintRecess (g, filesArea.toFloat());
    if (dragOver) { g.setColour (C::ledAmber); g.drawRect (filesArea, 2); }
    {
        auto f = filesArea.reduced (12, 10);
        const auto& ls = proc.getLoadedSounds();
        const auto* r = proc.imitationResult();
        if (ls.empty())
        {
            g.setColour (C::printDim);
            g.setFont (ui::Fonts::label (14.f));
            g.drawFittedText (u8 ("TRASCINA QUI I SUONI\nWAV, AIFF, FLAC, MP3"), f, juce::Justification::centred, 2);
        }
        for (size_t i = 0; i < ls.size(); ++i)
        {
            auto row = f.removeFromTop (40);
            ui::paintLed (g, { (float) row.getX() + 6.f, (float) row.getY() + 10.f }, 4.f, zoneColour[i % 3], 1.f);
            g.setColour (C::print);
            g.setFont (ui::Fonts::label (14.f));
            g.drawText (ui::upper (ls[i].name), row.withTrimmedLeft (18).removeFromTop (20), juce::Justification::left, true);
            g.setColour (C::printDim);
            juce::String info = juce::String (ls[i].sound.L.size() / ls[i].sound.sr, 1) + " S, " + juce::String (juce::roundToInt (ls[i].sound.sr)) + " HZ"
                              + (ls[i].sound.R.empty() ? ", MONO" : ", STEREO");
            g.drawText (info, row.withTrimmedLeft (18).withTrimmedTop (20), juce::Justification::left, true);
            juce::ignoreUnused (r);
        }
    }

    // avanzamento
    {
        juce::String st;
        const bool running = proc.isImitating();
        if (running)
        {
            static const char* stages[4] = { "ANALISI DEI SUONI", "RISINTESI SPECTRUM", "RICERCA DEL SYNTH", "VOLUMI" };
            st = u8 (stages[juce::jlimit (0, 3, proc.imitationProgress.stage.load())]);
            if (proc.imitationProgress.stage.load() == 2)
                st << "  " << juce::roundToInt (proc.imitationProgress.fraction.load() * 100.f) << "%   MIGLIORE " << juce::roundToInt (proc.imitationProgress.best.load()) << "%";
        }
        else if (message.isNotEmpty()) st = message;
        else if (auto* r = proc.imitationResult(); r != nullptr && r->ok)
            st = u8 ("FATTO: ") + juce::String (r->evaluations) + u8 (" PROVE DI SYNTH");
        g.setColour (running ? C::ledAmber : C::print);
        g.setFont (ui::Fonts::label (14.f));
        g.drawFittedText (st, progressArea.withTrimmedTop (8), juce::Justification::topLeft, 2);
    }

    paintPartials (g, chartArea.toFloat());
    const auto* r = proc.imitationResult();
    const float ss = r != nullptr && r->ok ? r->simSpectrum : 0.f, sy = r != nullptr && r->ok ? r->simSynth : 0.f;
    paintResult (g, specArea.toFloat().withHeight ((float) specArea.getHeight() + 32.f), "SPECTRUM", ss, ss > 0 && ss >= sy,
                 u8 ("RISINTESI DELLE ARMONICHE MISURATE: PIANOFORTI, PIANI ELETTRICI, CAMPANE. SI REGOLA CON LA SEZIONE SPECTRUM."));
    paintResult (g, synthArea.toFloat().withHeight ((float) synthArea.getHeight() + 32.f), "SYNTH", sy, sy > ss,
                 u8 ("VCO, FM, FILTRO E INVILUPPI REGOLATI DA SOLI: UN SUONO NORMALE DI NOVANTUNO, TUTTO MODIFICABILE."));
}
