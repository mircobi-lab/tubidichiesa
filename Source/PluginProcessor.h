// MBStudio91 Tubi di Chiesa - organo a canne a modelli fisici.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Organ.h"
#include "SoundFontLayer.h"
#include "MBStudioMidi.h"

namespace tdc
{
extern const char* const stopIds[numStops];
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
struct Preset { juce::String name; std::function<void (juce::AudioProcessorValueTreeState&)> apply; };
std::vector<Preset> factoryPresets();
juce::File presetFolder();
}

class TubiDiChiesaProcessor : public juce::AudioProcessor
{
public:
    TubiDiChiesaProcessor();
    ~TubiDiChiesaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Tubi di Chiesa"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    void requestPanic() { panicRequested = true; }

    // SoundFont (thread dei messaggi)
    bool loadSoundFont (const juce::File&, juce::String& error);
    void clearSoundFont();
    tdc::SoundFontLayer soundFont;
    juce::MidiKeyboardState pedalKeyboardState;
    int pedalChannel() const { return juce::roundToInt (p ("pedalecanale")) + 1; }

    juce::AudioProcessorValueTreeState params;
    mbstudio::midi::MidiMapper midiMap;
    juce::MidiKeyboardState keyboardState;
    juce::String currentName { "PRINCIPALE" };
    tdc::Organ organ;

private:
    tdc::Params readParams();
    struct Event { int pos; int type; int key; int div; float vel; };   // MIDI gia' smistato fra manuale e pedale
    enum { evOn, evOff, evSustain, evWheel, evExpr, evPanic };
    std::vector<Event> events;
    std::array<std::array<int8_t, 128>, 16> route {};                   // divisione usata da ogni nota accesa
    std::vector<float> sfL, sfR;
    void replaceAll (const juce::ValueTree&);

    std::vector<tdc::Preset> presets;
    int current = 0;
    std::atomic<bool> panicRequested { false };
    std::map<juce::String, std::atomic<float>*> raw;
    float p (const char* id) const { return raw.at (id)->load(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TubiDiChiesaProcessor)
};
