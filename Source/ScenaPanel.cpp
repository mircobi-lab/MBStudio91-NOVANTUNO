#include "ScenaPanel.h"
#include "MBStudioAccess.h"
#include "MBStudioMidi.h"

namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
juce::String noteName (int n)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}
}

ScenaPanel::K* ScenaPanel::add (const char* id, const char* label)
{
    const n91::ParamDef* def = nullptr;
    for (auto& d : n91::paramDefs()) if (juce::String (d.id) == id) def = &d;
    jassert (def != nullptr);
    auto* k = knobs.add (new K());
    k->id = id;
    k->label = u8 (label);
    k->combo = def->kind == n91::Kind::choice;
    if (k->combo)
    {
        k->box.addItemList (juce::StringArray::fromTokens (def->choices, "|", ""), 1);
        k->ca = ui::attach<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, k->box);
    }
    else
    {
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
        k->sa = ui::attach<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k->slider);
        k->slider.setDoubleClickReturnValue (true, def->def);
    }
    mbstudio::midi::tag (k->comp(), id);
    addAndMakeVisible (k->comp());
    return k;
}

ScenaPanel::ScenaPanel (NovantunoProcessor& p) : proc (p)
{
    top = { add ("scmode", "MODO"), add ("scscale", "SCALA"), add ("sckeys", "TASTI"), add ("sctempo", "TEMPO") };
    drone = { add ("scdvoices", "VOCI"), add ("scdchange", "CAMBIO OGNI"), add ("scdmove", "MOVIMENTO"), add ("scdoct", "REGISTRO"),
              add ("scbreath", "RESPIRO"), add ("scbrate", "VEL. RESPIRO") };
    seq = { add ("scsteps", "PASSI"), add ("scrate", "VALORE"), add ("scdens", "DENSITÀ"), add ("scoct", "OTTAVE"),
            add ("scacc", "ACCENTI"), add ("scevol", "EVOLUZIONE"), add ("scgate", "GATE"), add ("scseed", "SEME") };
    for (auto* b : { &playButton, &newButton, &closeButton }) addAndMakeVisible (*b);
    playButton.getProperties().set ("led", true);
    playButton.onClick = [this] { proc.scenaPlay = ! proc.scenaPlay.load(); };
    newButton.onClick = [this]
    {
        // un seme nuovo a caso: un giro nuovo (lo stesso seme ridà sempre lo stesso giro)
        if (auto* par = proc.state.getParameter ("scseed"))
            par->setValueNotifyingHost (par->convertTo0to1 ((float) juce::Random::getSystemRandom().nextInt ({ 1, 1000 })));
    };
    closeButton.onClick = [this] { if (onClose) onClose(); };
    startTimerHz (20);
}

ScenaPanel::~ScenaPanel() { stopTimer(); }

void ScenaPanel::timerCallback()
{
    const bool host = proc.hostIsPlaying.load();
    playButton.setToggleState (proc.scenaPlay.load() || host, juce::dontSendNotification);
    playButton.setButtonText (host ? "DAW" : "PLAY");
    if (isVisible()) repaint();
}

void ScenaPanel::placeRow (std::vector<K*>& row, juce::Rectangle<int> area)
{
    float units = 0;
    for (auto* k : row) units += k->combo ? 1.35f : 1.f;
    const float uw = (float) area.getWidth() / units;
    for (auto* k : row)
    {
        auto cell = area.removeFromLeft (juce::roundToInt ((k->combo ? 1.35f : 1.f) * uw)).withTrimmedTop (18);
        if (k->combo) k->box.setBounds (cell.reduced (3, 0).removeFromTop (28).translated (0, 14));
        else k->slider.setBounds (cell.reduced (1, 0));
    }
}

void ScenaPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    auto head = r.removeFromTop (30);
    closeButton.setBounds (head.removeFromRight (100));
    r.removeFromTop (8);

    topArea = r.removeFromTop (110);
    {
        auto t = topArea.withTrimmedTop (24);
        auto left = t.removeFromLeft (180);
        playButton.setBounds (left.removeFromTop (40).reduced (0, 2));
        left.removeFromTop (8);
        newButton.setBounds (left.removeFromTop (32).reduced (0, 2).removeFromLeft (120));
        t.removeFromLeft (20);
        infoArea = t.removeFromRight (420);
        t.removeFromRight (20);
        placeRow (top, t);
    }
    r.removeFromTop (14);
    auto lower = r;
    droneArea = lower.removeFromLeft (lower.getWidth() * 5 / 12);
    lower.removeFromLeft (24);
    seqArea = lower;
    {
        auto d = droneArea.withTrimmedTop (24);
        placeRow (drone, d.removeFromTop (110));
        d.removeFromTop (14);
        chordArea = d;
    }
    {
        auto s = seqArea.withTrimmedTop (24);
        placeRow (seq, s.removeFromTop (110));
        s.removeFromTop (14);
        stepArea = s;
    }
}

void ScenaPanel::paintLabels (juce::Graphics& g, std::vector<K*>& row)
{
    for (auto* k : row)
    {
        auto b = k->comp().getBounds().toFloat();
        const float topY = k->combo ? b.getY() - 32.f : b.getY() - 18.f;
        ui::paintPrinted (g, { b.getX() - 6.f, topY, b.getWidth() + 12.f, 16.f }, k->label, 13.f, juce::Justification::centred);
    }
}

void ScenaPanel::paintChord (juce::Graphics& g, juce::Rectangle<float> a)
{
    ui::paintRecess (g, a);
    auto in = a.reduced (14.f, 10.f);
    g.setFont (ui::Fonts::label (13.f));
    g.setColour (C::printDim);
    g.drawText (u8 ("ACCORDO DEL DRONE"), in.removeFromTop (16.f), juce::Justification::left, false);
    int notes[n91::Scena::maxVoices], cnt = 0;
    for (auto& v : proc.scena.viewChord) { const int n = v.load(); if (n >= 0) notes[cnt++] = n; }
    if (cnt == 0)
    {
        g.drawFittedText (u8 ("MODO DRONE O DRONE+SEQ, POI PLAY\nO UN TASTO PER SCEGLIERE LA TONICA"), in.toNearestInt(), juce::Justification::centred, 2);
        return;
    }
    // ogni voce: una barra all'altezza della sua nota, dentro tre ottave intorno alla tonica
    const int root = proc.scena.viewRoot.load();
    const float lo = (float) root - 26.f, hi = (float) root + 26.f;
    const float w = in.getWidth() / (float) n91::Scena::maxVoices;
    for (int i = 0; i < cnt; ++i)
    {
        const float y = in.getBottom() - (float) (notes[i] - lo) / (hi - lo) * in.getHeight();
        auto cell = juce::Rectangle<float> (in.getX() + w * (float) i + 6.f, y - 10.f, w - 12.f, 20.f);
        g.setColour (C::ledGreen.withAlpha (.25f));
        g.fillRect (cell.withBottom (in.getBottom()));
        ui::paintLed (g, { cell.getX() + 8.f, cell.getCentreY() }, 4.f, C::ledGreen, 1.f);
        g.setColour (C::print);
        g.setFont (ui::Fonts::display (16.f));
        g.drawText (noteName (notes[i]), cell.withTrimmedLeft (18.f), juce::Justification::left, false);
    }
}

