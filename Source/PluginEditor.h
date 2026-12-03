#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"
#include "MBStudioMidi.h"

// Facciata: le 128 canne del registro principale, accese mentre suonano, e il manometro del mantice.
class Facade : public juce::Component
{
public:
    explicit Facade (tdc::Organ& o) : organ (o) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    void refresh();
private:
    tdc::Organ& organ;
    std::array<float, tdc::Organ::numKeys> shown {}, shownPed {};
    float wind = 1.f;
    int speaking = 0;
};

class TubiDiChiesaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TubiDiChiesaEditor (TubiDiChiesaProcessor&);
    ~TubiDiChiesaEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::String label;
        std::unique_ptr<APVTS::SliderAttachment> a;
    };
    struct Section { juce::String title; std::vector<juce::Component*> items; int width; juce::Rectangle<int> area; };

    void timerCallback() override;
    Knob& knob (const char* id, const juce::String& label);
    void refreshPresets();
    void refreshSoundFont();
    juce::TextButton* stopButton (juce::OwnedArray<juce::TextButton>&, const char* id, const juce::String& text, const char* led);

    TubiDiChiesaProcessor& proc;
    mbstudio::ui::HardwareLookAndFeel lnf;

    juce::OwnedArray<juce::TextButton> stopButtons, pedalButtons;
    juce::ComboBox pedChannelBox, splitBox;
    std::unique_ptr<APVTS::ComboBoxAttachment> pedChannelAttach, splitAttach;
    juce::TextButton sfOnButton { "SOUNDFONT" }, sfLoadButton { "CARICA" }, sfClearButton { "TOGLI" };
    juce::ComboBox sfManBox, sfPedBox, sfOctBox;
    juce::Slider sfLevel { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    std::unique_ptr<APVTS::ButtonAttachment> sfOnAttach;
    std::unique_ptr<APVTS::ComboBoxAttachment> sfOctAttach;
    std::unique_ptr<APVTS::SliderAttachment> sfLevelAttach;
    juce::String sfName, sfError;
    juce::File sfShownFile;
    juce::MidiKeyboardComponent pedalKeyboard;
    juce::OwnedArray<APVTS::ButtonAttachment> stopAttach;
    juce::OwnedArray<Knob> knobs;
    std::vector<Section> sections;
    juce::ComboBox temperBox;
    std::unique_ptr<APVTS::ComboBoxAttachment> temperAttach;
    Facade facade;

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, loadButton { "CARICA" }, saveButton { "SALVA" }, panicButton { "PANIC" };
    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<juce::FileChooser> chooser;
    mbstudio::midi::MidiControls midiButtons;
    mbstudio::midi::MidiLearnOverlay midiOverlay;

    juce::Rectangle<int> header, stopsArea, facadeArea, knobsArea, pedalArea, sfArea, pedalKeysArea;
    int panicFlash = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TubiDiChiesaEditor)
};
