#include "PluginEditor.h"
#include "Presets.h"

namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;

namespace
{
constexpr int W = 1280, H = 900;

// schema degli algoritmi FM (stesso ordine di Engine.cpp): modulatori di ogni operatore e portanti
struct AlgShape { uint8_t mod[4]; uint8_t car; };
constexpr AlgShape shapes[8] = {
    { { 1 << 1, 1 << 2, 1 << 3, 0 }, 1 },
    { { 1 << 1, (1 << 2) | (1 << 3), 0, 0 }, 1 },
    { { (1 << 1) | (1 << 3), 1 << 2, 0, 0 }, 1 },
    { { (1 << 1) | (1 << 2), 0, 1 << 3, 0 }, 1 },
    { { 1 << 1, 0, 1 << 3, 0 }, 1 | 4 },
    { { 1 << 3, 1 << 3, 1 << 3, 0 }, 1 | 2 | 4 },
    { { 0, 0, 1 << 3, 0 }, 1 | 2 | 4 },
    { { 0, 0, 0, 0 }, 15 },
};
}

float NovantunoEditor::Section::units() const
{
    float u = chart ? 2.2f : 0.f;
    for (auto* c : ctrls) u += c->combo ? 1.35f : 1.f;
    return u;
}

NovantunoEditor::Section& NovantunoEditor::section (int row, const juce::String& title)
{
    rows[row].push_back ({});
    rows[row].back().title = title;
    return rows[row].back();
}

void NovantunoEditor::add (Section& s, const char* id, const char* label)
{
    const auto& defs = n91::paramDefs();
    const n91::ParamDef* def = nullptr;
    for (auto& d : defs) if (juce::String (d.id) == id) def = &d;
    jassert (def != nullptr);

    auto* c = ctrls.add (new Ctrl());
    c->id = id;
    c->label = juce::String::fromUTF8 (label);
    c->combo = def->kind == n91::Kind::choice && def->index != n91::R1 && def->index != n91::R2
                                               && def->index != n91::R3 && def->index != n91::R4;
    if (c->combo)
    {
        c->box.addItemList (juce::StringArray::fromTokens (def->choices, "|", ""), 1);
        c->ca = ui::attach<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c->box);
    }
    else
    {
        c->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        c->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
        if (def->lo < 0) c->slider.getProperties().set ("bipolar", true);
        c->sa = ui::attach<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, c->slider);
        c->slider.setDoubleClickReturnValue (true, def->def);
    }
    mbstudio::midi::tag (c->comp(), id);
    addAndMakeVisible (c->comp());
    s.ctrls.push_back (c);
}

