// Prove del motore senza DAW.
//   tdc_render test [sr]        intonazione, livelli e stabilita' di ogni registro su tutti i 128 tasti
//   tdc_render demo out.wav     breve brano dimostrativo (registrazioni diverse)
//   tdc_render cpu              tempo di calcolo col ripieno pieno e un accordo di 10 note
#include "Organ.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

using namespace tdc;

static void writeWav (const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path, "wb");
    if (! f) return;
    const uint32_t n = (uint32_t) L.size(), data = n * 4, riff = 36 + data;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (riff); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (data);
    for (uint32_t i = 0; i < n; ++i)
        for (float v : { L[i], R[i] }) { int16_t s = (int16_t) std::lround (std::max (-1.f, std::min (1.f, v)) * 32767.f); std::fwrite (&s, 2, 1, f); }
    std::fclose (f);
}

// frequenza misurata: passa-banda stretto attorno alla frequenza attesa, poi passaggi per lo zero interpolati
static double measureHz (const std::vector<float>& x, int start, int len, double fExp, int sr)
{
    const double w = 2 * 3.14159265358979 * fExp / sr, q = 6, al = std::sin (w) / (2 * q);
    const double b0 = al, b2 = -al, a0 = 1 + al, a1 = -2 * std::cos (w), a2 = 1 - al;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, prev = 0, first = -1, last = -1; int count = 0;
    for (int i = start - 4000; i < start + len; ++i)
    {
        const double in = x[(size_t) i];
        const double y = (b0 * in + b2 * x2 - a1 * y1 - a2 * y2) / a0;
        x2 = x1; x1 = in; y2 = y1; y1 = y;
        if (i >= start && prev < 0 && y >= 0)
        {
            const double t = i - 1 + prev / (prev - y);
            if (first < 0) first = t; else ++count;
            last = t;
        }
        prev = y;
    }
    return count > 0 ? sr * count / (last - first) : 0;
}

static Params base()
{
    Params p;
    p.church = 0; p.width = 0; p.windLive = 0; p.chiff = 0.5f; p.air = 0.3f; p.volume = 0.5f;
    return p;
}

static int test (int sr)
{
    for (int r = 0; r < numRanks; ++r)
        if (ranks()[(size_t) r].ratio <= 0 || ranks()[(size_t) r].fTop <= 0) { std::printf ("fila %d vuota nella tabella\n", r); return 99; }
    std::printf ("frequenza ospite %d Hz\n", sr);
    int bad = 0;
    for (int s = 0; s < numStops; ++s)
    {
        double worst = 0; float pkMax = 0, pkMin = 1e9; int worstKey = -1; bool nan = false;
        double sumC = 0; int cnt = 0;
        int rank = -1, unsteady = 0;
        for (int r = 0; r < numRanks; ++r) if (ranks()[(size_t) r].stop == s) { rank = r; break; }
        for (int key = 0; key < 128; key += (s == ripieno ? 5 : 1))
        {
            if (key < ranks()[(size_t) rank].firstKey) continue;
            Organ o;
            o.prepare (sr, 512);
            Params p = base(); p.stops[(size_t) s] = true;
            o.setParams (p);
            std::vector<float> L ((size_t) sr * 3), R ((size_t) sr * 3);
            o.render (L.data(), R.data(), 16);   // configura
            o.noteOn (key, ranks()[(size_t) rank].division);
            o.render (L.data(), R.data(), sr * 3);
            float pk = 0;
            double e1 = 0, e2 = 0;
            for (int i = sr * 2; i < sr * 3; ++i)
            {
                if (! std::isfinite (L[(size_t) i])) nan = true;
                pk = std::max (pk, std::abs (L[(size_t) i]));
                (i < sr * 5 / 2 ? e1 : e2) += (double) L[(size_t) i] * L[(size_t) i];
            }
            const double wob = std::abs (10 * std::log10 ((e1 + 1e-12) / (e2 + 1e-12)));
            if (wob > 1.0 && s != ripieno && s != voceUmana8) { ++unsteady; if (std::getenv ("TDC_VERBOSE")) std::printf ("   tasto %3d instabile (%.1f dB)\n", key, wob); }
            pkMax = std::max (pkMax, pk); pkMin = std::min (pkMin, pk);
            if (s == ripieno || s == voceUmana8) continue;
            const double fExp = o.pipeFrequency (rank, key);
            const double fm = measureHz (L, sr * 2 + 4000, sr - 6000, fExp, sr);
            const double cents = fm > 0 ? 1200.0 * std::log2 (fm / fExp) : 999.0;
            if (std::getenv ("TDC_VERBOSE") && (std::abs (cents) > 4 || pk > 0.6f)) std::printf ("   tasto %3d  f %8.2f  picco %.3f  %+7.1f cent\n", key, fExp, pk, cents);
            sumC += std::abs (cents); ++cnt;
            if (std::abs (cents) > std::abs (worst)) { worst = cents; worstKey = key; }
        }
        if (std::getenv ("TDC_VERBOSE")) std::printf ("\n");
        std::printf ("%-20s  picco %.3f..%.3f  errore medio %5.2f cent  peggiore %+6.2f cent (tasto %d)  instabili %d%s\n", stopName (s), pkMin, pkMax,
                     cnt ? sumC / cnt : 0.0, worst, worstKey, unsteady, nan ? "  NaN!" : "");
        if (nan || std::abs (worst) > 6.0 || pkMin < 0.01f || pkMax > 0.8f || unsteady > 0) ++bad;
    }
    return bad;
}

