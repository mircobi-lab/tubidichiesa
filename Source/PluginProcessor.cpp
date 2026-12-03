#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace tdc
{
const char* const stopIds[numStops] = { "bordone16", "principale8", "tappato8", "voceumana8", "ottava4", "flauto4",
                                        "flautoxii", "xv", "xix", "ripieno", "tromba8" };
namespace
{
using APVTS = juce::AudioProcessorValueTreeState;
const char* floatIds[] = { "vento", "ventovivo", "tremvel", "tremprof", "spunto", "soffio", "chiesa", "ampiezza", "stereo",
                           "corista", "espressione", "volume" };
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto ten = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.f, 1); })
                                              .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 10.f; });
    auto F = [&] (const char* id, const char* name, float def) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.f, 1.f), def, ten)); };
    auto B = [&] (const char* id, const String& name, bool def) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    for (int s = 0; s < numStops; ++s) B (stopIds[s], String ("Registro ") + stopName (s), s == principale8);
    B ("tremolo", "Tremolo", false);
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
    auto add = [&] (const char* name, std::initializer_list<int> stops, bool trem = false)
    {
        std::vector<int> copy (stops);
        v.push_back ({ name, [copy, trem] (APVTS& s)
        {
            for (int i = 0; i < numStops; ++i) set (s, stopIds[i], std::find (copy.begin(), copy.end(), i) != copy.end() ? 1.f : 0.f);
            set (s, "tremolo", trem ? 1.f : 0.f);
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
    raw["tremolo"] = params.getRawParameterValue ("tremolo");
    raw["temperamento"] = params.getRawParameterValue ("temperamento");
    presets = factoryPresets();
    // banchi per i profili dei controller: A manopole, B seconda riga, C fader (registri), D extra
    midiMap.setBanks ({ juce::StringArray { "vento", "ventovivo", "spunto", "soffio", "tremvel", "tremprof", "chiesa", "volume" },
                        juce::StringArray { "ampiezza", "stereo", "espressione", "corista", "temperamento", "tremolo", "ripieno", "tromba8" },
                        juce::StringArray { "bordone16", "principale8", "tappato8", "voceumana8", "ottava4", "flauto4", "flautoxii", "xv" },
                        juce::StringArray { "xix", "ripieno", "tromba8", "tremolo", "espressione", "volume", "chiesa", "vento" } });
}

bool TubiDiChiesaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TubiDiChiesaProcessor::prepareToPlay (double sampleRate, int block)
{
    organ.prepare (sampleRate, juce::jmax (32, block));
    organ.setParams (readParams());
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
    return s;
}

void TubiDiChiesaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    midiMap.process (midi);
    if (panicRequested.exchange (false)) organ.panic();
    organ.setParams (readParams());

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    int done = 0;
    for (const auto meta : midi)
    {
        const int pos = juce::jlimit (0, n, meta.samplePosition);
        if (pos > done) { organ.render (L + done, R + done, pos - done); done = pos; }
        const auto m = meta.getMessage();
        // l'organo non ha dinamica al tasto: la velocita' non conta, come sulle canne vere
        if (m.isNoteOn()) organ.noteOn (m.getNoteNumber());
        else if (m.isNoteOff()) organ.noteOff (m.getNoteNumber());
        else if (m.isSustainPedalOn()) organ.sustain (true);
        else if (m.isSustainPedalOff()) organ.sustain (false);
        else if (m.isController() && m.getControllerNumber() == 1) organ.modWheel (m.getControllerValue() / 127.f);
        else if (m.isController() && m.getControllerNumber() == 11) organ.expressionCC (m.getControllerValue() / 127.f);
        else if (m.isAllSoundOff() || m.isAllNotesOff() || m.isResetAllControllers()) organ.panic();
    }
    if (done < n) organ.render (L + done, R + done, n - done);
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
    copyXmlToBinary (xml, dest);
}

void TubiDiChiesaProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("TUBIDICHIESA")) return;
    current = juce::jlimit (0, (int) presets.size() - 1, xml->getIntAttribute ("program", 0));
    currentName = xml->getStringAttribute ("name", "PRINCIPALE");
    if (auto* c = xml->getChildByName (params.state.getType())) replaceAll (juce::ValueTree::fromXml (*c));
}

juce::AudioProcessorEditor* TubiDiChiesaProcessor::createEditor() { return new TubiDiChiesaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TubiDiChiesaProcessor(); }