NovantunoEditor::NovantunoEditor (NovantunoProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
      imitator (p), scenaPanel (p), midiButtons (p.midiMap), midiOverlay (p.midiMap)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (presetBox);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id == saveId) { refreshPresetBox(); askPresetName(); return; }
        if (id == folderId)
        {
            NovantunoProcessor::userPresetFolder().createDirectory();
            NovantunoProcessor::userPresetFolder().startAsProcess();
            refreshPresetBox();
            return;
        }
        if (id >= userBase)
        {
            const auto files = proc.userPresets();
            const int i = id - userBase;
            if (i < files.size()) proc.loadUserPreset (files[i]);
            refreshPresetBox();
            return;
        }
        if (id > 0 && (id - 1 != proc.getCurrentProgram() || proc.customLabel.isNotEmpty())) proc.setCurrentProgram (id - 1);
    };
    for (auto* b : { &prevButton, &nextButton, &panicButton }) addAndMakeVisible (*b);
    prevButton.onClick = [this] { proc.setCurrentProgram (juce::jmax (0, proc.getCurrentProgram() - 1)); };
    nextButton.onClick = [this] { proc.setCurrentProgram (juce::jmin (proc.getNumPrograms() - 1, proc.getCurrentProgram() + 1)); };
    panicButton.getProperties().set ("led", true);
    panicButton.getProperties().set ("ledColour", "ffff3b30");
    panicButton.onClick = [this]
    {
        proc.requestPanic();
        proc.keyboardState.allNotesOff (0);
        panicFlash = 10;
    };
    addAndMakeVisible (midiButtons);
    for (auto* b : { &imitatorButton, &scenaButton })
    {
        b->setClickingTogglesState (true);
        b->getProperties().set ("ledColour", "ffffb020");
        addAndMakeVisible (*b);
    }
    imitatorButton.onClick = [this] { showOverlay (imitatorButton.getToggleState() ? 1 : 0); };
    scenaButton.onClick = [this] { showOverlay (scenaButton.getToggleState() ? 2 : 0); };
    imitator.onClose = [this] { showOverlay (0); };
    scenaPanel.onClose = [this] { showOverlay (0); };

    // riga 1: sorgenti
    { auto& s = section (0, "VCO 1");  add (s, "o1w", "ONDA"); add (s, "o1oct", "OTTAVA"); }
    { auto& s = section (0, "VCO 2");  add (s, "o2w", "ONDA"); add (s, "o2oct", "OTTAVA"); add (s, "o2semi", "SEMITONI"); add (s, "o2fine", "FINE"); }
    { auto& s = section (0, "FM");     s.chart = 1; add (s, "fmalg", "ALGORITMO"); add (s, "fmfb", "FEEDBACK"); add (s, "fmoct", "OTTAVA"); }
    { auto& s = section (0, "OPERATORI");
      add (s, "r1", "RAPP 1"); add (s, "l1", "LIV 1"); add (s, "r2", "RAPP 2"); add (s, "l2", "LIV 2");
      add (s, "r3", "RAPP 3"); add (s, "l3", "LIV 3"); add (s, "r4", "RAPP 4"); add (s, "l4", "LIV 4"); }
    // riga 2: mixer, filtro, carattere
    { auto& s = section (1, "MIXER");  add (s, "mvco1", "VCO 1"); add (s, "mvco2", "VCO 2"); add (s, "mfm", "FM"); add (s, "mspec", "SPECTRUM");
                                       add (s, "msub", "SUB"); add (s, "mnoise", "RUMORE"); }
    { auto& s = section (1, "FILTRO"); add (s, "hpf", "PASSA-ALTO"); add (s, "cut", "TAGLIO"); add (s, "res", "RISONANZA");
                                       add (s, "fenv", "INVILUPPO"); add (s, "fkey", "TASTIERA"); }
    { auto& s = section (1, "91");     add (s, "calore", "CALORE"); add (s, "deriva", "DERIVA"); }
    { auto& s = section (1, "SPETTRO"); add (s, "uni", "STRATI"); add (s, "udet", "DETUNE"); add (s, "uspread", "APERTURA"); }
    // riga 3: inviluppi
    { auto& s = section (2, "INVILUPPO AMPIEZZA"); add (s, "aa", "A"); add (s, "ad", "D"); add (s, "as", "S"); add (s, "ar", "R"); }
    { auto& s = section (2, "INVILUPPO FILTRO");   add (s, "fa", "A"); add (s, "fd", "D"); add (s, "fs", "S"); add (s, "fr", "R"); }
    { auto& s = section (2, "INVILUPPO FM");       add (s, "ma", "A"); add (s, "md", "D"); add (s, "ms", "S"); add (s, "mr", "R"); }
    { auto& s = section (2, "SPECTRUM");           add (s, "spdecay", "DURATA"); add (s, "spinh", "INARMONIA");
                                                   add (s, "spnoise", "RUMORE"); add (s, "spform", "FORMANTI"); }
    // riga 4: modulazione, voce, effetti, uscita
    { auto& s = section (3, "LFO");     add (s, "lshape", "FORMA"); add (s, "lrate", "VELOCITÀ"); add (s, "ldelay", "RITARDO");
                                        add (s, "lpitch", "> INTONAZ."); add (s, "lcut", "> TAGLIO"); add (s, "lfm", "> FM"); add (s, "lwave", "> ONDA"); }
    { auto& s = section (3, "VOCE");    add (s, "mode", "MODO"); add (s, "glide", "GLIDE"); add (s, "bend", "BEND"); }
    { auto& s = section (3, "EFFETTI"); add (s, "chorus", "CHORUS"); add (s, "spazio", "SPAZIO"); add (s, "size", "AMPIEZZA"); }
    { auto& s = section (3, "USCITA");  add (s, "bassmono", "BASSI MONO"); add (s, "volume", "VOLUME"); }
    // riga 5: il TOCCO, tutto quello che cambia con la forza del tasto
    { auto& s = section (4, "TOCCO");   s.chart = 2;
      add (s, "vcurve", "CURVA"); add (s, "avel", "> VOLUME"); add (s, "fvel", "> TAGLIO"); add (s, "vfenv", "> INVILUPPO");
      add (s, "vres", "> RISONANZA"); add (s, "vdrive", "> CALORE"); add (s, "vatt", "> ATTACCO"); add (s, "mvel", "> FM");
      add (s, "spbright", "> SPECTRUM"); }

    addChildComponent (imitator);        // sopra le sezioni, si aprono con i tasti IMITATOR e SCENA
    addChildComponent (scenaPanel);
    keyboard.setKeyWidth (18.f);
    keyboard.setScrollButtonWidth (22);   // frecce delle ottave cliccabili: almeno 20 pt (regole Apple)
    keyboard.setLowestVisibleKey (36);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, C::ledBlue.withAlpha (.55f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, C::ledBlue.withAlpha (.18f));
    addAndMakeVisible (keyboard);

    addAndMakeVisible (midiOverlay);     // per ultimo: sopra a tutto

    proc.onProgramChanged = [this]
    {
        juce::Component::SafePointer<NovantunoEditor> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->refreshPresetBox(); });
    };
    refreshPresetBox();
    setResizable (true, true);
    setResizeLimits (W * 3 / 4, H * 3 / 4, W * 3 / 2, H * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H);
    startTimerHz (20);

    // regole Apple: VoiceOver e Tab su tutti i controlli, menu standard nell'app Standalone del Mac
    ui::makeAccessible (*this);
    ui::installStandaloneMenu ("https://github.com/mircobi-lab/MBStudio91-NOVANTUNO#readme");
}