void ScenaPanel::paintSteps (juce::Graphics& g, juce::Rectangle<float> a)
{
    ui::paintRecess (g, a);
    auto in = a.reduced (14.f, 10.f);
    g.setFont (ui::Fonts::label (13.f));
    g.setColour (C::printDim);
    g.drawText (u8 ("GIRO DELLA SEQUENZA (ACCESO = ACCENTO)"), in.removeFromTop (16.f), juce::Justification::left, false);
    const int steps = proc.scena.viewSteps.load();
    const int cur = proc.scena.viewStep.load();
    int lo = 200, hi = -1;
    for (int i = 0; i < steps; ++i) { const int v = proc.scena.viewSeq[i].load(); if (v >= 0) { lo = std::min (lo, v % 1000); hi = std::max (hi, v % 1000); } }
    if (hi < 0)
    {
        g.drawFittedText (u8 ("MODO SEQUENZA O DRONE+SEQ, POI PLAY"), in.toNearestInt(), juce::Justification::centred, 1);
        return;
    }
    lo -= 2; hi += 2;
    auto grid = in.withTrimmedBottom (16.f);
    const float w = grid.getWidth() / (float) n91::Scena::maxSteps;
    for (int i = 0; i < n91::Scena::maxSteps; ++i)
    {
        auto cell = juce::Rectangle<float> (grid.getX() + w * (float) i + 1.f, grid.getY(), w - 2.f, grid.getHeight());
        if (i >= steps) { g.setColour (C::engrave.withAlpha (.4f)); g.fillRect (cell.withTop (cell.getBottom() - 2.f)); continue; }
        g.setColour (C::engrave);
        g.fillRect (cell.withTop (cell.getBottom() - 2.f));
        const int v = proc.scena.viewSeq[i].load();
        if (v >= 0)
        {
            const int note = v % 1000;
            const bool acc = v >= 1000;
            const float y = cell.getBottom() - (float) (note - lo) / (float) std::max (1, hi - lo) * cell.getHeight();
            g.setColour ((i == cur ? C::ledAmber : C::ledBlue).withAlpha (acc ? 1.f : .45f));
            g.fillRect (juce::Rectangle<float> (cell.getX(), y - 4.f, cell.getWidth(), 8.f));
        }
        if (i == cur) ui::paintLed (g, { cell.getCentreX(), in.getBottom() - 6.f }, 3.5f, C::ledAmber, 1.f);
        else if (i % 4 == 0) { g.setColour (C::printDim); g.drawText (juce::String (i + 1), juce::Rectangle<float> (cell.getX(), in.getBottom() - 13.f, 24.f, 13.f), juce::Justification::left, false); }
    }
}

void ScenaPanel::paint (juce::Graphics& g)
{
    ui::paintChassis (g, getLocalBounds());
    auto b = getLocalBounds().toFloat().reduced (16.f, 12.f);
    ui::paintEngravedLine (g, b.getTopLeft(), b.getTopRight());
    ui::paintChip (g, juce::Rectangle<float> (b.getX(), b.getY() + 7.f, ui::chipWidth ("SCENA", 17.f), 17.f), "SCENA", 17.f);
    ui::paintPrinted (g, juce::Rectangle<float> (b.getX() + 80.f, b.getY() + 6.f, 700.f, 20.f),
                      u8 ("DRONE E SEQUENZA GENERATIVI PER TAPPETI E COLONNE SONORE"), 15.f, juce::Justification::left, C::printDim);

    auto section = [&] (juce::Rectangle<int> a, const char* title)
    {
        auto f = a.toFloat();
        ui::paintEngravedLine (g, f.getTopLeft(), f.getTopRight());
        ui::paintChip (g, juce::Rectangle<float> (f.getX(), f.getY() + 5.f, ui::chipWidth (u8 (title), 15.f), 15.f), u8 (title));
    };
    section (topArea, "TRASPORTO E TONALITÀ");
    section (droneArea, "DRONE");
    section (seqArea, "SEQUENZA");
    paintLabels (g, top);
    paintLabels (g, drone);
    paintLabels (g, seq);

    // informazioni: tonica, scala, tempo
    ui::paintRecess (g, infoArea.toFloat());
    {
        auto in = infoArea.reduced (14, 8);
        const int root = proc.scena.viewRoot.load();
        const auto scale = top[1]->box.getText();
        const bool host = proc.hostIsPlaying.load();
        const float bpm = host ? proc.hostTempo.load() : proc.state.getRawParameterValue ("sctempo")->load();
        g.setColour (C::print);
        g.setFont (ui::Fonts::thin (40.f));
        g.drawText (noteName (root), in.removeFromLeft (110), juce::Justification::centredLeft, false);
        g.setFont (ui::Fonts::label (15.f));
        auto r1 = in.removeFromTop (in.getHeight() / 2);
        g.drawText (scale + "   " + juce::String (juce::roundToInt (bpm)) + " BPM" + (host ? u8 (" (DAW)") : u8 (" (INTERNO)")), r1, juce::Justification::bottomLeft, false);
        g.setColour (C::printDim);
        g.setFont (ui::Fonts::label (13.f));
        g.drawText (u8 ("CON TASTI SU TRASPONE, UN TASTO SCEGLIE LA TONICA E AVVIA"), in, juce::Justification::topLeft, false);
    }
    paintChord (g, chordArea.toFloat());
    paintSteps (g, stepArea.toFloat());
}
