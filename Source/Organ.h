// MBStudio91 Tubi di Chiesa - organo a canne a modelli fisici.
// Nessun campione: ogni canna e' simulata come in CHIMERA (github.com/jamesondh/chimera-vocal-synth)
// si simula la voce: una sorgente d'aria (getto sul labbro o ancia battente) che eccita un risonatore
// (la canna, guida d'onda con perdite), alimentata da un mantice comune che cede e respira.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace tdc
{
enum Stop
{
    bordone16, principale8, tappato8, voceUmana8, ottava4, flauto4, flautoXII,
    decimaquinta, decimanona, ripieno, tromba8,
    // pedale
    contrabbasso16, subbasso16, ottavaBasso8, trombone8, numStops
};

constexpr int firstPedalStop = contrabbasso16;
enum Division { manuale = 0, pedale = 1 };

enum Temperament { equabile = 0, vallotti, kirnberger3, mesotonico, numTemperaments };

struct Params
{
    std::array<bool, numStops> stops {};
    bool tiraPedale = false;  // unione: i registri del manuale suonano anche dalla pedaliera
    float wind = 0.5f;        // pressione del mantice 0..1
    float windLive = 0.4f;    // vento vivo: quanto cede e respira il mantice coi grandi accordi
    bool tremolo = false;
    float tremRate = 0.45f, tremDepth = 0.45f;
    float chiff = 0.5f;       // attacco (spunto) delle canne ad anima
    float air = 0.3f;         // soffio nel getto
    float church = 0.35f, size = 0.6f;
    float width = 0.7f;
    float tuneA = 440.f;
    int temperament = equabile;
    float expression = 1.f;   // cassa espressiva (anche CC 11)
    float volume = 0.7f;
};

struct RankDef
{
    Stop stop;
    const char* name;
    float ratio;     // 8' = 1, 16' = 0.5, 4' = 2 ...
    int kind;        // 0 principale, 1 flauto aperto, 2 tappato, 3 ancia
    float level;
    float fTop;      // sopra questa frequenza la fila ritorna all'ottava sotto (ritornello)
    int firstKey;    // registri spezzati: suonano da questo tasto in su
    float beat;      // Hz di battimento (voce umana), 0 = nessuno
    int division;    // 0 manuale, 1 pedale
};

constexpr int numRanks = 17;
const std::array<RankDef, numRanks>& ranks();
const char* stopName (int stop);
const char* temperamentName (int t);
double temperamentCents (int temperament, int pitchClass);   // scarto dall'equabile, LA = 0

class Organ
{
public:
    static constexpr int numKeys = 128;

    Organ();
    void prepare (double hostRate, int maxBlock);
    void setParams (const Params&);
    void noteOn (int key, int division = manuale);
    void noteOff (int key, int division = manuale);
    void sustain (bool);
    void modWheel (float v) { wheel = v; }
    void expressionCC (float v) { exprCC = v; }
    void panic();
    // addL/addR (facoltativi): suono esterno (la SoundFont) che entra nella stessa cassa espressiva e nella stessa chiesa
    void render (float* left, float* right, int n, const float* addL = nullptr, const float* addR = nullptr);

    // telemetria per il pannello
    std::array<std::atomic<float>, numKeys> keyLevel {}, pedalLevel {};
    std::atomic<float> windShown { 0.f };
    std::atomic<int> pipesSpeaking { 0 };
    double internalRate() const { return fsi; }
    float pipeFrequency (int rank, int key) const;   // per le prove
    static inline bool rawVoicing = false;           // solo per la taratura: senza tabelle di regolazione

private:
    struct Pipe
    {
        // configurazione
        float f = 0, sign = 1, gr = 0.98f, lpA = 0.5f, eta = 0, jr = 0.45f, jetDrive = 0, jetGain = 3, bias = 0, biasT = 0;
        float out = 1, air = 0, panL = 0.7f, panR = 0.7f, onRate = 0.01f, offRate = 0.01f, rad = 0.6f, weight = 1;
        float period = 100, jetDelay = 40, reedInc = 0, pos = 0, chiffDecay = 0.999f, onsetScale = 1, jetA = 0, jlp = 0, pPrev = 0, dcA = 0, ydc = 0, mouthMix = 0, boost = 0, kick = 0, kickDecay = 0.999f, envRel = 0.99f, invTarget = 1, yEnv = 0, chiffVar = 1;
        int delay = 0;
        int K = 10, kind = 0;
        bool exists = false;
        // stato
        std::vector<float> bore, jet;
        int w = 0, jw = 0;
        float ax = 0, ay = 0, lp = 0, yPrev = 0, oPrev = 0, rad2 = 0, valve = 0, chiffEnv = 0, phase = 0, srcPrev = 0, energy = 0;
        uint32_t rng = 1;
        bool active = false, dirty = false;
    };

    void configure();
    void configurePipe (Pipe&, int rank, int key);
    void allocate();
    float renderPipe (Pipe&, float valveTarget, float airAmt, float chiffAmt, float gL, float gR, int n, float* L, float* R);
    void windStep (int n);
    void reverb (float* L, float* R, int n);

    double fsHost = 48000, fsi = 96000;
    int os = 2, maxBlock = 512;
    Params p;
    bool needConfig = true;
    float lastTune = -1; int lastTemper = -1;
    std::vector<Pipe> pipes;   // numRanks * numKeys
    std::array<std::array<bool, numKeys>, 2> keyDown {}, keyHeld {};
    bool sustainOn = false;
    std::array<float, numStops> stopGate {};

    // mantice
    float pRes = 1, pVel = 0, tremPhase = 0, wheel = 0, exprCC = 1, exprSm = 1, exprLp = 0, exprLpR = 0;
    // buffer interni
    std::vector<float> iL, iR, pressBuf;
    // decimatore 2x
    std::vector<float> fir, histL, histR;
    int hpos = 0;
    // chiesa: FDN a 8 linee
    struct Line { std::vector<float> b; int w = 0, len = 1; float g = 0.9f, lp = 0; };
    std::array<Line, 8> lines;
    std::vector<float> pre; int preW = 0, preLen = 1;
    float revDamp = 0.3f;
    float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, limEnv = 0, limGain = 1;
    uint32_t windRng = 7, noteCounter = 0;
};
}