NovantunoEditor::~NovantunoEditor()
{
    proc.onProgramChanged = nullptr;
    setLookAndFeel (nullptr);
}

void NovantunoEditor::showOverlay (int which)
{
    imitatorButton.setToggleState (which == 1, juce::dontSendNotification);
    scenaButton.setToggleState (which == 2, juce::dontSendNotification);
    imitator.setVisible (which == 1);
    scenaPanel.setVisible (which == 2);
}

void NovantunoEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("MBSTUDIO91");
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + proc.getProgramName (i), i + 1);
    const auto files = proc.userPresets();
    if (! files.isEmpty())
    {
        presetBox.addSectionHeading (juce::String::fromUTF8 ("UTENTE"));
        for (int i = 0; i < files.size() && i < 900; ++i)
            presetBox.addItem (ui::upper (files[i].getFileNameWithoutExtension()), userBase + i);
    }
    presetBox.addSeparator();
    presetBox.addItem (juce::String::fromUTF8 ("SALVA PRESET..."), saveId);
    presetBox.addItem (juce::String::fromUTF8 ("APRI CARTELLA PRESET"), folderId);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    if (proc.customLabel.isNotEmpty()) presetBox.setText (proc.customLabel, juce::dontSendNotification);
}

void NovantunoEditor::askPresetName()
{
    auto* w = new juce::AlertWindow (juce::String::fromUTF8 ("SALVA PRESET"),
                                     juce::String::fromUTF8 ("NOME DEL SUONO (UN NOME GIÀ USATO VIENE SOSTITUITO)"),
                                     juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lnf);
    w->addTextEditor ("nome", proc.customLabel.isNotEmpty() ? proc.customLabel : proc.getProgramName (proc.getCurrentProgram()));
    w->addButton ("SALVA", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("ANNULLA", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<NovantunoEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result == 1 && safe != nullptr)
        {
            const auto err = safe->proc.saveUserPreset (w->getTextEditorContents ("nome"));
            safe->refreshPresetBox();
            if (err.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "PRESET", err);
        }
    }), true);
}

