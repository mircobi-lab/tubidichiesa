#include "PluginEditor.h"
#include "MBStudioAccess.h"

namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;
using namespace tdc;

namespace
{
constexpr int W = 1320, H = 760;
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
}

// ---------------------------------------------------------------- facciata
void Facade::refresh()
{
    bool changed = false;
    for (int k = 0; k < Organ::numKeys; ++k)
    {
        for (int d = 0; d < 2; ++d)
        {
            auto& arr = d == 0 ? shown : shownPed;
            const float target = (d == 0 ? organ.keyLevel : organ.pedalLevel)[(size_t) k].load();
            const float v = arr[(size_t) k] + (target - arr[(size_t) k]) * (target > arr[(size_t) k] ? 0.6f : 0.25f);
            if (std::abs (v - arr[(size_t) k]) > 0.004f) { arr[(size_t) k] = v; changed = true; }
        }
    }
    const float w = organ.windShown.load();
    if (std::abs (w - wind) > 0.002f) { wind = w; changed = true; }
    const int sp = organ.pipesSpeaking.load();
    if (sp != speaking) { speaking = sp; changed = true; }
    if (changed) repaint();
}

void Facade::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    ui::paintRecess (g, r);
    auto in = r.reduced (10.f, 8.f);

    // manometro del mantice a destra
    auto gauge = in.removeFromRight (54.f);
    in.removeFromRight (8.f);
    g.setColour (C::printDim);
    g.setFont (ui::Fonts::label (11.f));
    g.drawText ("VENTO", gauge.removeFromTop (14.f), juce::Justification::centred);
    auto num = gauge.removeFromBottom (16.f);
    g.drawText ("CANNE " + juce::String (speaking), num.withWidth (gauge.getWidth() + 10).withX (gauge.getX() - 5), juce::Justification::centred);
    auto bar = gauge.withSizeKeepingCentre (14.f, gauge.getHeight() - 6.f);
    const int segs = 16;
    const float sh = bar.getHeight() / segs;
    // 1.0 = pressione nominale a meta' scala: sopra ambra, sotto verde
    const float lvl = juce::jlimit (0.f, 1.f, (wind - 0.6f) / 0.8f);
    for (int i = 0; i < segs; ++i)
    {
        auto seg = juce::Rectangle<float> (bar.getX(), bar.getBottom() - (i + 1) * sh + 1.f, bar.getWidth(), sh - 2.f);
        const bool on = (i + 0.5f) / segs <= lvl;
        const auto col = i >= segs * 3 / 4 ? C::ledAmber : C::ledGreen;
        g.setColour (on ? col : C::ledOff);
        g.fillRoundedRectangle (seg, 1.f);
    }
    // tacca della pressione nominale
    g.setColour (C::tick);
    const float ny = bar.getBottom() - bar.getHeight() * (0.4f / 0.8f);
    g.drawLine (bar.getX() - 6.f, ny, bar.getX() - 1.f, ny, 1.f);
    g.drawLine (bar.getRight() + 1.f, ny, bar.getRight() + 6.f, ny, 1.f);

    // canne: altezza secondo la lunghezza della canna del principale (piu' lunga a sinistra), facciata in due campate
    g.setColour (C::printDim);
    g.drawText ("FACCIATA  -  VERDE MANUALE, BLU PEDALE", in.removeFromTop (14.f), juce::Justification::centredLeft);
    in.removeFromTop (6.f);
    const float base = in.getBottom() - 4.f;
    const float top = in.getY() + 12.f;
    const float pw = in.getWidth() / (float) Organ::numKeys;
    for (int k = 0; k < Organ::numKeys; ++k)
    {
        // lunghezza ~ 1/f, in scala logaritmica: tutta l'estensione resta leggibile
        const float t = (float) k / (Organ::numKeys - 1);
        const float hgt = (base - top) * (0.14f + 0.86f * (1.f - t) * (1.f - t * 0.25f));
        const float x = in.getX() + k * pw;
        auto body = juce::Rectangle<float> (x + pw * 0.12f, base - hgt, juce::jmax (1.f, pw * 0.76f), hgt);
        const float lv = shown[(size_t) k];
        g.setColour (juce::Colour (0xff2a2c30).interpolatedWith (juce::Colour (0xff4a4c52), (k % 12 == 0) ? 1.f : 0.f));
        g.fillRect (body);
        if (lv > 0.01f)
        {
            g.setColour (C::ledGreen.withAlpha (0.18f * lv));
            g.fillRect (body.expanded (pw * 0.6f, 2.f));
            g.setColour (C::ledGreen.withAlpha (0.35f + 0.65f * lv));
            g.fillRect (body);
        }
        const float pv = shownPed[(size_t) k];   // canne del pedale: in blu
        if (pv > 0.01f)
        {
            g.setColour (C::ledBlue.withAlpha (0.18f * pv));
            g.fillRect (body.expanded (pw * 0.6f, 2.f));
            g.setColour (C::ledBlue.withAlpha (0.35f + 0.65f * pv));
            g.fillRect (body.withTrimmedTop (body.getHeight() * 0.5f * (1.f - pv)));
        }
        // bocca
        g.setColour (juce::Colour (0xff050506));
        g.fillRect (body.getX(), base - juce::jmin (hgt * 0.25f, 10.f), body.getWidth(), 1.5f);
    }
    // ottave
    g.setColour (C::printDim);
    g.setFont (ui::Fonts::label (10.f));
    for (int k = 0; k < Organ::numKeys; k += 12)
        g.drawText ("C" + juce::String (k / 12 - 1), juce::Rectangle<float> (in.getX() + k * pw, in.getY(), 30.f, 11.f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- pannello
TubiDiChiesaEditor::Knob& TubiDiChiesaEditor::knob (const char* id, const juce::String& label)
{
    auto* k = knobs.add (new Knob());
    k->label = label;
    k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 15);
    addAndMakeVisible (k->s);
    k->a = ui::attach<APVTS::SliderAttachment> (proc.params, id, k->s);
    mbstudio::midi::tag (k->s, id);
    return *k;
}

juce::TextButton* TubiDiChiesaEditor::stopButton (juce::OwnedArray<juce::TextButton>& arr, const char* id, const juce::String& text, const char* led)
{
    auto* b = arr.add (new juce::TextButton (text));
    b->setClickingTogglesState (true);
    b->getProperties().set ("ledColour", led);
    addAndMakeVisible (b);
    stopAttach.add (ui::attach<APVTS::ButtonAttachment> (proc.params, id, *b).release());
    mbstudio::midi::tag (*b, id);
    return b;
}

TubiDiChiesaEditor::TubiDiChiesaEditor (TubiDiChiesaProcessor& p)
    : AudioProcessorEditor (p), proc (p), facade (p.organ),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
      pedalKeyboard (p.pedalKeyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
      midiButtons (p.midiMap), midiOverlay (p.midiMap)
{
    setLookAndFeel (&lnf);

    // registri: tiranti come tasti in gomma col LED
    for (int s = 0; s < firstPedalStop; ++s)
        stopButton (stopButtons, stopIds[s], u8 (stopName (s)), s == tromba8 ? "ffff3b30" : "ff3ee05c");
    stopButton (stopButtons, "tremolo", "TREMOLO", "ffffb020");
    for (int s = firstPedalStop; s < numStops; ++s)
        stopButton (pedalButtons, stopIds[s], u8 (stopName (s)), s == trombone8 ? "ffff3b30" : "ff3d8bff");
    stopButton (pedalButtons, "tirapedale", "TIRA PEDALE", "ffffb020");
    auto fillChoice = [this] (juce::ComboBox& box, const char* id)
    {
        if (auto* par = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (id))) box.addItemList (par->choices, 1);
        addAndMakeVisible (box);
        mbstudio::midi::tag (box, id);
    };
    fillChoice (pedChannelBox, "pedalecanale");
    pedChannelAttach = ui::attach<APVTS::ComboBoxAttachment> (proc.params, "pedalecanale", pedChannelBox);
    fillChoice (splitBox, "pedalesplit");
    splitAttach = ui::attach<APVTS::ComboBoxAttachment> (proc.params, "pedalesplit", splitBox);

    // SoundFont
    sfOnButton.setClickingTogglesState (true);
    sfOnButton.getProperties().set ("ledColour", "ff3d8bff");
    addAndMakeVisible (sfOnButton);
    sfOnAttach = ui::attach<APVTS::ButtonAttachment> (proc.params, "sfattivo", sfOnButton);
    mbstudio::midi::tag (sfOnButton, "sfattivo");
    fillChoice (sfOctBox, "sfottava");
    sfOctAttach = ui::attach<APVTS::ComboBoxAttachment> (proc.params, "sfottava", sfOctBox);
    sfOctBox.setTitle ("SoundFont ottava");
    addAndMakeVisible (sfLevel);
    sfLevel.setTitle ("SoundFont livello");
    sfLevelAttach = ui::attach<APVTS::SliderAttachment> (proc.params, "sflivello", sfLevel);
    mbstudio::midi::tag (sfLevel, "sflivello");
    for (auto* b : { &sfManBox, &sfPedBox }) addAndMakeVisible (*b);
    sfManBox.setTitle ("SoundFont preset manuale");
    sfPedBox.setTitle ("SoundFont preset pedale");
    sfManBox.onChange = [this] { if (sfManBox.getSelectedId() > 0) proc.soundFont.setPreset (0, sfManBox.getSelectedId() - 2); };
    sfPedBox.onChange = [this] { if (sfPedBox.getSelectedId() > 0) proc.soundFont.setPreset (1, sfPedBox.getSelectedId() - 2); };
    for (auto* b : { &sfLoadButton, &sfClearButton }) addAndMakeVisible (*b);
    sfLoadButton.setTitle ("Carica una SoundFont");
    sfLoadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Carica SoundFont", proc.soundFont.currentFile().existsAsFile() ? proc.soundFont.currentFile()
                                                       : juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.sf2;*.sf3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            if (! fc.getResult().existsAsFile()) return;
            juce::String err;
            sfError = proc.loadSoundFont (fc.getResult(), err) ? juce::String() : err;
            refreshSoundFont();
            repaint();
        });
    };
    sfClearButton.onClick = [this] { proc.clearSoundFont(); sfError.clear(); refreshSoundFont(); repaint(); };

    sections.push_back ({ "MANTICE", { &knob ("vento", "PRESSIONE").s, &knob ("ventovivo", "VENTO VIVO").s }, 180, {} });
    sections.push_back ({ "TREMOLO", { &knob ("tremvel", u8 ("VELOCITÀ")).s, &knob ("tremprof", u8 ("PROFONDITÀ")).s }, 180, {} });
    sections.push_back ({ "CANNE", { &knob ("spunto", "SPUNTO").s, &knob ("soffio", "SOFFIO").s }, 180, {} });
    sections.push_back ({ "CHIESA", { &knob ("chiesa", "RIVERBERO").s, &knob ("ampiezza", "AMPIEZZA").s, &knob ("stereo", "STEREO").s }, 260, {} });
    if (auto* par = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter ("temperamento")))
        temperBox.addItemList (par->choices, 1);
    addAndMakeVisible (temperBox);
    temperAttach = ui::attach<APVTS::ComboBoxAttachment> (proc.params, "temperamento", temperBox);
    mbstudio::midi::tag (temperBox, "temperamento");
    sections.push_back ({ "ACCORDATURA", { &knob ("corista", "CORISTA LA").s, &temperBox }, 230, {} });
    sections.push_back ({ "USCITA", { &knob ("espressione", "ESPRESSIONE").s, &knob ("volume", "VOLUME").s }, 180, {} });

    addAndMakeVisible (facade);

    addAndMakeVisible (presetBox);
    presetBox.setTitle ("Combinazioni");
    presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0 && id - 1 != proc.getCurrentProgram()) { proc.setCurrentProgram (id - 1); repaint(); } };
    for (auto* b : { &prevButton, &nextButton, &loadButton, &saveButton, &panicButton }) addAndMakeVisible (*b);
    prevButton.setTitle ("Combinazione precedente");
    nextButton.setTitle ("Combinazione successiva");
    prevButton.onClick = [this] { proc.setCurrentProgram (juce::jmax (0, proc.getCurrentProgram() - 1)); refreshPresets(); repaint(); };
    nextButton.onClick = [this] { proc.setCurrentProgram (juce::jmin (proc.getNumPrograms() - 1, proc.getCurrentProgram() + 1)); refreshPresets(); repaint(); };
    panicButton.getProperties().set ("led", true);
    panicButton.getProperties().set ("ledColour", "ffff3b30");
    panicButton.onClick = [this] { proc.requestPanic(); proc.keyboardState.allNotesOff (0); panicFlash = 15; };
    saveButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Salva combinazione", presetFolder().getChildFile (proc.currentName.toLowerCase() + ".tdc"), "*.tdc");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
        { if (fc.getResult() != juce::File()) proc.savePreset (fc.getResult().withFileExtension ("tdc")); repaint(); });
    };
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Carica combinazione", presetFolder(), "*.tdc");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        { if (fc.getResult().existsAsFile()) proc.loadPreset (fc.getResult()); repaint(); });
    };
    addAndMakeVisible (midiButtons);

    // tastiera di tutta l'estensione MIDI: 128 tasti, da DO-1 a SOL9
    keyboard.setAvailableRange (0, 127);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, C::ledGreen.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, C::ledBlue.withAlpha (0.25f));
    addAndMakeVisible (keyboard);
    // pedaliera: 32 tasti da DO1 a SOL3, come le pedaliere da organo (dal MIDI suonano tutti i 128)
    pedalKeyboard.setAvailableRange (24, 55);
    pedalKeyboard.setOctaveForMiddleC (4);
    pedalKeyboard.setMidiChannel (proc.pedalChannel());
    pedalKeyboard.setMidiChannelsToDisplay (1 << (proc.pedalChannel() - 1));
    keyboard.setMidiChannel (proc.pedalChannel() == 1 ? 2 : 1);
    keyboard.setMidiChannelsToDisplay (0xffff & ~(1 << (proc.pedalChannel() - 1)));
    pedalKeyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, C::ledBlue.withAlpha (0.6f));
    pedalKeyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, C::ledBlue.withAlpha (0.25f));
    addAndMakeVisible (pedalKeyboard);
    refreshSoundFont();

    addAndMakeVisible (midiOverlay);     // per ultimo: sopra a tutto
    refreshPresets();
    setSize (W, H);
    ui::makeAccessible (*this);
    ui::installStandaloneMenu ("https://github.com/mircobi-lab/tubidichiesa#readme");
    startTimerHz (30);
}