static int demo (const char* path)
{
    const int sr = 48000;
    Organ o; o.prepare (sr, 512);
    std::vector<float> L, R;
    auto play = [&] (Params p, std::initializer_list<int> keys, double sec, double gap = 0.6)
    {
        o.setParams (p);
        for (int k : keys) o.noteOn (k);
        std::vector<float> l ((size_t) (sec * sr)), r ((size_t) (sec * sr));
        o.render (l.data(), r.data(), (int) l.size());
        for (int k : keys) o.noteOff (k);
        std::vector<float> l2 ((size_t) (gap * sr)), r2 ((size_t) (gap * sr));
        o.render (l2.data(), r2.data(), (int) l2.size());
        L.insert (L.end(), l.begin(), l.end()); L.insert (L.end(), l2.begin(), l2.end());
        R.insert (R.end(), r.begin(), r.end()); R.insert (R.end(), r2.begin(), r2.end());
    };
    Params p; p.church = 0.4f; p.size = 0.7f;
    Params a = p; a.stops[principale8] = true;
    play (a, { 48, 55, 60, 64 }, 2.5);
    Params b = p; b.stops[tappato8] = true; b.stops[flauto4] = true;
    play (b, { 67, 71, 74 }, 2.0);
    Params c = p; c.stops[principale8] = c.stops[voceUmana8] = true;
    play (c, { 60, 64, 67, 72 }, 3.0);
    Params d = p; for (int s : { bordone16, principale8, ottava4, decimaquinta, decimanona, ripieno }) d.stops[(size_t) s] = true;
    play (d, { 36, 48, 55, 60, 64, 67 }, 3.0);
    d.stops[tromba8] = true;
    play (d, { 41, 53, 60, 65, 69, 72 }, 3.0, 3.0);
    Params e = p; e.stops[tromba8] = true;
    play (e, { 60 }, 1.0, 0.3); play (e, { 64 }, 1.0, 0.3); play (e, { 67 }, 1.5, 2.0);
    // pedale sotto il ripieno: contrabbasso, ottava di basso e trombone; poi pedale solo col subbasso
    auto playPed = [&] (Params pp, std::initializer_list<int> keys, std::initializer_list<int> ped, double sec, double gap)
    {
        o.setParams (pp);
        for (int k : keys) o.noteOn (k);
        for (int k : ped) o.noteOn (k, pedale);
        std::vector<float> l ((size_t) (sec * sr)), r ((size_t) (sec * sr));
        o.render (l.data(), r.data(), (int) l.size());
        for (int k : keys) o.noteOff (k);
        for (int k : ped) o.noteOff (k, pedale);
        std::vector<float> l2 ((size_t) (gap * sr)), r2 ((size_t) (gap * sr));
        o.render (l2.data(), r2.data(), (int) l2.size());
        L.insert (L.end(), l.begin(), l.end()); L.insert (L.end(), l2.begin(), l2.end());
        R.insert (R.end(), r.begin(), r.end()); R.insert (R.end(), r2.begin(), r2.end());
    };
    Params f = d; f.stops[tromba8] = false; f.stops[contrabbasso16] = f.stops[ottavaBasso8] = f.stops[trombone8] = true;
    playPed (f, { 55, 60, 64, 67 }, { 36 }, 3.0, 0.2);
    playPed (f, { 53, 60, 65, 69 }, { 29 }, 3.0, 2.5);
    Params g = b; g.stops[subbasso16] = true;
    playPed (g, { 67, 71, 74 }, { 31 }, 2.5, 0.2);
    playPed (g, { 64, 67, 72 }, { 24 }, 3.0, 3.0);
    writeWav (path, L, R, sr);
    float pk = 0; for (auto v : L) pk = std::max (pk, std::abs (v));
    std::printf ("scritto %s, %.1f s, picco %.3f\n", path, L.size() / (double) sr, pk);
    return 0;
}