void NovantunoEditor::timerCallback()
{
    bool rp = false;
    const int v = proc.voicesPlaying.load();
    if (v != lastVoices) { lastVoices = v; rp = true; }
    const int alg = juce::roundToInt (proc.state.getRawParameterValue ("fmalg")->load());
    if (alg != lastAlg) { lastAlg = alg; rp = true; }
    const float lim = proc.limiterGain.load(), pk = proc.outputPeak.load();
    if (std::abs (lim - lastLimit) > .01f || std::abs (pk - lastPeak) > .02f) { lastLimit = lim; lastPeak = pk; rp = true; }
    const float vel = proc.lastVelocity.load(), curve = proc.state.getRawParameterValue ("vcurve")->load();
    if (std::abs (vel - lastVel) > .005f || std::abs (curve - lastCurve) > .005f) { lastVel = vel; lastCurve = curve; rp = true; }
    if (panicFlash > 0) { --panicFlash; panicButton.setToggleState (panicFlash > 0, juce::dontSendNotification); rp = true; }
    if (rp) repaint();
}

void NovantunoEditor::resized()
{
    const float sc = (float) getWidth() / (float) W;
    // il pannello e' disegnato a 1280 x 780 e scalato in proporzione
    for (auto* c : getChildren()) c->setTransform ({});
    auto r = juce::Rectangle<int> (0, 0, W, H).reduced (14, 10);
    header = r.removeFromTop (54);
    {
        auto h = header;
        panicButton.setBounds (h.removeFromRight (80).withSizeKeepingCentre (80, 28));
        h.removeFromRight (10);
        midiButtons.setBounds (h.removeFromRight (200).withSizeKeepingCentre (200, 28));
        h.removeFromRight (16);
        nextButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
        presetBox.setBounds (h.removeFromRight (200).withSizeKeepingCentre (200, 28));
        prevButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
        h.removeFromRight (12);
        imitatorButton.setBounds (h.removeFromRight (100).withSizeKeepingCentre (100, 28));
        h.removeFromRight (8);
        scenaButton.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 28));
    }
    r.removeFromTop (6);
    r.removeFromBottom (12);                                        // spazio per il logo impresso
    keyboard.setBounds (r.removeFromBottom (66));
    r.removeFromBottom (10);

    imitator.setBounds (r.withTrimmedBottom (4));
    scenaPanel.setBounds (r.withTrimmedBottom (4));
    const int rowH = r.getHeight() / 5;
    for (int row = 0; row < 5; ++row)
    {
        auto line = r.removeFromTop (rowH);
        float total = 0;
        for (auto& s : rows[row]) total += s.units();
        const int gap = 16;
        const float unitW = (float) (line.getWidth() - gap * ((int) rows[row].size() - 1)) / total;
        int x = line.getX();
        for (size_t k = 0; k < rows[row].size(); ++k)
        {
            auto& s = rows[row][k];
            const int w = k + 1 == rows[row].size() ? line.getRight() - x : juce::roundToInt (s.units() * unitW);
            s.bounds = { x, line.getY(), w, line.getHeight() - 6 };
            x += w + gap;
            auto in = s.bounds.withTrimmedTop (26);
            if (s.chart)
            {
                s.chartArea = in.removeFromLeft (juce::roundToInt (2.2f * unitW)).reduced (4, 2);
            }
            for (auto* c : s.ctrls)
            {
                auto cell = in.removeFromLeft (juce::roundToInt ((c->combo ? 1.35f : 1.f) * unitW));
                cell = cell.withTrimmedTop (18);                     // spazio per l'etichetta stampata
                if (c->combo) c->box.setBounds (cell.reduced (3, 0).removeFromTop (28).translated (0, 14));
                else c->slider.setBounds (cell.reduced (1, 0));
            }
        }
    }
    midiOverlay.setBounds (0, 0, W, H);

    if (sc != 1.f)
        for (auto* c : getChildren()) c->setTransform (juce::AffineTransform::scale (sc));
}