TubiDiChiesaEditor::~TubiDiChiesaEditor() { setLookAndFeel (nullptr); }

void TubiDiChiesaEditor::refreshPresets()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("COMBINAZIONI");
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void TubiDiChiesaEditor::refreshSoundFont()
{
    const auto list = proc.soundFont.presets();
    sfShownFile = proc.soundFont.currentFile();
    sfName = proc.soundFont.isLoaded() ? sfShownFile.getFileName() : juce::String ("NESSUN FILE");
    for (int d = 0; d < 2; ++d)
    {
        auto& box = d == 0 ? sfManBox : sfPedBox;
        box.clear (juce::dontSendNotification);
        box.addItem (d == 0 ? "MANUALE: SPENTO" : "PEDALE: SPENTO", 1);
        for (size_t i = 0; i < list.size(); ++i)
            box.addItem (juce::String (list[i].bank).paddedLeft ('0', 3) + ":" + juce::String (list[i].number).paddedLeft ('0', 3) + "  " + list[i].name, (int) i + 2);
        box.setSelectedId (proc.soundFont.preset (d) + 2, juce::dontSendNotification);
        box.setEnabled (! list.empty());
    }
    sfClearButton.setEnabled (proc.soundFont.isLoaded());
}

void TubiDiChiesaEditor::timerCallback()
{
    if (proc.soundFont.currentFile() != sfShownFile) refreshSoundFont();
    if (pedalKeyboard.getMidiChannel() != proc.pedalChannel())
    {
        // ogni tastiera a schermo mostra solo le note della sua divisione
        const int ch = proc.pedalChannel();
        pedalKeyboard.setMidiChannel (ch);
        pedalKeyboard.setMidiChannelsToDisplay (1 << (ch - 1));
        keyboard.setMidiChannel (ch == 1 ? 2 : 1);
        keyboard.setMidiChannelsToDisplay (0xffff & ~(1 << (ch - 1)));
        repaint();
    }
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) refreshPresets();
    if (panicFlash > 0) { --panicFlash; panicButton.setToggleState (panicFlash > 0, juce::dontSendNotification); }
    facade.refresh();
}

