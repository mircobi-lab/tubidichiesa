#include "Organ.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#if defined(__SSE__) || defined(_M_X64) || defined(_M_IX86)
 #include <xmmintrin.h>
#endif

namespace tdc
{
namespace
{
constexpr double pi = 3.14159265358979323846;
using cd = std::complex<double>;

// Disposizione: nomi e piedi come negli organi italiani. Le file di mutazione (XII, XIX, file del ripieno)
// sono accordate giuste rispetto al tasto (rapporti 3, 6, 12...), come le canne vere.
const std::array<RankDef, numRanks> rankTable { {
    { bordone16,    "BORDONE 16'",        0.5f, 2, 0.95f, 9000.f, 0,  0.f , 0 },
    { principale8,  "PRINCIPALE 8'",      1.f,  0, 1.00f, 9000.f, 0,  0.f , 0 },
    { tappato8,     "FLAUTO TAPPATO 8'",  1.f,  2, 0.85f, 9000.f, 0,  0.f , 0 },
    { voceUmana8,   "VOCE UMANA 8'",      1.f,  0, 0.60f, 9000.f, 60, 1.f , 0 },   // solo soprani, dal DO centrale
    { ottava4,      "OTTAVA 4'",          2.f,  0, 0.80f, 9000.f, 0,  0.f , 0 },
    { flauto4,      "FLAUTO IN VIII 4'",  2.f,  1, 0.75f, 9000.f, 0,  0.f , 0 },
    { flautoXII,    "FLAUTO IN XII",      3.f,  1, 0.60f, 9000.f, 0,  0.f , 0 },
    { decimaquinta, "DECIMAQUINTA 2'",    4.f,  0, 0.62f, 9000.f, 0,  0.f , 0 },
    { decimanona,   "DECIMANONA 1 1/3'",  6.f,  0, 0.50f, 9000.f, 0,  0.f , 0 },
    { ripieno,      "VIGESIMASECONDA",    8.f,  0, 0.42f, 5300.f, 0,  0.f , 0 },   // file del ripieno: ritornelli
    { ripieno,      "VIGESIMASESTA",      12.f, 0, 0.36f, 5300.f, 0,  0.f , 0 },
    { ripieno,      "VIGESIMANONA",       16.f, 0, 0.32f, 5300.f, 0,  0.f , 0 },
    { tromba8,      "TROMBA 8'",          1.f,  3, 0.85f, 2300.f, 0,  0.f , 0 },
    // pedale: le canne piu' grandi, nelle torri ai lati della facciata
    { contrabbasso16, "CONTRABBASSO 16'", 0.5f, 0, 1.00f, 9000.f, 0,  0.f , 1 },
    { subbasso16,   "SUBBASSO 16'",       0.5f, 2, 1.00f, 9000.f, 0,  0.f , 1 },
    { ottavaBasso8, "OTTAVA DI BASSO 8'", 1.f,  0, 0.85f, 9000.f, 0,  0.f , 1 },
    { trombone8,    "TROMBONE 8'",        1.f,  3, 0.85f, 2300.f, 0,  0.f , 1 },
} };
static_assert (sizeof (rankTable) > 0, "");

const char* stopNames[] = { "BORDONE 16'", "PRINCIPALE 8'", "FLAUTO TAPPATO 8'", "VOCE UMANA 8'", "OTTAVA 4'", "FLAUTO IN VIII 4'",
                            "FLAUTO IN XII", "DECIMAQUINTA 2'", "DECIMANONA 1 1/3'", "RIPIENO III", "TROMBA 8'",
                            "CONTRABBASSO 16'", "SUBBASSO 16'", "OTTAVA DI BASSO 8'", "TROMBONE 8'" };
const char* temperNames[] = { "EQUABILE", "VALLOTTI", "KIRNBERGER III", "MESOTONICO 1/4" };

inline float fastTanh (float x)
{
    if (x > 3.f) return 1.f;
    if (x < -3.f) return -1.f;
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

inline float white (uint32_t& s)
{
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return (float) (s & 0xffffff) / 8388608.f - 1.f;
}

uint32_t hash (uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h ? h : 1u;
}

float rand01 (uint32_t h) { return (float) (h & 0xffff) / 65535.f; }

cd onePole (double a, double w) { return (1.0 - a) / (1.0 - a * std::exp (cd (0, -w))); }

double allpassDelay (double eta, double w)
{
    const cd z = std::exp (cd (0, -w));
    return -std::arg ((eta + z) / (1.0 + eta * z)) / w;
}

// Regolazione (misurata con `tdc_render calib`): scarto d'intonazione in cent e livello RMS
// di ogni tipo di canna, un punto per ottava da 16 Hz in su. Le canne vere si regolano a orecchio,
// qui si regolano con queste tabelle.
#include "Voicing.inc"

double voicingLookup (const double* table, double f, bool logScale = false)
{
    const double x = std::clamp (std::log2 (f / 16.0), 0.0, 9.0);
    const int i = std::min (8, (int) x);
    const double t = x - i;
    if (logScale) return std::exp (std::log (table[i]) + t * (std::log (table[i + 1]) - std::log (table[i])));
    return table[i] + t * (table[i + 1] - table[i]);
}

double wrapPi (double x) { while (x > pi) x -= 2 * pi; while (x < -pi) x += 2 * pi; return x; }
}

const std::array<RankDef, numRanks>& ranks() { return rankTable; }
const char* stopName (int s) { return s >= 0 && s < numStops ? stopNames[s] : ""; }
const char* temperamentName (int t) { return t >= 0 && t < numTemperaments ? temperNames[t] : ""; }

// Temperamenti costruiti dal giro delle quinte: misura di ogni quinta = quinta giusta meno una parte di comma.
double temperamentCents (int t, int pc)
{
    if (t <= equabile || t >= numTemperaments) return 0.0;
    const double pure = 1200.0 * std::log2 (1.5);
    const double pyth = 1200.0 * std::log2 (531441.0 / 524288.0);   // comma pitagorico
    const double synt = 1200.0 * std::log2 (81.0 / 80.0);           // comma sintonico
    const double schisma = pyth - synt;
    int start = 5;                    // FA
    std::array<double, 11> fifths {};
    fifths.fill (pure);
    if (t == vallotti)                // FA-DO-SOL-RE-LA-MI-SI strette di 1/6 di comma pitagorico
        for (int i = 0; i < 6; ++i) fifths[(size_t) i] = pure - pyth / 6.0;
    else if (t == kirnberger3)        // DO-SOL-RE-LA-MI strette di 1/4 di comma sintonico, FA#-DO# di uno schisma
    {
        for (int i = 1; i <= 4; ++i) fifths[(size_t) i] = pure - synt / 4.0;
        fifths[7] = pure - schisma;
    }
    else                              // mesotonico: 11 quinte strette di 1/4 di comma sintonico da MIb a SOL#
    {
        start = 3;
        fifths.fill (pure - synt / 4.0);
    }
    std::array<double, 12> pos {};
    int note = start; double c = 0;
    pos[(size_t) note] = 0;
    for (int i = 0; i < 11; ++i)
    {
        c += fifths[(size_t) i];
        note = (note + 7) % 12;
        pos[(size_t) note] = c;
    }
    auto dev = [&] (int k) { double d = std::fmod (pos[(size_t) k] - 100.0 * k, 1200.0); d = std::fmod (d + 1800.0, 1200.0) - 600.0; return d; };
    return dev (pc) - dev (9);
}

Organ::Organ() { pipes.resize ((size_t) numRanks * numKeys); }

float Organ::pipeFrequency (int r, int k) const { return pipes[(size_t) (r * numKeys + k)].f; }

void Organ::prepare (double hostRate, int block)
{
    fsHost = hostRate;
    os = hostRate < 64000.0 ? 2 : 1;
    fsi = hostRate * os;
    maxBlock = std::max (16, block);
    iL.assign ((size_t) (maxBlock * os), 0.f);
    iR.assign ((size_t) (maxBlock * os), 0.f);
    pressBuf.assign ((size_t) (maxBlock * os), 1.f);

    // decimatore: FIR a mezza banda, 63 prese, finestra di Kaiser
    const int taps = 63;
    fir.assign (taps, 0.f);
    auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
    const double beta = 8.0;
    for (int i = 0; i < taps; ++i)
    {
        const double m = i - (taps - 1) / 2.0;
        const double sinc = m == 0 ? 0.5 : std::sin (pi * m * 0.46) / (pi * m) ;   // taglio a 0.46 di Nyquist interno
        const double r = 2.0 * i / (taps - 1) - 1.0;
        fir[(size_t) i] = (float) (sinc * bessel0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / bessel0 (beta));
    }
    double sum = 0; for (auto v : fir) sum += v;
    for (auto& v : fir) v = (float) (v / sum);
    histL.assign ((size_t) taps * 2, 0.f); histR.assign ((size_t) taps * 2, 0.f); hpos = 0;

    // chiesa
    const double maxScale = 2.5;
    const float base[8] = { 31.3f, 37.9f, 41.7f, 47.3f, 53.1f, 61.7f, 67.9f, 73.3f };
    for (int i = 0; i < 8; ++i) { lines[(size_t) i].b.assign ((size_t) (base[i] * 0.001 * maxScale * hostRate) + 8, 0.f); lines[(size_t) i].w = 0; }
    pre.assign ((size_t) (0.09 * hostRate) + 8, 0.f); preW = 0;

    allocate();
    needConfig = true;
    pRes = 0.75f + 0.5f * p.wind; pVel = 0;
    panic();
}

void Organ::allocate()
{
    for (int r = 0; r < numRanks; ++r)
    {
        const auto& d = rankTable[(size_t) r];
        for (int k = 0; k < numKeys; ++k)
        {
            auto& pp = pipes[(size_t) (r * numKeys + k)];
            double f = 440.0 * std::pow (2.0, (k - 69) / 12.0) * d.ratio;
            while (f > d.fTop) f *= 0.5;
            while (f < 16.0) f *= 2.0;
            double fMin = f / 1.13;                         // LA fino a 415 Hz e temperamenti
            if (f * 1.13 > d.fTop) fMin = std::min (fMin, d.fTop * 0.5 / 1.01);
            fMin = std::max (15.0, fMin);
            const size_t len = (size_t) std::ceil (fsi / fMin) + 8;
            pp.bore.assign (len, 0.f);
            pp.jet.assign ((size_t) std::ceil (fsi / fMin * 0.75) + 8, 0.f);
            pp.w = pp.jw = 0;
        }
    }
}

void Organ::setParams (const Params& np)
{
    if (np.tuneA != lastTune || np.temperament != lastTemper) needConfig = true;
    p = np;
    for (int s = 0; s < numStops; ++s) stopGate[(size_t) s] = p.stops[(size_t) s] ? 1.f : 0.f;
}

void Organ::configure()
{
    lastTune = p.tuneA; lastTemper = p.temperament;
    for (int r = 0; r < numRanks; ++r)
        for (int k = 0; k < numKeys; ++k) configurePipe (pipes[(size_t) (r * numKeys + k)], r, k);
    needConfig = false;
}

void Organ::configurePipe (Pipe& pp, int r, int k)
{
    const auto& d = rankTable[(size_t) r];
    const uint32_t h = hash ((uint32_t) r + 11u, (uint32_t) k + 3u);
    const double key = (double) std::clamp (p.tuneA, 400.f, 480.f) * std::pow (2.0, (k - 69 + temperamentCents (p.temperament, k % 12) / 100.0) / 12.0);
    double f = key * d.ratio * std::pow (2.0, (rand01 (h) - 0.5) * 3.6 / 1200.0);        // +-1,8 cent da canna a canna: interferenze lente fra le file
    if (d.beat > 0) f += (1.6 + 0.8 * rand01 (hash (h, 5))) * std::sqrt (f / 261.6);       // voce umana: battimento lento, ~2 Hz al DO centrale
    while (f > d.fTop) f *= 0.5;
    while (f < 16.0) f *= 2.0;
    pp.f = (float) f;
    pp.kind = d.kind;
    pp.exists = k >= d.firstKey;
    pp.rng = h;

    const double T = fsi / f, w0 = 2 * pi * f / fsi;
    double hm, gr, jr, bias, rad, air, margin, sign = 1;
    switch (d.kind)
    {
        case 0:  hm = 10.; gr = 0.92; jr = 0.42; bias = 0.80; rad = 0.88; air = 0.15; margin = 1.30; break;   // principale
        case 1:  hm = 6.0; gr = 0.93; jr = 0.45; bias = 0.60; rad = 0.65; air = 0.45; margin = 1.30; break;   // flauto aperto
        case 2:  hm = 5.0; gr = 0.93; jr = 0.50; bias = 0.15; rad = 0.60; air = 0.25; margin = 2.00; sign = -1; break;  // tappato
        default: hm = 10.; gr = 0.84;  jr = 0.0;  bias = 0.0;  rad = 0.97; air = 0.0;  margin = 1.0; break;   // ancia
    }
    // regime morbido (getto che oscilla attorno al labbro, non un'onda quadra) e innesco forte all'attacco;
    // alla bocca irradia anche il flusso del getto: sono le armoniche pari del suono flautato
    const double mouthTable[] = { 1.6, 1.2, 0.15, 0.0 }, boostTable[] = { 5.0, 3.0, 2.5, 0.0 };
    double mouthMix = mouthTable[d.kind], boost = boostTable[d.kind], bigBoost = 1.0;
#ifdef TDC_TUNING   // solo per provare regolazioni dalla riga di comando, mai nel plugin
    if (const char* e = std::getenv (d.kind == 0 ? "TDC_P0" : (d.kind == 1 ? "TDC_P1" : (d.kind == 2 ? "TDC_P2" : "TDC_PX"))))
        std::sscanf (e, "%lf,%lf,%lf,%lf,%lf,%lf", &bias, &margin, &jr, &hm, &mouthMix, &boost);
#endif
    bias += 0.05 * (rand01 (hash (h, 1)) - 0.5);
    if (d.kind <= 1)
    {
        // canne piccole aperte: piu' vento al piede, altrimenti nell'ultima ottava non parlano
        const double small = d.kind == 0 ? std::clamp (std::log2 (f / 2500.0) / 1.8, 0.0, 1.0)
                                         : std::clamp (std::log2 (f / 5000.0) / 0.85, 0.0, 1.0);
        margin *= 1.0 + 1.6 * small;
    }
    if (d.kind < 3)
    {
        // canne grandi: bocca larga e piu' perdite, il getto le accende in pochi periodi
        const double big = std::clamp (std::log2 (260.0 / f) / 4.0, 0.0, 1.0);
        bigBoost = 1.0 + 1.5 * big + (f < 45.0 ? 1.0 * (45.0 - f) / 29.0 : 0.0);   // le canne grandi si innescano con piu' spinta
        gr -= 0.07 * big;
        // come fa l'intonatore sulle canne grandi: getto piu' lento (meno ottava) e modi alti piu' smorzati
        jr += (0.5 - jr) * big;
        hm *= 1.0 - 0.5 * big;
        bias *= 1.0 - 0.4 * big;
    }
    const double fc = std::min (hm * f, 0.40 * fsi);
    const double a = std::exp (-2 * pi * fc / fsi);
    const cd lp = onePole (a, w0);
    const double G0 = gr * std::abs (lp);

    cd B = sign * gr * lp;
    const double tau = std::max (1.5, jr * T);
    // il getto amplifica i disturbi solo in una banda attorno alla fondamentale (passa-basso sul getto)
    const double jetA = std::exp (-2 * pi * std::min (3.0 * f, 0.4 * fsi) / fsi);
    // e risponde alla velocita' acustica, non al flusso medio: passa-alto sull'ingresso del getto
    const double dcA = std::exp (-2 * pi * 0.25 * f / fsi);
    const cd hp = 1.0 - onePole (dcA, w0);
    if (d.kind < 3) B -= sign * (1.0 - G0) * std::exp (cd (0, -w0 * tau)) * onePole (jetA, w0) * hp;   // nel tappato il getto vede l'onda invertita
    double D = d.kind == 2 ? T * 0.5 + wrapPi (std::arg (B) - pi) / w0 : T + wrapPi (std::arg (B)) / w0;
    if (! Organ::rawVoicing) D *= std::pow (2.0, voicingLookup (voicingCents[d.kind], f) / 1200.0);
    D = std::max (D, 1.6);

    // ritardo intero + passa-tutto di Thiran, corretto col ritardo di fase vero alla fondamentale
    int K = (int) std::floor (D - 0.5);
    K = std::max (1, K);
    double target = D - K, delta = target, eta = 0;
    for (int it = 0; it < 4; ++it)
    {
        eta = (1 - delta) / (1 + delta);
        delta += target - allpassDelay (eta, w0);
        delta = std::clamp (delta, 0.3, 1.8);
    }
    eta = (1 - delta) / (1 + delta);

    const double sech = 1.0 / std::cosh (bias);
    pp.jetA = (float) jetA; pp.dcA = (float) dcA;
    pp.boost = (float) (boost * bigBoost);
    pp.envRel = (float) std::exp (-1.0 / (2.0 * T));
    pp.invTarget = (float) (1.0 / (0.8 * 1.1 * margin / (3.0 * std::pow (1.0 / std::cosh (bias), 2.0))));   // ~80% dell'ampiezza a regime
    pp.kickDecay = (float) std::exp (-1.0 / std::clamp (30.0 * T, 0.03 * fsi, 0.5 * fsi));   // ~30 periodi
    pp.mouthMix = (float) (mouthMix * margin / (3.0 * std::pow (1.0 / std::cosh (bias), 2.0)));
    pp.sign = (float) sign; pp.gr = (float) gr; pp.lpA = (float) a; pp.eta = (float) eta; pp.K = K;
    pp.period = (float) T; pp.jr = (float) jr; pp.jetDelay = (float) tau;
    pp.jetGain = 3.f;
    pp.bias = (float) bias; pp.biasT = (float) std::tanh (bias);
    pp.jetDrive = d.kind < 3 ? (float) (margin * (1 - G0) / (3.0 * sech * sech)) : (float) (1 - G0);
    pp.rad = (float) rad; pp.air = (float) air;
    pp.reedInc = (float) (f / fsi);

    // irraggiamento: cresce con la frequenza sopra un angolo legato alla misura della canna
    const double cornerK[] = { 1.2, 2.5, 3.0, 0.6 };
    rad = std::clamp (1.0 - w0 * cornerK[d.kind], 0.0, 0.995);
    const double rad2 = d.kind == 0 ? std::clamp (1.0 - w0 * 4.0, 0.0, 0.99) : 0.0;
    pp.rad2 = (float) rad2;
    // guadagno dell'irraggiamento mediato sulle prime armoniche (pesate come lo spettro tipico della canna)
    double radGain = 0, wsum = 0;
    for (int hk = 1; hk <= 6; ++hk)
    {
        if (d.kind == 2 && hk % 2 == 0) continue;
        const double wk = std::min (hk * w0, pi);
        const double g = std::abs (1.0 - rad * std::exp (cd (0, -wk))) * std::abs (1.0 - rad2 * std::exp (cd (0, -wk)));
        const double wt = 1.0 / hk;
        radGain += g * g * wt; wsum += wt;
    }
    radGain = std::sqrt (radGain / wsum);
    double norm;
    if (d.kind < 3) norm = 1.0 / (std::max (0.2, margin / (3.0 * sech * sech)) * radGain);
    else norm = 0.9 / radGain;
    const double typeNorm[] = { 0.55, 0.60, 0.55, 1.00 };
    if (! Organ::rawVoicing) norm *= 0.11 / std::max (1e-4, voicingLookup (voicingLevel[d.kind], f, true));
    pp.out = (float) (norm * typeNorm[d.kind] * d.level * (1.0 + 0.12 * (rand01 (hash (h, 2)) - 0.5)));

    const double tOn = (d.kind == 3 ? 0.003 + 0.012 * std::sqrt (65.4 / f) : 0.004 + 0.032 * std::sqrt (65.4 / f));
    const double tOff = 0.003 + 0.014 * std::sqrt (65.4 / f);
    // ogni canna ha il suo carattere all'attacco, come le canne vere: piu' o meno spunto, piu' o meno pronta
    pp.chiffVar = (float) (0.45 + 1.1 * rand01 (hash (h, 7)));
    const double tOnVar = tOn * (0.75 + 0.6 * rand01 (hash (h, 8)));
    pp.onRate = (float) (1 - std::exp (-1.0 / (std::min (tOnVar, 0.14) * fsi)));
    pp.offRate = (float) (1 - std::exp (-1.0 / (std::min (tOff, 0.06) * fsi)));
    pp.weight = (float) (std::clamp (std::sqrt (65.4 / f), 0.15, 2.0) * d.level * (d.kind == 3 ? 1.3 : 1.0));

    // facciata: canne del DO a sinistra, del DO# a destra, i bassi verso il centro
    const double side = (k % 2 == 0) ? -1.0 : 1.0;
    double spread = 0.25 + 0.75 * std::min (1.0, std::abs (k - 48) / 40.0);
    if (d.kind == 3) spread *= 0.4;
    if (f < 70) spread *= 0.5;
    if (d.division == pedale) spread = 0.55 + 0.25 * std::min (1.0, std::abs (k - 36) / 24.0);   // torri laterali
    pp.pos = (float) (side * spread);   // la larghezza stereo si applica in render
    pp.onsetScale = (float) std::min (1.0, f / 220.0);   // nelle canne lunghe la turbolenza si accumula
    pp.chiffDecay = (float) std::exp (-1.0 / ((0.02 + 0.5 * std::min (tOn, 0.12)) * (0.65 + 0.8 * rand01 (hash (h, 9))) * fsi));
}

void Organ::noteOn (int key, int div)
{
    if (key < 0 || key >= numKeys) return;
    div = div == pedale ? 1 : 0;
    keyDown[(size_t) div][(size_t) key] = true;
    keyHeld[(size_t) div][(size_t) key] = true;
}

void Organ::noteOff (int key, int div)
{
    if (key < 0 || key >= numKeys) return;
    div = div == pedale ? 1 : 0;
    keyDown[(size_t) div][(size_t) key] = false;
    if (! sustainOn) keyHeld[(size_t) div][(size_t) key] = false;
}

void Organ::sustain (bool on)
{
    sustainOn = on;
    if (! on) keyHeld = keyDown;
}

void Organ::panic()
{
    for (auto& a : keyDown) a.fill (false);
    for (auto& a : keyHeld) a.fill (false);
    sustainOn = false; wheel = 0;
    for (auto& pp : pipes)
    {
        pp.valve = 0; pp.active = false; pp.dirty = true; pp.energy = 0; pp.chiffEnv = 0; pp.kick = 0; pp.delay = 0;
    }
    for (auto& l : lines) { std::fill (l.b.begin(), l.b.end(), 0.f); l.lp = 0; }
    std::fill (pre.begin(), pre.end(), 0.f);
    std::fill (histL.begin(), histL.end(), 0.f); std::fill (histR.begin(), histR.end(), 0.f);
    dcL = dcR = dcxL = dcxR = 0; limEnv = 0; limGain = 1;
    exprLp = exprLpR = 0;
    for (auto& k : keyLevel) k.store (0.f);
    for (auto& k : pedalLevel) k.store (0.f);
}

void Organ::windStep (int n)
{
    // mantice: serbatoio come massa-molla, cede in proporzione alle canne che suonano
    float demand = 0;
    for (auto& pp : pipes) if (pp.active) demand += pp.weight * pp.valve;
    const float P0 = 0.75f + 0.5f * p.wind;
    const float target = P0 / (1.f + 0.05f * p.windLive * demand);
    const float wn = 2.f * (float) pi * 2.6f, zeta = 0.75f - 0.45f * p.windLive;
    const float tremHz = 3.5f + 4.f * p.tremRate;
    const float depth = (p.tremolo ? p.tremDepth * 0.12f : 0.f) + wheel * 0.08f;
    const int sub = 16;
    const float dt = (float) (sub / fsi);
    for (int i = 0; i < n; i += sub)
    {
        const float acc = wn * wn * (target - pRes) - 2.f * zeta * wn * pVel;
        pVel += acc * dt; pRes += pVel * dt;
        tremPhase += tremHz * dt; if (tremPhase >= 1.f) tremPhase -= 1.f;
        const float wobble = 1.f + depth * std::sin (2.f * (float) pi * tremPhase) + 0.004f * p.windLive * white (windRng);
        const float v = std::max (0.f, pRes * wobble);
        for (int j = i; j < std::min (n, i + sub); ++j) pressBuf[(size_t) j] = v;
    }
    windShown.store (pRes / P0);
}


float Organ::renderPipe (Pipe& pp, float vt, float airAmt, float chiffAmt, float gL, float gR, int n, float* L, float* R)
{
    float* bore = pp.bore.data();
    const int M = (int) pp.bore.size();
    float* jet = pp.jet.data();
    const int MJ = (int) pp.jet.size();
    int w = pp.w, jw = pp.jw;
    float ax = pp.ax, ay = pp.ay, lp = pp.lp, yPrev = pp.yPrev, valve = pp.valve, chiff = pp.chiffEnv, ph = pp.phase;
    const float eta = pp.eta, b1 = 1.f - pp.lpA, refl = pp.sign * pp.gr, drive = pp.jetDrive, J = pp.jetGain, bias = pp.bias, biasT = pp.biasT;
    const float rad = pp.rad, out = pp.out, airN = pp.air * airAmt, chiffDecay = pp.chiffDecay;
    const float onsetN = (0.03f + 0.35f * chiffAmt) * pp.onsetScale, jetSign = -pp.sign, rad2 = pp.rad2;
    float oPrev = pp.oPrev, jlp = pp.jlp, pPrev = pp.pPrev;
    const float frontK = pp.kind < 3 ? 0.6f : 0.f;
    const float jb1 = 1.f - pp.jetA, db1 = 1.f - pp.dcA;
    float ydc = pp.ydc;
    const float rate = vt > valve ? pp.onRate : pp.offRate;
    const int K = pp.K;
    uint32_t rng = pp.rng;
    float peak = 0;

    // getto piu' lento con meno vento: il tempo di volo cresce come 1/sqrt(p), qui attenuato
    const float pAvg = std::max (0.2f, pressBuf[(size_t) (n / 2)]);
    float jd = std::clamp (pp.jetDelay * std::pow (pAvg, -0.25f), 1.f, (float) MJ - 3.f);
    const int jdi = (int) jd;
    const float jdf = jd - (float) jdi;

    float jetFlow = 0, kick = pp.kick, shimmer = 1.f;
    const float mouthMix = pp.mouthMix, boost = pp.boost, kickDecay = pp.kickDecay, envRel = pp.envRel, invTarget = pp.invTarget;
    float yEnv = pp.yEnv;
    int delay = pp.delay;
    for (int i = 0; i < n; ++i)
    {
        if (delay > 0) --delay;
        else valve += (vt - valve) * rate;
        const float P = pressBuf[(size_t) i] * valve;
        const float front = (P - pPrev) * frontK;      // fronte di pressione all'apertura del ventilabro
        pPrev = P;
        int ri = w - K; if (ri < 0) ri += M;
        const float x = bore[ri];
        const float y = eta * x + ax - eta * ay;      // ritorno dell'onda alla bocca
        ax = x; ay = y;
        lp += b1 * (y - lp);                          // perdite lungo la canna e all'estremita'
        float in = refl * lp + front;
        if (pp.kind < 3)
        {
            // getto sul labbro: devia con la velocita' acustica alla bocca, con il suo tempo di volo
            ydc += db1 * (y - ydc);
            jet[jw] = jetSign * (y - ydc) + white (rng) * (airN + chiffAmt * chiff);
            int r0 = jw - jdi; if (r0 < 0) r0 += MJ;
            int r1 = r0 - 1; if (r1 < 0) r1 += MJ;
            jlp += jb1 * (jet[r0] + jdf * (jet[r1] - jet[r0]) - jlp);
            const float jv = jlp;
            if (++jw >= MJ) jw = 0;
            jetFlow = P * (fastTanh (J * jv + bias) - biasT);
            // innesco: spinta alta finche' l'oscillazione non arriva al suo livello, poi il getto si aggancia
            yEnv = std::max (std::abs (y), yEnv * envRel);
            const float hook = std::max (0.f, 1.f - yEnv * invTarget);
            in += drive * (1.f + boost * kick * hook) * jetFlow;
            if (valve > 0.7f && hook < 0.3f) kick *= kickDecay;   // l'innesco si consuma solo a vento arrivato e canna agganciata
            in += white (rng) * onsetN * chiff * valve;      // turbolenza all'apertura del ventilabro
            chiff *= chiffDecay;
        }
        else
        {
            // ancia battente: soffio con chiusura brusca, apertura piu' breve con piu' vento
            // la lamina non batte mai due volte uguale: piccole irregolarita' di periodo e d'ampiezza
            ph += pp.reedInc * (1.f + 0.0012f * white (rng)); if (ph >= 1.f) { ph -= 1.f; shimmer = 1.f + 0.04f * white (rng); }
            const float oq = std::clamp (0.78f - 0.22f * P, 0.4f, 0.8f);
            const float tp = 0.66f * oq;
            float s = 0;
            if (ph < tp) s = 0.5f - 0.5f * std::cos ((float) pi * ph / tp);
            else if (ph < oq) s = std::cos (0.5f * (float) pi * (ph - tp) / (oq - tp));
            in += drive * P * s * shimmer;
        }
        bore[w] = in;
        if (++w >= M) w = 0;
        // alla bocca irradia anche il flusso del getto, sbilanciato sul labbro: e' li' che nascono le armoniche pari
        const float mouth = y + mouthMix * jetFlow;
        const float o1 = mouth - rad * yPrev;          // irraggiamento dalla bocca o dal padiglione
        const float o = (o1 - rad2 * oPrev) * out;     // canne strette: bocca piu' brillante
        yPrev = mouth; oPrev = o1;
        L[i] += o * gL;
        R[i] += o * gR;
        peak = std::max (peak, std::abs (y));
    }
    if (chiff < 1e-5f) chiff = 0.f;
    pp.delay = vt > 0.5f ? delay : 0;
    pp.w = w; pp.jw = jw; pp.ax = ax; pp.ay = ay; pp.lp = lp; pp.yPrev = yPrev; pp.oPrev = oPrev; pp.jlp = jlp; pp.pPrev = pPrev; pp.ydc = ydc; pp.kick = kick < 1e-5f ? 0.f : kick; pp.yEnv = yEnv; pp.valve = valve; pp.chiffEnv = chiff; pp.phase = ph; pp.rng = rng;
    return peak;
}

namespace
{
// numeri denormali azzerati: le code che si spengono altrimenti rallentano il processore di 10-100 volte
struct NoDenormals
{
#if defined(__SSE__) || defined(_M_X64) || defined(_M_IX86)
    unsigned int old = _mm_getcsr();
    NoDenormals() { _mm_setcsr (old | 0x8040); }
    ~NoDenormals() { _mm_setcsr (old); }
#elif defined(__aarch64__)
    uint64_t old = 0;
    NoDenormals() { asm volatile ("mrs %0, fpcr" : "=r"(old)); asm volatile ("msr fpcr, %0" :: "r"(old | (1ull << 24))); }
    ~NoDenormals() { asm volatile ("msr fpcr, %0" :: "r"(old)); }
#endif
};
}

void Organ::render (float* left, float* right, int nTotal, const float* addL, const float* addR)
{
    NoDenormals guard;
    if (needConfig) configure();
    int done = 0;
    while (done < nTotal)
    {
        const int n = std::min (maxBlock, nTotal - done);
        const int ni = n * os;
        std::fill (iL.begin(), iL.begin() + ni, 0.f);
        std::fill (iR.begin(), iR.begin() + ni, 0.f);
        windStep (ni);

        const float airAmt = 0.02f + 0.08f * p.air;
        const float chiffAmt = 0.12f * p.chiff;   // il rumore dello spunto esce anche dalla bocca: va dosato
        std::array<float, numKeys> lvl {}, plvl {};
        int speaking = 0;
        for (int r = 0; r < numRanks; ++r)
        {
            const auto& d = rankTable[(size_t) r];
            const bool stopOn = stopGate[(size_t) d.stop] > 0.5f;
            for (int k = 0; k < numKeys; ++k)
            {
                auto& pp = pipes[(size_t) (r * numKeys + k)];
                const bool held = d.division == pedale ? keyHeld[1][(size_t) k]
                                                       : (keyHeld[0][(size_t) k] || (p.tiraPedale && keyHeld[1][(size_t) k]));
                const bool want = stopOn && held && pp.exists;
                if (! pp.active)
                {
                    if (! want) continue;
                    if (pp.dirty)
                    {
                        std::fill (pp.bore.begin(), pp.bore.end(), 0.f);
                        std::fill (pp.jet.begin(), pp.jet.end(), 0.f);
                        pp.ax = pp.ay = pp.lp = pp.yPrev = pp.oPrev = pp.jlp = pp.pPrev = pp.ydc = 0; pp.dirty = false;
                    }
                    pp.active = true;
                    pp.phase = 0;
                }
                if (want && pp.valve < 0.3f && pp.chiffEnv < 0.05f && pp.delay == 0 && pp.kick < 0.05f)
                {
                    // nuova nota: spunto e innesco, mai due volte uguali; il vento arriva alle canne in tempi un po' diversi
                    pp.rng = hash (pp.rng, (uint32_t) ++noteCounter);
                    pp.chiffEnv = pp.chiffVar * (0.7f + 0.6f * rand01 (pp.rng));
                    pp.kick = 1.f; pp.yEnv = 0.f;
                    pp.delay = (int) (rand01 (hash (pp.rng, 3)) * 0.010 * fsi);
                }
                const float pos = std::clamp (pp.pos * p.width, -1.f, 1.f);
                const float gL = std::cos ((pos + 1.f) * 0.25f * (float) pi), gR = std::sin ((pos + 1.f) * 0.25f * (float) pi);
                const float pk = renderPipe (pp, want ? 1.f : 0.f, airAmt, chiffAmt, gL, gR, ni, iL.data(), iR.data());
                pp.energy = pk;
                if (! want && pp.valve < 1e-3f && pk < 2e-5f) { pp.active = false; pp.valve = 0; }
                if (want) { ++speaking; auto& L = d.division == pedale ? plvl : lvl; L[(size_t) k] = std::max (L[(size_t) k], pp.valve); }
            }
        }
        pipesSpeaking.store (speaking);
        for (int k = 0; k < numKeys; ++k) { keyLevel[(size_t) k].store (lvl[(size_t) k]); pedalLevel[(size_t) k].store (plvl[(size_t) k]); }

        float* L = left + done;
        float* R = right + done;
        // ritorno alla frequenza dell'ospite
        if (os == 2)
        {
            const int taps = (int) fir.size();
            for (int i = 0; i < n; ++i)
            {
                for (int s = 0; s < 2; ++s)
                {
                    hpos = (hpos == 0 ? taps : hpos) - 1;
                    histL[(size_t) hpos] = histL[(size_t) (hpos + taps)] = iL[(size_t) (2 * i + s)];
                    histR[(size_t) hpos] = histR[(size_t) (hpos + taps)] = iR[(size_t) (2 * i + s)];
                }
                float aL = 0, aR = 0;
                const float* hl = histL.data() + hpos;
                const float* hr = histR.data() + hpos;
                for (int t = 0; t < taps; ++t) { aL += fir[(size_t) t] * hl[t]; aR += fir[(size_t) t] * hr[t]; }
                L[i] = aL; R[i] = aR;
            }
        }
        else
        {
            std::copy (iL.begin(), iL.begin() + n, L);
            std::copy (iR.begin(), iR.begin() + n, R);
        }

        if (addL != nullptr && addR != nullptr)
            for (int i = 0; i < n; ++i) { L[i] += addL[done + i]; R[i] += addR[done + i]; }

        // cassa espressiva: le gelosie chiuse abbassano e scuriscono
        const float eTarget = std::clamp (p.expression * exprCC, 0.f, 1.f);
        const float eCoef = (float) (1 - std::exp (-1.0 / (0.05 * fsHost)));
        for (int i = 0; i < n; ++i)
        {
            exprSm += (eTarget - exprSm) * eCoef;
            const float fc = 900.f + 19000.f * exprSm * exprSm;
            const float a = 1.f - std::exp (-2.f * (float) pi * std::min (fc, (float) fsHost * 0.45f) / (float) fsHost);
            const float g = 0.25f + 0.75f * exprSm;
            exprLp += a * (L[i] - exprLp); exprLpR += a * (R[i] - exprLpR);
            L[i] = exprLp * g; R[i] = exprLpR * g;
        }

        reverb (L, R, n);

        const float vol = 2.f * p.volume * p.volume;
        const float limRel = (float) std::exp (-1.0 / (0.15 * fsHost));
        for (int i = 0; i < n; ++i)
        {
            // taglio della continua e protezione morbida
            float l = L[i], r = R[i];
            dcL = l - dcxL + 0.9995f * dcL; dcxL = l;
            dcR = r - dcxR + 0.9995f * dcR; dcxR = r;
            l = dcL * vol; r = dcR * vol;
            // limitatore di picco morbido (soglia -1 dBFS): il tutti non distorce
            const float a = std::max (std::abs (l), std::abs (r));
            limEnv = a > limEnv ? a : limEnv * limRel;
            const float want = limEnv > 0.89f ? 0.89f / limEnv : 1.f;
            limGain += (want < limGain ? 0.5f : 0.0008f) * (want - limGain);
            auto soft = [] (float v) { const float m = std::abs (v); return m < 0.95f ? v : std::copysign (0.95f + 0.05f * std::tanh ((m - 0.95f) / 0.05f), v); };
            L[i] = soft (l * limGain);
            R[i] = soft (r * limGain);
        }
        done += n;
    }
}

void Organ::reverb (float* L, float* R, int n)
{
    const float scale = 0.8f + 1.6f * p.size;
    const float rt60 = 1.8f + 6.f * p.size;
    const float base[8] = { 31.3f, 37.9f, 41.7f, 47.3f, 53.1f, 61.7f, 67.9f, 73.3f };
    for (int i = 0; i < 8; ++i)
    {
        auto& l = lines[(size_t) i];
        l.len = std::clamp ((int) (base[i] * 0.001f * scale * (float) fsHost), 8, (int) l.b.size() - 2);
        l.g = std::pow (10.f, -3.f * (float) l.len / (rt60 * (float) fsHost));
    }
    preLen = std::clamp ((int) ((0.02f + 0.05f * p.size) * (float) fsHost), 1, (int) pre.size() - 1);
    const float damp = 0.35f + 0.3f * (1.f - p.size);
    const float wet = p.church * 0.55f, dry = 1.f - 0.35f * p.church;
    if (p.church <= 0.001f) return;
    for (int i = 0; i < n; ++i)
    {
        pre[(size_t) preW] = 0.5f * (L[i] + R[i]);
        int pr = preW - preLen; if (pr < 0) pr += (int) pre.size();
        const float in = pre[(size_t) pr];
        if (++preW >= (int) pre.size()) preW = 0;
        float o[8], sum = 0;
        for (int k = 0; k < 8; ++k)
        {
            auto& l = lines[(size_t) k];
            int rr = l.w - l.len; if (rr < 0) rr += (int) l.b.size();
            l.lp += damp * (l.b[(size_t) rr] - l.lp);
            o[k] = l.lp * l.g;
            sum += o[k];
        }
        sum *= 0.25f;   // Householder 8x8: I - 2/N
        float wl = 0, wr = 0;
        for (int k = 0; k < 8; ++k)
        {
            auto& l = lines[(size_t) k];
            l.b[(size_t) l.w] = o[k] - sum + in * ((k & 1) ? 0.35f : -0.35f);
            if (++l.w >= (int) l.b.size()) l.w = 0;
            if (k & 1) wr += o[k]; else wl += o[k];
        }
        L[i] = L[i] * dry + wl * wet;
        R[i] = R[i] * dry + wr * wet;
    }
}
}
