#include "SoundFontLayer.h"
#include "TsfAccess.h"
#include "tsf.h"

namespace tdc
{
SoundFontLayer::~SoundFontLayer() { unload(); }

bool SoundFontLayer::loadFile (const juce::File& f, juce::String& error)
{
    juce::MemoryBlock data;
    if (! f.existsAsFile()) { error = "FILE NON TROVATO"; return false; }
    if (! f.loadFileAsData (data) || data.getSize() < 12) { error = "FILE ILLEGGIBILE"; return false; }
    if (data.getSize() > (size_t) std::numeric_limits<int>::max()) { error = "FILE TROPPO GRANDE"; return false; }

    // tutto si prepara qui, fuori dal lock: intanto il thread audio continua col file vecchio
    tsf* fresh = tsf_load_memory (data.getData(), (int) data.getSize());
    if (fresh == nullptr) { error = "NON E' UNA SOUNDFONT VALIDA"; return false; }
    if (tsf_get_presetcount (fresh) <= 0) { tsf_close (fresh); error = "NESSUN PRESET NEL FILE"; return false; }
    tsf_set_output (fresh, TSF_STEREO_INTERLEAVED, (int) sampleRate, 0.f);
    if (! tsf_set_max_voices (fresh, maxVoices)) { tsf_close (fresh); error = "MEMORIA INSUFFICIENTE"; return false; }
    for (int ch = 1; ch >= 0; --ch) { tsf_channel_set_presetindex (fresh, ch, 0); tsf_channel_set_pitchrange (fresh, ch, 2.f); }   // alloca i canali qui

    std::vector<PresetInfo> fresh_list;
    for (int i = 0; i < tsf_get_presetcount (fresh); ++i)
    {
        int bank = 0, number = 0;
        tsfaccess::presetNumbers (fresh, i, bank, number);
        fresh_list.push_back ({ juce::String::fromUTF8 (tsf_get_presetname (fresh, i)).trim(), bank, number });
    }

    tsf* old = nullptr;
    {
        const juce::ScopedLock sl (lock);
        old = font;
        font = fresh;
        file = f;
        list = std::move (fresh_list);
        applied = { -2, -2 };
        appliedTuning = 1.0e9f;
        loaded.store (true);
    }
    if (old != nullptr) tsf_close (old);
    // primo preset sul manuale se non ce n'e' uno valido; la pedaliera resta com'era
    const int n = (int) presets().size();
    if (preset (0) < 0 || preset (0) >= n) setPreset (0, 0);
    if (preset (1) >= n) setPreset (1, -1);
    return true;
}

void SoundFontLayer::unload()
{
    tsf* old = nullptr;
    {
        const juce::ScopedLock sl (lock);
        old = font;
        font = nullptr;
        file = juce::File();
        list.clear();
        loaded.store (false);
    }
    if (old != nullptr) tsf_close (old);
    voices.store (0);
}

std::vector<SoundFontLayer::PresetInfo> SoundFontLayer::presets() const
{
    const juce::ScopedLock sl (lock);
    return list;
}

juce::File SoundFontLayer::currentFile() const
{
    const juce::ScopedLock sl (lock);
    return file;
}

void SoundFontLayer::prepare (double sr, int maxBlock)
{
    const juce::ScopedLock sl (lock);
    sampleRate = sr;
    scratch.assign ((size_t) juce::jmax (32, maxBlock) * 2, 0.f);
    if (font != nullptr)
    {
        tsf_set_output (font, TSF_STEREO_INTERLEAVED, (int) sr, 0.f);
        tsf_reset (font);
    }
    applied = { -2, -2 };
    appliedTuning = 1.0e9f;
}

// ------------------------------------------------------------------------------------------- thread audio
bool SoundFontLayer::begin (float tuningSemis) noexcept
{
    locked = lock.tryEnter();
    if (! locked) return false;
    if (font == nullptr) { lock.exit(); locked = false; voices.store (0); return false; }
    for (int ch = 0; ch < 2; ++ch)
    {
        const int w = wanted[(size_t) ch].load();
        if (w != applied[(size_t) ch])
        {
            tsf_channel_note_off_all (font, ch);   // cambio di preset: le note in corso si chiudono col loro rilascio
            if (w >= 0 && w < tsf_get_presetcount (font)) tsf_channel_set_presetindex (font, ch, w);
            applied[(size_t) ch] = w;
        }
    }
    if (! juce::exactlyEqual (tuningSemis, appliedTuning))
    {
        for (int ch = 0; ch < 2; ++ch) tsf_channel_set_tuning (font, ch, tuningSemis);
        appliedTuning = tuningSemis;
    }
    return true;
}

void SoundFontLayer::noteOn (int div, int key, float vel) noexcept
{
    if (! locked || key < 0 || key > 127) return;
    const int ch = div & 1;
    if (applied[(size_t) ch] < 0) return;
    tsfaccess::prepareNoteOn (font, ch, key, 24, .08f, .03f);
    tsf_channel_note_on (font, ch, key, juce::jlimit (1.f / 127.f, 1.f, vel));
}

void SoundFontLayer::noteOff (int div, int key) noexcept
{
    if (! locked || key < 0 || key > 127) return;
    tsf_channel_note_off (font, div & 1, key);
}

void SoundFontLayer::sustain (bool on) noexcept
{
    if (! locked) return;
    for (int ch = 0; ch < 2; ++ch) tsf_channel_set_sustain (font, ch, on ? 1 : 0);
}

void SoundFontLayer::allOff (bool immediate) noexcept
{
    if (! locked) return;
    for (int ch = 0; ch < 2; ++ch)
    {
        if (immediate) tsf_channel_sounds_off_all (font, ch); else tsf_channel_note_off_all (font, ch);
        tsf_channel_set_sustain (font, ch, 0);
    }
}

void SoundFontLayer::render (float* l, float* r, int n, float gain) noexcept
{
    if (! locked) { juce::FloatVectorOperations::clear (l, n); juce::FloatVectorOperations::clear (r, n); return; }
    const int chunk = (int) scratch.size() / 2;
    int done = 0;
    while (done < n)
    {
        const int m = juce::jmin (chunk, n - done);
        tsf_render_float (font, scratch.data(), m, 0);
        for (int i = 0; i < m; ++i) { l[done + i] = gain * scratch[(size_t) (2 * i)]; r[done + i] = gain * scratch[(size_t) (2 * i + 1)]; }
        done += m;
    }
}

void SoundFontLayer::end() noexcept
{
    if (! locked) return;
    voices.store (tsf_active_voice_count (font));
    lock.exit();
    locked = false;
}
}