// taratura: per ogni tipo di canna, intonazione e livello RMS a 16 Hz * 2^k (k = 0..9)
static int calib()
{
    const int sr = 96000;   // nessun sovracampionamento: stessa frequenza interna di 48 kHz
    Organ::rawVoicing = true;
    const int rankOf[4] = { 1, 5, 2, 12 };      // principale 8', flauto 4', tappato 8', tromba 8'
    const char* kinds[4] = { "principale", "flauto aperto", "tappato", "ancia" };
    double cents[4][10], level[4][10];
    for (int kd = 0; kd < 4; ++kd)
        for (int o = 0; o < 10; ++o)
        {
            const auto& rd = ranks()[(size_t) rankOf[kd]];
            double fT = 16.0 * std::pow (2.0, o);
            if (fT > rd.fTop) fT = rd.fTop * 0.99;
            // tasto (frazionario non serve): il piu' vicino, poi si misura la sua canna
            int key = (int) std::lround (69 + 12 * std::log2 (fT / (440.0 * rd.ratio)));
            key = std::max (0, std::min (127, key));
            Organ org; org.prepare (sr, 512);
            Params p = base(); p.volume = 0.2f; p.air = 0.3f;
            p.stops[(size_t) rd.stop] = true;
            org.setParams (p);
            std::vector<float> L ((size_t) sr * 3), R ((size_t) sr * 3);
            org.render (L.data(), R.data(), 16);
            org.noteOn (key);
            org.render (L.data(), R.data(), sr * 3);
            const double f = org.pipeFrequency (rankOf[kd], key);
            const double fm = measureHz (L, sr * 2, sr - 100, f, sr);
            double e = 0; for (int i = sr * 2; i < sr * 3; ++i) e += (double) L[(size_t) i] * L[(size_t) i];
            const double vol = 2.0 * 0.2 * 0.2;
            cents[kd][o] = 1200.0 * std::log2 (fm / f);
            level[kd][o] = std::sqrt (e / sr) / vol / rd.level;
            std::fprintf (stderr, "%-14s f %8.2f  %+6.2f cent  rms %.4f\n", kinds[kd], f, cents[kd][o], level[kd][o]);
        }
    std::printf ("// generato da tdc_render calib\nconst double voicingCents[4][10] = {\n");
    for (int kd = 0; kd < 4; ++kd) { std::printf ("    {"); for (int o = 0; o < 10; ++o) std::printf ("%s%.2f", o ? ", " : " ", cents[kd][o]); std::printf (" },\n"); }
    std::printf ("};\nconst double voicingLevel[4][10] = {\n");
    for (int kd = 0; kd < 4; ++kd) { std::printf ("    {"); for (int o = 0; o < 10; ++o) std::printf ("%s%.4f", o ? ", " : " ", level[kd][o]); std::printf (" },\n"); }
    std::printf ("};\n");
    return 0;
}

static int cpu()
{
    const int sr = 48000;
    Organ o; o.prepare (sr, 512);
    Params p; for (int s = 0; s < numStops; ++s) p.stops[(size_t) s] = true;
    o.setParams (p);
    for (int k : { 36, 43, 48, 52, 55, 60, 64, 67, 72, 76 }) o.noteOn (k);
    o.noteOn (24, pedale); o.noteOn (36, pedale);
    std::vector<float> L (512), R (512);
    const int blocks = sr * 5 / 512;
    auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) o.render (L.data(), R.data(), 512);
    const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("tutti i registri, 10 note e 2 pedali (%d canne): %.1f%% di un core\n", o.pipesSpeaking.load(), 100.0 * el / 5.0);
    return 0;
}

int main (int argc, char** argv)
{
    const std::string cmd = argc > 1 ? argv[1] : "test";
    if (cmd == "demo") return demo (argc > 2 ? argv[2] : "demo.wav");
    if (cmd == "cpu") return cpu();
    if (cmd == "calib") return calib();
    const int sr = argc > 2 ? std::atoi (argv[2]) : 48000;
    const int bad = test (sr);
    std::printf (bad ? "%d registri fuori tolleranza\n" : "tutto in tolleranza\n", bad);
    return bad ? 1 : 0;
}