void TubiDiChiesaEditor::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    header = r.removeFromTop (54);
    {
        auto h = header;
        panicButton.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 30)); h.removeFromRight (12);
        midiButtons.setBounds (h.removeFromRight (208).withSizeKeepingCentre (208, 30)); h.removeFromRight (18);
        saveButton.setBounds (h.removeFromRight (76).withSizeKeepingCentre (76, 30)); h.removeFromRight (6);
        loadButton.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 30)); h.removeFromRight (12);
        nextButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 30));
        presetBox.setBounds (h.removeFromRight (280).withSizeKeepingCentre (280, 30));
        prevButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 30));
    }
    r.removeFromTop (10);
    // in basso: pedaliera e tastiera
    {
        auto pk = r.removeFromBottom (54);
        const int whiteKeys = 19;                       // DO1-SOL3
        const int pw = 600;
        pedalKeysArea = pk.withSizeKeepingCentre (pw, pk.getHeight());
        pedalKeyboard.setBounds (pedalKeysArea);
        pedalKeyboard.setKeyWidth ((float) pw / whiteKeys);
        r.removeFromBottom (8);
    }
    keyboard.setBounds (r.removeFromBottom (84));
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 75.f);     // 75 tasti bianchi: tutta l'estensione MIDI
    r.removeFromBottom (12);

    const int leftW = 6 * 134 + 5 * 8;
    auto top = r.removeFromTop (226);
    stopsArea = top.removeFromLeft (leftW);
    top.removeFromLeft (16);
    facadeArea = top;
    facade.setBounds (facadeArea.withTrimmedTop (28));
    {
        auto a = stopsArea.withTrimmedTop (34);
        const int bw = 134, bh = 44, gap = 8;
        for (int i = 0; i < stopButtons.size(); ++i)
        {
            const int row = i / 6, col = i % 6;
            stopButtons[i]->setBounds (a.getX() + col * (bw + gap), a.getY() + row * (bh + 30), bw, bh);
        }
    }

    r.removeFromTop (10);
    auto mid = r.removeFromTop (112);
    pedalArea = mid.removeFromLeft (leftW);
    mid.removeFromLeft (16);
    sfArea = mid;
    {
        auto a = pedalArea.withTrimmedTop (34);
        const int bw = 124, bh = 44, gap = 8;
        for (int i = 0; i < pedalButtons.size(); ++i)
            pedalButtons[i]->setBounds (a.getX() + i * (bw + gap), a.getY(), bw, bh);
        const int cx = a.getX() + 5 * (bw + gap) + 10;
        pedChannelBox.setBounds (cx, a.getY() + 16, 70, 28);
        splitBox.setBounds (cx + 82, a.getY() + 16, a.getRight() - (cx + 82), 28);
    }
    {
        auto a = sfArea.withTrimmedTop (34);
        auto row1 = a.removeFromTop (28);
        sfOnButton.setBounds (row1.removeFromLeft (118)); row1.removeFromLeft (8);
        sfLoadButton.setBounds (row1.removeFromLeft (80)); row1.removeFromLeft (6);
        sfClearButton.setBounds (row1.removeFromLeft (66));
        a.removeFromTop (20);
        auto row2 = a.removeFromTop (28);
        sfManBox.setBounds (row2.removeFromLeft (140)); row2.removeFromLeft (6);
        sfPedBox.setBounds (row2.removeFromLeft (140)); row2.removeFromLeft (6);
        sfOctBox.setBounds (row2.removeFromLeft (52)); row2.removeFromLeft (6);
        sfLevel.setBounds (row2);
    }

    r.removeFromTop (10);
    knobsArea = r;
    int x = r.getX();
    for (auto& s : sections)
    {
        s.area = { x, r.getY(), s.width, r.getHeight() };
        x += s.width + 14;
        auto a = s.area.withTrimmedTop (30);
        const int n = (int) s.items.size();
        const int cw = s.area.getWidth() / n;
        for (int i = 0; i < n; ++i)
        {
            auto cell = juce::Rectangle<int> (a.getX() + i * cw, a.getY() + 16, cw, a.getHeight() - 16);
            if (auto* cb = dynamic_cast<juce::ComboBox*> (s.items[(size_t) i]))
                cb->setBounds (cell.withSizeKeepingCentre (cw - 10, 28).withY (cell.getY() + 26));
            else
                s.items[(size_t) i]->setBounds (cell.withSizeKeepingCentre (juce::jmin (cw - 8, 78), juce::jmin (cell.getHeight(), 92)).withY (cell.getY()));
        }
    }
    midiOverlay.setBounds (getLocalBounds());
}

