// Tubi di Chiesa - immagine del pannello senza DAW, con un accordo sul manuale e una nota di pedale.
// Uso: TubiDiChiesaSnapshot <pannello.png> [combinazione] [soundfont.sf2]
// Con una SoundFont: prima suona solo la SoundFont (registri tutti chiusi) e ne stampa il picco, poi organo e SoundFont insieme.
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"

static float play (TubiDiChiesaProcessor& proc, int blocks)
{
    const int block = 512;
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    for (int n : { 48, 55, 60, 64, 67, 72 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
    midi.addEvent (juce::MidiMessage::noteOn (proc.pedalChannel(), 36, (juce::uint8) 100), 0);
    float pk = 0;
    for (int i = 0; i < blocks; ++i)
    {
        proc.processBlock (buf, midi);
        midi.clear();
        for (int c = 0; c < 2; ++c) for (int s = 0; s < block; ++s) if (! std::isfinite (buf.getSample (c, s))) { std::printf ("NaN!\n"); return -1; }
        pk = juce::jmax (pk, buf.getMagnitude (0, block));
    }
    return pk;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    TubiDiChiesaProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    if (argc > 3)
    {
        juce::String err;
        if (! proc.loadSoundFont (juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]), err)) { std::printf ("SoundFont: %s\n", err.toRawUTF8()); return 1; }
        proc.soundFont.setPreset (0, 0);
        proc.soundFont.setPreset (1, 1);
        for (auto* id : tdc::stopIds) proc.params.getParameter (id)->setValueNotifyingHost (0.f);
        std::printf ("solo SoundFont: picco %.3f, voci %d\n", play (proc, 40), proc.soundFont.activeVoices());
        proc.requestPanic();
        play (proc, 1);
    }
    proc.setCurrentProgram (argc > 2 ? std::atoi (argv[2]) : 3);
    const float pk = play (proc, 120);
    std::printf ("organo%s: picco %.3f, canne che suonano %d\n", argc > 3 ? " e SoundFont" : "", pk, proc.organ.pipesSpeaking.load());
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "tubidichiesa.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), os);
    return 0;
}
