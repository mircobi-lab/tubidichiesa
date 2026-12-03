// Tubi di Chiesa - immagine del pannello senza DAW, con un accordo che suona.
// Uso: TubiDiChiesaSnapshot <pannello.png> [combinazione]
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    TubiDiChiesaProcessor proc;
    const double sr = 48000.0; const int block = 512;
    proc.setPlayConfigDetails (0, 2, sr, block);
    proc.prepareToPlay (sr, block);
    proc.setCurrentProgram (argc > 2 ? std::atoi (argv[2]) : 3);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    for (int n : { 36, 48, 55, 60, 64, 67, 72 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
    float pk = 0;
    for (int i = 0; i < 120; ++i) { proc.processBlock (buf, midi); midi.clear(); pk = juce::jmax (pk, buf.getMagnitude (0, block)); }
    std::printf ("picco %.3f\n", pk);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "tubidichiesa.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), os);
    return 0;
}
