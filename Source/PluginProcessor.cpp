#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace tdc
{
const char* const stopIds[numStops] = { "bordone16", "principale8", "tappato8", "voceumana8", "ottava4", "flauto4",
                                        "flautoxii", "xv", "xix", "ripieno", "tromba8",
                                        "contrabbasso16", "subbasso16", "ottavabasso8", "trombone8" };
namespace
{
using APVTS = juce::AudioProcessorValueTreeState;
const char* floatIds[] = { "vento", "ventovivo", "tremvel", "tremprof", "spunto", "soffio", "chiesa", "ampiezza", "stereo",
                           "corista", "espressione", "volume", "sflivello" };
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto ten = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.f, 1); })
                                              .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 10.f; });
    auto F = [&] (const char* id, const char* name, float def) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.f, 1.f), def, ten)); };
    auto B = [&] (const char* id, const String& name, bool def) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    for (int s = 0; s < numStops; ++s) B (stopIds[s], String ("Registro ") + stopName (s), s == principale8 || s == subbasso16);
    B ("tremolo", "Tremolo", false);
    B ("tirapedale", "Tira pedale", false);
    StringArray chans;
    for (int ch = 1; ch <= 16; ++ch) chans.add (String (ch));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "pedalecanale", 1 }, "Pedaliera canale MIDI", chans, 1));
    StringArray splits { "NESSUNA" };
    const char* names[] = { "DO", "DO#", "RE", "MIb", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "SIb", "SI" };
    for (int k = 24; k <= 60; ++k) splits.add (String ("SOTTO ") + names[k % 12] + String (k / 12 - 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "pedalesplit", 1 }, "Pedale dalla tastiera", splits, 0));
    B ("sfattivo", "SoundFont attiva", false);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "sflivello", 1 }, "SoundFont livello", NormalisableRange<float> (0.f, 1.f), 0.6f, ten));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "sfottava", 1 }, "SoundFont ottava", StringArray { "-2", "-1", "0", "+1", "+2" }, 2));
    F ("vento", "Pressione del vento", 0.5f);
    F ("ventovivo", "Vento vivo", 0.4f);
    F ("tremvel", "Tremolo velocita", 0.45f);
    F ("tremprof", "Tremolo profondita", 0.45f);
    F ("spunto", "Spunto", 0.5f);
    F ("soffio", "Soffio", 0.3f);
    F ("chiesa", "Chiesa", 0.35f);
    F ("ampiezza", "Ampiezza della chiesa", 0.6f);
    F ("stereo", "Larghezza stereo", 0.7f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "corista", 1 }, "Corista LA", NormalisableRange<float> (415.f, 466.f, 0.1f), 440.f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz")));
    StringArray temps;
    for (int t = 0; t < numTemperaments; ++t) temps.add (temperamentName (t));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "temperamento", 1 }, "Temperamento", temps, 0));
    F ("espressione", "Cassa espressiva", 1.f);
    F ("volume", "Volume", 0.55f);
    return l;
}

namespace
{
void set (APVTS& s, const juce::String& id, float plain)
{
    if (auto* p = s.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (plain));
}
}