void NovantunoEditor::paintAlgorithm (juce::Graphics& g, juce::Rectangle<float> area) const
{
    ui::paintRecess (g, area);
    const auto& a = shapes[juce::jlimit (0, 7, lastAlg)];
    // profondita' di ogni operatore: 0 = portante, poi un livello in piu' per ogni modulatore sopra
    int depth[4] = { 0, 0, 0, 0 };
    for (int k = 0; k < 4; ++k)
        for (int t = 0; t < k; ++t)
            if (a.mod[t] & (1 << k)) depth[k] = juce::jmax (depth[k], depth[t] + 1);
    int maxD = 0;
    for (int d : depth) maxD = juce::jmax (maxD, d);
    auto in = area.reduced (10.f, 10.f);
    const float box = juce::jmin (24.f, in.getHeight() / (float) (maxD + 1) - 8.f);
    juce::Point<float> pos[4];
    for (int d = 0; d <= maxD; ++d)
    {
        int ops[4], cnt = 0;
        for (int k = 0; k < 4; ++k) if (depth[k] == d) ops[cnt++] = k;
        const float y = in.getBottom() - box * .5f - (float) d * (in.getHeight() - box) / (float) juce::jmax (1, maxD);
        for (int i = 0; i < cnt; ++i)
            pos[ops[i]] = { in.getX() + in.getWidth() * ((float) i + .5f) / (float) cnt, maxD == 0 ? in.getCentreY() : y };
    }
    g.setColour (C::printDim);
    for (int t = 0; t < 4; ++t)
        for (int k = 0; k < 4; ++k)
            if (a.mod[t] & (1 << k))
                g.drawLine ({ pos[k].translated (0, box * .5f), pos[t].translated (0, -box * .5f) }, 1.4f);
    // feedback dell'operatore 4
    {
        const auto p4 = pos[3];
        juce::Path fb;
        fb.startNewSubPath (p4.translated (box * .5f, 0));
        fb.lineTo (p4.translated (box * .5f + 7, 0)); fb.lineTo (p4.translated (box * .5f + 7, -box * .5f - 5));
        fb.lineTo (p4.translated (0, -box * .5f - 5)); fb.lineTo (p4.translated (0, -box * .5f));
        g.strokePath (fb, juce::PathStrokeType (1.2f));
    }
    for (int k = 0; k < 4; ++k)
    {
        const auto b = juce::Rectangle<float> (box, box).withCentre (pos[k]);
        const bool car = a.car & (1 << k);
        g.setColour (car ? C::print : C::key);
        g.fillRoundedRectangle (b, 2.f);
        g.setColour (car ? C::print : C::printDim);
        g.drawRoundedRectangle (b, 2.f, 1.f);
        g.setColour (car ? C::chipText : C::print);
        g.setFont (ui::Fonts::display (16.f));
        g.drawText (juce::String (k + 1), b, juce::Justification::centred, false);
    }
}

