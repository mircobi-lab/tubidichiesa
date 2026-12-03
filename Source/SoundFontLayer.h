// Tubi di Chiesa - registro SoundFont: un file SF2/SF3 caricato dall'utente suona insieme alle canne,
// un preset sul manuale e uno sulla pedaliera, nella stessa cassa espressiva e nella stessa chiesa.
// Motore: TinySoundFont (MIT, third_party/TinySoundFont), come in Campione.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>

struct tsf;

namespace tdc
{
class SoundFontLayer
{
public:
    struct PresetInfo { juce::String name; int bank = 0, number = 0; };
    static constexpr int maxVoices = 192;

    SoundFontLayer() = default;
    ~SoundFontLayer();

    // ---- thread dei messaggi
    bool loadFile (const juce::File&, juce::String& error);
    void unload();
    std::vector<PresetInfo> presets() const;
    juce::File currentFile() const;
    // -1 = spento; division 0 manuale, 1 pedale
    void setPreset (int division, int index) noexcept { wanted[(size_t) (division & 1)].store (index); }
    int preset (int division) const noexcept { return wanted[(size_t) (division & 1)].load(); }
    bool isLoaded() const noexcept { return loaded.load(); }
    int activeVoices() const noexcept { return voices.load(); }

    // ---- thread audio: begin() prende il lock senza aspettare; se il file sta cambiando il blocco esce muto
    void prepare (double sampleRate, int maxBlockSize);
    bool begin (float tuningSemis) noexcept;
    void noteOn (int division, int key, float velocity) noexcept;
    void noteOff (int division, int key) noexcept;
    void sustain (bool) noexcept;
    void allOff (bool immediate) noexcept;
    void render (float* left, float* right, int n, float gain) noexcept;   // scrive (non somma)
    void end() noexcept;

private:
    mutable juce::CriticalSection lock;
    tsf* font = nullptr;
    juce::File file;
    std::vector<PresetInfo> list;
    std::vector<float> scratch;
    double sampleRate = 48000;
    bool locked = false;
    float appliedTuning = 1.0e9f;
    std::array<int, 2> applied { -2, -2 };
    std::array<std::atomic<int>, 2> wanted { { -1, -1 } };
    std::atomic<bool> loaded { false };
    std::atomic<int> voices { 0 };
};
}
