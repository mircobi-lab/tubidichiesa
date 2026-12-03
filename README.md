# MBStudio91 Tubi di Chiesa

Organo a canne a modelli fisici, in formato VST3, AU (Mac) e applicazione autonoma, con il pannello hardware MBStudio91.
Nessun campione registrato: ogni canna viene calcolata mentre suona.

![pannello](docs/pannello.png)

## Da dove viene

L'idea di partenza è [CHIMERA](https://github.com/jamesondh/chimera-vocal-synth) di Jameson Hodge, un sintetizzatore di voce
che non usa campioni ma simula l'aria che passa da polmoni, corde vocali e tratto vocale. Qui la stessa catena è applicata
all'organo, con il codice scritto da zero (da CHIMERA non è stato copiato codice):

| CHIMERA (voce) | Tubi di Chiesa (organo) |
|---|---|
| polmoni, pressione sottoglottica | mantice comune a tutte le canne, che cede con i grandi accordi e oscilla un poco quando il vento riparte |
| corde vocali (sorgente) | getto d'aria sul labbro della canna, con il suo tempo di volo, oppure ancia battente per la Tromba |
| tratto vocale (risonatore) | il corpo della canna, una guida d'onda con perdite: aperta o tappata (solo armoniche dispari) |
| labbra, irraggiamento | bocca della canna o padiglione dell'ancia; dalla bocca irradia anche il flusso del getto, che batte sul labbro un po' fuori centro: da li' vengono le armoniche pari del suono flautato |
| controllore del tono sulla tensione | ogni canna è accordata sulla fase reale dell'anello getto-canna, poi rifinita con una tabella di regolazione misurata |
| interfaccia animata dallo stato del motore | la facciata del pannello mostra le canne che suonano e il manometro del vento |

## Registri

Undici registri al manuale e quattro al pedale, diciassette file di canne. I nomi e i piedi seguono la tradizione italiana.

| Registro | Canne | Note |
|---|---|---|
| Bordone 16' | tappate | un'ottava sotto |
| Principale 8' | principale | il fondo dell'organo |
| Flauto tappato 8' | tappate | quasi solo armoniche dispari |
| Voce umana 8' | principale accordato crescente | solo nei soprani (dal DO centrale), batte lentamente col Principale (circa 2 Hz al DO centrale) |
| Ottava 4' | principale | |
| Flauto in VIII 4' | flauto aperto | |
| Flauto in XII | flauto aperto | quinta giusta sopra l'ottava (2 2/3') |
| Decimaquinta 2' | principale | |
| Decimanona 1 1/3' | principale | |
| Ripieno III | XXII, XXVI, XXIX | le file ritornano all'ottava sotto in acuto (ritornelli) |
| Tromba 8' | ancia | |

Pedale:

| Registro | Canne | Note |
|---|---|---|
| Contrabbasso 16' | principale | |
| Subbasso 16' | tappate | |
| Ottava di basso 8' | principale | |
| Trombone 8' | ancia | |

Con **Tira pedale** i registri del manuale suonano anche dalla pedaliera. Nella facciata le canne del pedale si
accendono in blu, quelle del manuale in verde; nello stereo il pedale sta nelle torri ai lati.

C'è anche il **Tremolo** (ondulazione del vento). Le mutazioni (XII, XIX, XXVI) sono intervalli giusti rispetto al tasto,
come nelle canne vere, non quinte temperate.

## Estensione

Suonano tutti i 128 tasti MIDI, da DO-1 a SOL9. Dove una canna vera non può esistere si fa come negli organi:

- in basso nessuna canna scende sotto i 16 Hz (la misura di un 32'): sotto, la fila riprende un'ottava sopra;
- in alto le file tornano indietro di un'ottava sopra i 9 kHz, le file del ripieno sopra i 5,3 kHz, la Tromba sopra i 2,3 kHz.

Il getto ha un innesco: all'attacco spinge forte finche' la canna non arriva al suo livello, poi si assesta su un regime
morbido. Cosi' le canne parlano in fretta ma a regime non diventano un'onda quadra (che suonerebbe come un'ancia o una
fisarmonica). Da canna a canna c'e' uno scarto d'intonazione di +-1,8 cent, come negli organi veri: negli accordi e nel
ripieno le armoniche delle file interferiscono lentamente fra loro. Anche l'attacco non e' mai uguale: ogni canna ha
il suo spunto (piu' o meno soffio, piu' o meno pronta) e a ogni pressione del tasto il vento arriva alle canne con
qualche millesimo di secondo di differenza e uno spunto un po' diverso.

Le canne più grandi parlano lentamente, come quelle vere: un DO di 8' (65 Hz) impiega circa 0,2-0,3 secondi, il DO3 e il
DO centrale circa 0,12, dal DO5 in su meno di 0,07; le canne da 16-30 Hz circa mezzo secondo.

## Pedaliera

La pedaliera arriva su un canale MIDI a parte (il 2 di partenza, si cambia dal pannello). Chi ha una sola tastiera
può scegliere "PEDALE DALLA TASTIERA": i tasti sotto la nota scelta (da DO1 a DO4) suonano il pedale invece del
manuale. Sul pannello c'è una pedaliera di 32 tasti (DO1-SOL3) da suonare col mouse; dal MIDI suonano tutti i 128 tasti.

## SoundFont

Si può caricare un file SF2 o SF3 che suona insieme alle canne: un preset sul manuale e uno sulla pedaliera
(per esempio archi sopra e contrabbasso pizzicato sotto), con livello e ottava. La SoundFont passa dalla stessa cassa
espressiva e dalla stessa chiesa dell'organo, segue il corista del LA (non il temperamento) e risponde alla velocita'
dei tasti, a differenza delle canne. Il percorso del file resta salvato nel progetto: se il file viene spostato,
l'organo suona lo stesso e la SoundFont va ricaricata. Il motore e' TinySoundFont, lo stesso di Campione.

## Comandi

- **Mantice**: pressione (volume e brillantezza insieme), vento vivo (quanto cede e respira con i grandi accordi).
- **Tremolo**: velocità e profondità.
- **Canne**: spunto (il soffio all'attacco), soffio (rumore d'aria nel getto).
- **Chiesa**: riverbero, ampiezza dell'ambiente, larghezza stereo. Le canne del DO stanno a sinistra e quelle del DO# a destra,
  come nelle due campate di una facciata.
- **Accordatura**: corista del LA da 415 a 466 Hz (440 di partenza) e temperamento: equabile, Vallotti, Kirnberger III,
  mesotonico a 1/4 di comma.
- **Uscita**: cassa espressiva (anche col CC 11), volume.
- 15 combinazioni pronte (Principale, Ripieno, Pieno con Tromba, Voce umana, Cornetto, Tutti...), salvabili in
  `Documenti/MBStudio91/Tubi di Chiesa`.
- **PANIC**, **LEARN** e **CONTROLLER** come negli altri plugin MBStudio91: clic destro su qualsiasi comando per il MIDI Learn,
  profili pronti per i controller Novation, AKAI, M-Audio e Ableton Push 2.

MIDI: per le canne la velocità non conta (l'organo non ha dinamica al tasto), il pedale di risonanza tiene le note, la rotella di
modulazione aggiunge tremolo, CC 11 è la cassa espressiva, CC 120/123 spengono tutto.

## Prove

`tdc_render test 48000` suona ogni registro su ogni tasto e misura intonazione, livello e stabilità. Risultato a 48 kHz
e 44,1 kHz su tutti i 128 tasti:

- errore medio d'intonazione fra 0,1 e 0,5 cent a seconda del registro, peggiore sotto i 3,2 cent
  (in piu' c'e' lo scarto voluto di +-1,8 cent da canna a canna);
- nessuna canna instabile dopo 2 secondi, nessun valore non valido;
- tutti i registri con 10 note tenute (125 canne): circa il 14% di un core di uno Xeon a 2,1 GHz.

I temperamenti sono calcolati dal giro delle quinte e coincidono con le tabelle pubblicate: Vallotti come la tabella di
[Wikipedia](https://en.wikipedia.org/wiki/Vallotti_temperament) (LA = 0), Kirnberger III entro l'arrotondamento della
[tabella dei cent di hpschd.nu](https://hpschd.nu/tech/tun/cents.html) (controllati il 3 dicembre 2026).

`tdc_render calib` rifà la tabella di regolazione (`Source/Voicing.inc`) dopo una modifica al modello delle canne;
`tdc_render demo file.wav` scrive un brano di prova. `python3 tools/make_test_sf2.py prova.sf2` crea una piccola
SoundFont sintetica per provare il caricamento.

## Installazione

Le versioni pronte si scaricano dalla pagina **Releases**: GitHub le compila a ogni aggiornamento (Mac universale,
Windows x64, Linux x64). Sul Mac il plugin non è firmato da Apple; dopo averlo copiato:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Tubi di Chiesa.vst3" ~/Library/Audio/Plug-Ins/Components/"Tubi di Chiesa.component"
```

Per compilarlo da sé: `cmake -S . -B build && cmake --build build --config Release` (scarica JUCE 9.0.5).

## Licenze

Codice sotto GPL 3.0. Font Bebas Neue e Antonio sotto SIL Open Font License 1.1 (file in `MBStudioUI/fonts`).
TinySoundFont di Bernhard Schelling sotto licenza MIT (`third_party/TinySoundFont/LICENSE`), stb_vorbis di Sean Barrett
di pubblico dominio o MIT, a scelta.
JUCE è di Raw Material Software.