// Combinazioni: registrazioni d'uso nella prassi organistica italiana. Cambiano solo i registri e il
// tremolo; vento, chiesa e accordatura restano come li ha messi chi suona.
std::vector<Preset> factoryPresets()
{
    std::vector<Preset> v;
    // il pedale segue la registrazione: piano col subbasso, pieno col contrabbasso e il tira pedale
    auto add = [&] (const char* name, std::initializer_list<int> stops, bool trem = false)
    {
        std::vector<int> copy (stops);
        const bool pieno = std::find (copy.begin(), copy.end(), (int) ripieno) != copy.end();
        const bool reed = std::find (copy.begin(), copy.end(), (int) tromba8) != copy.end();
        if (pieno) { copy.push_back (contrabbasso16); copy.push_back (ottavaBasso8); }
        else copy.push_back (subbasso16);
        if (pieno && reed) copy.push_back (trombone8);
        v.push_back ({ name, [copy, trem, pieno] (APVTS& s)
        {
            for (int i = 0; i < numStops; ++i) set (s, stopIds[i], std::find (copy.begin(), copy.end(), i) != copy.end() ? 1.f : 0.f);
            set (s, "tremolo", trem ? 1.f : 0.f);
            set (s, "tirapedale", pieno ? 1.f : 0.f);
        } });
    };
    add ("PRINCIPALE",               { principale8 });
    add ("PRINCIPALE E OTTAVA",      { principale8, ottava4 });
    add ("RIPIENO",                  { principale8, ottava4, decimaquinta, decimanona, ripieno });
    add ("RIPIENO COL BORDONE",      { bordone16, principale8, ottava4, decimaquinta, decimanona, ripieno });
    add ("PIENO CON TROMBA",         { bordone16, principale8, ottava4, decimaquinta, decimanona, ripieno, tromba8 });
    add ("VOCE UMANA",               { principale8, voceUmana8 });
    add ("FLAUTI 8' E 4'",           { tappato8, flauto4 });
    add ("FLAUTO IN VIII SOLO",      { flauto4 });
    add ("CORNETTO",                 { tappato8, flauto4, flautoXII, decimaquinta });
    add ("FONDI 16' 8'",             { bordone16, principale8, tappato8 });
    add ("TAPPATO COL TREMOLO",      { tappato8 }, true);
    add ("TROMBA SOLA",              { tromba8 });
    add ("TROMBA E PRINCIPALE",      { principale8, tromba8 });
    add ("CONCERTO DI FLAUTI",       { tappato8, flauto4, flautoXII });
    add ("TUTTI",                    { bordone16, principale8, tappato8, ottava4, flauto4, flautoXII, decimaquinta, decimanona, ripieno, tromba8 });
    return v;
}

juce::File presetFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MBStudio91").getChildFile ("Tubi di Chiesa");
    f.createDirectory();
    return f;
}
}

using namespace tdc;

TubiDiChiesaProcessor::TubiDiChiesaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "TubiDiChiesa", createLayout()),
      midiMap (*this, "TubiDiChiesa")
{
    for (auto* id : stopIds) raw[id] = params.getRawParameterValue (id);
    for (auto* id : floatIds) raw[id] = params.getRawParameterValue (id);
    for (auto* id : { "tremolo", "tirapedale", "pedalecanale", "pedalesplit", "sfattivo", "sfottava" }) raw[id] = params.getRawParameterValue (id);
    events.reserve (4096);
    raw["temperamento"] = params.getRawParameterValue ("temperamento");
    presets = factoryPresets();
    // banchi per i profili dei controller: A manopole, B seconda riga, C fader (registri), D extra
    midiMap.setBanks ({ juce::StringArray { "vento", "ventovivo", "spunto", "soffio", "tremvel", "tremprof", "chiesa", "volume" },
                        juce::StringArray { "ampiezza", "stereo", "espressione", "corista", "temperamento", "tremolo", "ripieno", "tromba8" },
                        juce::StringArray { "bordone16", "principale8", "tappato8", "voceumana8", "ottava4", "flauto4", "flautoxii", "xv" },
                        juce::StringArray { "xix", "ripieno", "tromba8", "contrabbasso16", "subbasso16", "ottavabasso8", "trombone8", "tirapedale" } });
}

bool TubiDiChiesaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TubiDiChiesaProcessor::prepareToPlay (double sampleRate, int block)
{
    organ.prepare (sampleRate, juce::jmax (32, block));
    organ.setParams (readParams());
    soundFont.prepare (sampleRate, juce::jmax (32, block));
    sfL.assign ((size_t) juce::jmax (32, block) * 2, 0.f);
    sfR.assign ((size_t) juce::jmax (32, block) * 2, 0.f);
    for (auto& r : route) r.fill (-1);
}

Params TubiDiChiesaProcessor::readParams()
{
    Params s;
    for (int i = 0; i < numStops; ++i) s.stops[(size_t) i] = p (stopIds[i]) > 0.5f;
    s.wind = p ("vento"); s.windLive = p ("ventovivo");
    s.tremolo = p ("tremolo") > 0.5f; s.tremRate = p ("tremvel"); s.tremDepth = p ("tremprof");
    s.chiff = p ("spunto"); s.air = p ("soffio");
    s.church = p ("chiesa"); s.size = p ("ampiezza"); s.width = p ("stereo");
    s.tuneA = p ("corista"); s.temperament = juce::roundToInt (p ("temperamento"));
    s.expression = p ("espressione"); s.volume = p ("volume");
    s.tiraPedale = p ("tirapedale") > 0.5f;
    return s;
}

void TubiDiChiesaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    pedalKeyboardState.processNextMidiBuffer (midi, 0, n, true);
    midiMap.process (midi);
    const bool panicNow = panicRequested.exchange (false);
    if (panicNow) { organ.panic(); for (auto& r : route) r.fill (-1); }
    organ.setParams (readParams());

    // 1. smistamento: canale della pedaliera -> pedale; con la divisione attiva anche i tasti bassi del manuale
    const int pedCh = pedalChannel();
    const int splitIdx = juce::roundToInt (p ("pedalesplit"));
    const int split = splitIdx > 0 ? 23 + splitIdx : -1;
    events.clear();
    for (const auto meta : midi)
    {
        if (events.size() >= events.capacity()) break;   // mai allocare nel thread audio
        const auto m = meta.getMessage();
        const int pos = juce::jlimit (0, n, meta.samplePosition);
        const int ch = juce::jlimit (1, 16, m.getChannel());
        if (m.isNoteOn())
        {
            const int key = m.getNoteNumber();
            const int div = (ch == pedCh || (split > 0 && key < split)) ? pedale : manuale;
            route[(size_t) ch - 1][(size_t) key] = (int8_t) div;
            events.push_back ({ pos, evOn, key, div, m.getFloatVelocity() });
        }
        else if (m.isNoteOff())
        {
            const int key = m.getNoteNumber();
            int div = route[(size_t) ch - 1][(size_t) key];
            if (div < 0) div = (ch == pedCh || (split > 0 && key < split)) ? pedale : manuale;
            route[(size_t) ch - 1][(size_t) key] = -1;
            events.push_back ({ pos, evOff, key, div, 0.f });
        }
        else if (m.isSustainPedalOn() || m.isSustainPedalOff()) events.push_back ({ pos, evSustain, m.isSustainPedalOn() ? 1 : 0, 0, 0.f });
        else if (m.isController() && m.getControllerNumber() == 1) events.push_back ({ pos, evWheel, m.getControllerValue(), 0, 0.f });
        else if (m.isController() && m.getControllerNumber() == 11) events.push_back ({ pos, evExpr, m.getControllerValue(), 0, 0.f });
        else if (m.isAllSoundOff() || m.isAllNotesOff() || m.isResetAllControllers()) events.push_back ({ pos, evPanic, 0, 0, 0.f });
    }

    // 2. SoundFont: suona nei buffer sfL/sfR, che entrano nell'organo prima della cassa espressiva e della chiesa
    const bool sfOn = p ("sfattivo") > 0.5f;
    const int shift = 12 * (juce::roundToInt (p ("sfottava")) - 2);
    const float sfGain = 2.f * p ("sflivello") * p ("sflivello");
    bool sfPlaying = false;
    if ((int) sfL.size() >= n && soundFont.begin ((float) (12.0 * std::log2 (p ("corista") / 440.0))))
    {
        if (panicNow) soundFont.allOff (true);
        int pos = 0;
        for (const auto& e : events)
        {
            if (e.pos > pos) { soundFont.render (sfL.data() + pos, sfR.data() + pos, e.pos - pos, sfGain); pos = e.pos; }
            if (e.type == evOn && sfOn) soundFont.noteOn (e.div, e.key + shift, e.vel);
            else if (e.type == evOff) soundFont.noteOff (e.div, e.key + shift);
            else if (e.type == evSustain) soundFont.sustain (e.key != 0);
            else if (e.type == evPanic) soundFont.allOff (true);
        }
        if (pos < n) soundFont.render (sfL.data() + pos, sfR.data() + pos, n - pos, sfGain);
        soundFont.end();
        sfPlaying = true;
    }

    // 3. canne
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    const float* aL = sfPlaying ? sfL.data() : nullptr;
    const float* aR = sfPlaying ? sfR.data() : nullptr;
    int done = 0;
    for (const auto& e : events)
    {
        if (e.pos > done) { organ.render (L + done, R + done, e.pos - done, aL ? aL + done : nullptr, aR ? aR + done : nullptr); done = e.pos; }
        // l'organo non ha dinamica al tasto: la velocita' non conta, come sulle canne vere
        switch (e.type)
        {
            case evOn: organ.noteOn (e.key, e.div); break;
            case evOff: organ.noteOff (e.key, e.div); break;
            case evSustain: organ.sustain (e.key != 0); break;
            case evWheel: organ.modWheel (e.key / 127.f); break;
            case evExpr: organ.expressionCC (e.key / 127.f); break;
            case evPanic: organ.panic(); break;
            default: break;
        }
    }
    if (done < n) organ.render (L + done, R + done, n - done, aL ? aL + done : nullptr, aR ? aR + done : nullptr);
}