void TubiDiChiesaEditor::paint (juce::Graphics& g)
{
    ui::paintChassis (g, getLocalBounds());
    ui::paintBrand (g, header.toFloat().withWidth (420.f).withSizeKeepingCentre (420.f, 34.f), "TUBI DI CHIESA");
    ui::paintEngravedLine (g, { 14.f, (float) header.getBottom() + 4.f }, { (float) getWidth() - 14.f, (float) header.getBottom() + 4.f });

    auto chipAt = [&] (juce::Rectangle<int> area, const juce::String& t)
    {
        ui::paintEngravedLine (g, { (float) area.getX(), (float) area.getY() + 2.f }, { (float) area.getRight(), (float) area.getY() + 2.f });
        ui::paintChip (g, juce::Rectangle<float> ((float) area.getX(), (float) area.getY() + 8.f, ui::chipWidth (t, 18.f), 18.f), t);
    };
    chipAt (stopsArea, "MANUALE");
    chipAt (facadeArea, "MANTICE E CANNE");
    chipAt (pedalArea, "PEDALE");
    chipAt (sfArea, "SOUNDFONT");
    {
        g.setFont (ui::Fonts::label (11.f));
        g.setColour (C::printDim);
        for (int i = 0; i < pedalButtons.size(); ++i)
        {
            auto b = pedalButtons[i]->getBounds();
            const char* tags[] = { "PRINCIPALE", "CANNE TAPPATE", "PRINCIPALE", "ANCIA", "MANUALE AL PEDALE" };
            g.drawText (tags[juce::jmin (i, 4)], b.withY (b.getBottom() + 3).withHeight (14), juce::Justification::centred);
        }
        g.drawText ("CANALE MIDI", pedChannelBox.getBounds().withY (pedChannelBox.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("PEDALE DALLA TASTIERA", splitBox.getBounds().withY (splitBox.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("PRESET MANUALE", sfManBox.getBounds().withY (sfManBox.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("PRESET PEDALE", sfPedBox.getBounds().withY (sfPedBox.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("OTTAVA", sfOctBox.getBounds().withY (sfOctBox.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        g.drawText ("LIVELLO", sfLevel.getBounds().withY (sfLevel.getY() - 16).withHeight (14), juce::Justification::centredLeft);
        auto nameArea = juce::Rectangle<int> (sfClearButton.getRight() + 10, sfClearButton.getY(), sfArea.getRight() - sfClearButton.getRight() - 10, 28);
        ui::paintRecess (g, nameArea.toFloat());
        g.setColour (sfError.isNotEmpty() ? C::ledRed : C::print);
        g.drawText (sfError.isNotEmpty() ? sfError : sfName.toUpperCase(), nameArea.reduced (8, 0), juce::Justification::centredLeft, true);
        g.setColour (C::printDim);
        g.drawText ("PEDALIERA  -  CANALE " + juce::String (proc.pedalChannel()), juce::Rectangle<int> (14, pedalKeysArea.getY(), pedalKeysArea.getX() - 28, pedalKeysArea.getHeight()),
                    juce::Justification::centredRight);
    }

    // sotto i tiranti: il tipo di canna, come le targhette degli organi
    g.setFont (ui::Fonts::label (11.f));
    g.setColour (C::printDim);
    for (int i = 0; i < stopButtons.size(); ++i)
    {
        juce::String tag;
        if (i == firstPedalStop) tag = "ONDULAZIONE DEL VENTO";
        else switch (i)
        {
            case bordone16: case tappato8: tag = "CANNE TAPPATE"; break;
            case flauto4: case flautoXII: tag = "FLAUTO APERTO"; break;
            case voceUmana8: tag = "SOPRANI, BATTENTE"; break;
            case ripieno: tag = "XXII XXVI XXIX"; break;
            case tromba8: tag = "ANCIA"; break;
            default: tag = "PRINCIPALE"; break;
        }
        auto b = stopButtons[i]->getBounds();
        g.drawText (tag, b.withY (b.getBottom() + 3).withHeight (14), juce::Justification::centred);
    }

    for (auto& s : sections)
    {
        chipAt (s.area, s.title);
        g.setFont (ui::Fonts::label (12.f));
        g.setColour (C::print);
        const int n = (int) s.items.size();
        const int cw = s.area.getWidth() / n;
        for (int i = 0; i < n; ++i)
        {
            juce::String label;
            if (auto* sl = dynamic_cast<juce::Slider*> (s.items[(size_t) i]))
                for (auto* k : knobs) if (&k->s == sl) label = k->label;
            if (s.items[(size_t) i] == &temperBox) label = "TEMPERAMENTO";
            g.drawText (label, juce::Rectangle<int> (s.area.getX() + i * cw, s.area.getY() + 30, cw, 14), juce::Justification::centred);
        }
    }
    ui::paintLogo (g, juce::Rectangle<float> ((float) getWidth() - 200.f, (float) pedalKeysArea.getCentreY() - 10.f, 186.f, 20.f), false, ui::Imprint::debossed,
                   juce::Justification::centredRight);
}