void NovantunoEditor::paintTouch (juce::Graphics& g, juce::Rectangle<float> area) const
{
    ui::paintRecess (g, area);
    auto in = area.reduced (10.f, 8.f);
    in.removeFromBottom (14.f);
    const float ex = .8f * std::exp2 ((lastCurve - .5f) * 3.f);      // stessa curva del motore
    juce::Path p;
    for (int i = 0; i <= 40; ++i)
    {
        const float x = (float) i / 40.f, y = std::pow (x, ex);
        const juce::Point<float> pt (in.getX() + x * in.getWidth(), in.getBottom() - y * in.getHeight());
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (C::engrave);
    g.drawLine (in.getX(), in.getBottom(), in.getRight(), in.getY(), 1.f);
    g.setColour (C::ledGreen);
    g.strokePath (p, juce::PathStrokeType (1.8f));
    if (lastVel > 0.f)
    {
        const float x = std::pow (lastVel, 1.f / ex);              // dove sta sul tasto la dinamica dell'ultima nota
        ui::paintLed (g, { in.getX() + x * in.getWidth(), in.getBottom() - lastVel * in.getHeight() }, 4.f, C::ledAmber, 1.f);
    }
    g.setColour (C::printDim);
    g.setFont (ui::Fonts::label (13.f));
    g.drawText ("PIANO", juce::Rectangle<float> (in.getX(), in.getBottom() + 1.f, 60.f, 13.f), juce::Justification::left, false);
    g.drawText ("FORTE", juce::Rectangle<float> (in.getRight() - 60.f, in.getBottom() + 1.f, 60.f, 13.f), juce::Justification::right, false);
}

void NovantunoEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getWidth() / (float) W;
    g.addTransform (juce::AffineTransform::scale (sc));
    ui::paintChassis (g, { 0, 0, W, H });
    ui::paintBrand (g, header.toFloat().removeFromLeft (360).withSizeKeepingCentre (360, 30), "NOVANTUNO");

    // voci attive e limitatore
    {
        auto v = header.toFloat().withTrimmedLeft (386).removeFromLeft (100).withSizeKeepingCentre (120, 20).translated (0, -11);
        ui::paintLed (g, { v.getX() + 6.f, v.getCentreY() }, 4.f, C::ledGreen, lastVoices > 0 ? juce::jlimit (.3f, 1.f, lastPeak * 2.f) : 0.f);
        ui::paintPrinted (g, v.withTrimmedLeft (16), "VOCI " + juce::String (juce::jmax (0, lastVoices)), 14.f, juce::Justification::left);
        auto l = v.translated (0, 22.f);
        const bool limiting = lastLimit < .98f;
        ui::paintLed (g, { l.getX() + 6.f, l.getCentreY() }, 4.f, C::ledAmber, limiting ? 1.f : 0.f);
        ui::paintPrinted (g, l.withTrimmedLeft (16), limiting ? "LIMIT " + juce::String (juce::Decibels::gainToDecibels (lastLimit), 1) : "LIMIT",
                          14.f, juce::Justification::left, limiting ? C::print : C::printDim);
    }

    for (auto& row : rows)
        for (auto& s : row)
        {
            auto f = s.bounds.toFloat();
            ui::paintEngravedLine (g, f.getTopLeft(), f.getTopRight());
            ui::paintChip (g, juce::Rectangle<float> (f.getX(), f.getY() + 5.f, ui::chipWidth (s.title, 15.f), 15.f), s.title);
            if (s.chart == 1) paintAlgorithm (g, s.chartArea.toFloat());
            if (s.chart == 2) paintTouch (g, s.chartArea.toFloat());
            for (auto* c : s.ctrls)
            {
                auto b = c->comp().getBounds().toFloat();
                const float top = c->combo ? b.getY() - 32.f : b.getY() - 18.f;
                ui::paintPrinted (g, { b.getX() - 6.f, top, b.getWidth() + 12.f, 16.f }, c->label, 13.f, juce::Justification::centred);
            }
        }

    ui::paintLogo (g, juce::Rectangle<float> (0, (float) H - 14.f, (float) W - 14.f, 12.f), false, ui::Imprint::debossed, juce::Justification::right);
}