bool TubiDiChiesaProcessor::loadSoundFont (const juce::File& f, juce::String& error)
{
    if (! soundFont.loadFile (f, error)) return false;
    if (auto* par = params.getParameter ("sfattivo")) par->setValueNotifyingHost (1.f);
    return true;
}

void TubiDiChiesaProcessor::clearSoundFont()
{
    soundFont.unload();
    soundFont.setPreset (0, -1);
    soundFont.setPreset (1, -1);
    if (auto* par = params.getParameter ("sfattivo")) par->setValueNotifyingHost (0.f);
}

void TubiDiChiesaProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    current = index;
    presets[(size_t) index].apply (params);
    currentName = presets[(size_t) index].name;
}

const juce::String TubiDiChiesaProcessor::getProgramName (int index)
{
    return index >= 0 && index < (int) presets.size() ? presets[(size_t) index].name : juce::String();
}

void TubiDiChiesaProcessor::replaceAll (const juce::ValueTree& t)
{
    auto copy = t.createCopy();
    if (auto mm = copy.getChildWithName ("MIDIMAP"); mm.isValid())
    {
        midiMap.fromValueTree (mm);
        copy.removeChild (mm, nullptr);
    }
    params.replaceState (copy);
    for (auto* par : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par))
            if (auto* v = params.getRawParameterValue (rp->paramID))
                rp->setValueNotifyingHost (rp->convertTo0to1 (v->load()));
}

bool TubiDiChiesaProcessor::savePreset (const juce::File& f)
{
    auto st = params.copyState();
    st.removeChild (st.getChildWithName ("MIDIMAP"), nullptr);
    auto xml = st.createXml();
    if (xml == nullptr) return false;
    currentName = f.getFileNameWithoutExtension().toUpperCase();
    return xml->writeTo (f);
}

bool TubiDiChiesaProcessor::loadPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return false;
    auto t = juce::ValueTree::fromXml (*xml);
    t.removeChild (t.getChildWithName ("MIDIMAP"), nullptr);   // le combinazioni non toccano la mappa MIDI
    params.replaceState (t);
    for (auto* par : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par))
            if (auto* v = params.getRawParameterValue (rp->paramID))
                rp->setValueNotifyingHost (rp->convertTo0to1 (v->load()));
    currentName = f.getFileNameWithoutExtension().toUpperCase();
    return true;
}

void TubiDiChiesaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto st = params.copyState();
    st.removeChild (st.getChildWithName ("MIDIMAP"), nullptr);
    st.appendChild (midiMap.toValueTree(), nullptr);
    juce::XmlElement xml ("TUBIDICHIESA");
    xml.addChildElement (st.createXml().release());
    xml.setAttribute ("program", current);
    xml.setAttribute ("name", currentName);
    xml.setAttribute ("soundfont", soundFont.currentFile().getFullPathName());
    xml.setAttribute ("sfManuale", soundFont.preset (0));
    xml.setAttribute ("sfPedale", soundFont.preset (1));
    copyXmlToBinary (xml, dest);
}

void TubiDiChiesaProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("TUBIDICHIESA")) return;
    current = juce::jlimit (0, (int) presets.size() - 1, xml->getIntAttribute ("program", 0));
    currentName = xml->getStringAttribute ("name", "PRINCIPALE");
    if (auto* c = xml->getChildByName (params.state.getType())) replaceAll (juce::ValueTree::fromXml (*c));
    // la SoundFont si ricarica dal suo percorso; se il file non c'e' piu' l'organo suona lo stesso
    const juce::String sf = xml->getStringAttribute ("soundfont");
    if (sf.isNotEmpty() && juce::File::isAbsolutePath (sf))
    {
        juce::String err;
        if (juce::File (sf) != soundFont.currentFile()) soundFont.loadFile (juce::File (sf), err);
        soundFont.setPreset (0, xml->getIntAttribute ("sfManuale", 0));
        soundFont.setPreset (1, xml->getIntAttribute ("sfPedale", -1));
    }
}

juce::AudioProcessorEditor* TubiDiChiesaProcessor::createEditor() { return new TubiDiChiesaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TubiDiChiesaProcessor(); }
