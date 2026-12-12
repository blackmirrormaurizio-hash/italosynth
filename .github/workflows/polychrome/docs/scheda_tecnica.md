# Polychrome VST3 — scheda tecnica e piano

Stato: tre blocchi di codice scritti (oscillatore master + catena divisori,
gate e inviluppo TDA1008, sezione Percussive) e plugin VST3 compilabile.
Fonte primaria: service manual Farfisa Polychrome (13 tavole), scaricato in
`polychrome/manual/p1.pdf`.
Target: macOS su Apple Silicon (M1, Sequoia 15.3). Vedi le sezioni 3 e 6.
Vedi la sezione 7 per lo stato del codice e come compilare.

Regola di fondo: niente campioni come base. Tutto nasce dallo schema elettrico.
I campioni restano solo come controllo finale, se mai ci saranno registrazioni.

---

## 1. Polychrome: catena del segnale (dalle tavole)

### 1.1 Generazione e scansione (PA-1110, DWG 3)

- PLL 4046 = oscillatore master. Il pitch si regola con un trimmer.
- Contatori 4520/4017 generano i 6 segnali di scansione; un contatore a 64
  produce gli indirizzi delle note.
- Conversione seriale → parallelo: ogni tasto riceve un impulso.
- TDA1008 = switch e inviluppo per tasto. Il tasto non genera la nota: apre un
  gate su un segnale già diviso. Questo dà il tipico attacco "duro" del coro.
- Split programmabile, double octave, touch control, noise switch, cancel
  phaser modulation.

### 1.2 Sezioni sonore (PA-1106 DWG 5, PA-1108 DWG 6)

- **Percussive**: piano, honky tonk, harpsichord. Filtri dedicati, V.C.A.,
  driver, A.D.S.R. separato, tremolo.
- **Ensemble / Strings**: accordion filter, driver, V.C.A., A.D.S.R.,
  strings filter, strings attack, V.C.F. brill.
- **Vocal chorus**: 3 oscillatori (OSC 1-2-3), 3 generatori, convertitore
  corrente-tensione, filtri passa-basso, V.C.F., V.C.A., envelope module,
  attack oscillator, resonance/out cutoff.
- Uscite separate: main, chorus, cuffia. Il phaser non tratta il coro.

### 1.3 Coro (PA-1178 DWG 12, PA-1190, PA-1197)

- Linee BBD **TDA1022** (ritardo veloce PA-1043/1 e lento PA-1043/3).
- Due LFO: 0,6 Hz (lento) e 5 Hz (veloce), modulatori a 4 transistor.
- Filtri passa-basso 24 dB prima e dopo le linee, mixer, CA3080, µA741/LM324.

### 1.4 Phaser (PA-1109 DWG 10)

- Phaser a più stadi con oscillatore di scansione proprio, mixer, muting,
  preamplificatore, controllo di volume e amplificatore cuffia.

---

## 2. Effetti aggiunti al Polychrome

Solo due blocchi, tutti da schema, tutti esclusi di default, così il suono
originale resta intatto.

### 2.1 Phaser alternativo: Electro-Harmonix Small Stone (Issue J, 1977)

Scelto perché è il phaser italiano-percepito dell'epoca: Jarre lo usava sulle
string machine. Dà il "vortice" che il phaser Polychrome non ha.

Circuito da riprodurre:

- 4 stadi passa-tutto con OTA **CA3094** (EH1048), non con FET.
- Condensatori di stadio **6,8 nF**, resistenze 27 kΩ / 30 kΩ.
- LFO a due transistor 2N5087, potenziometro **RATE 1 MΩ logaritmico**.
  Campo utile circa 0,05–8 Hz.
- **COLOR**: chiude il loop di retroazione e rende il LFO più lento e profondo.
  È un timbro, non un semplice "più effetto".
- Piccole asimmetrie volute: primo stadio non perfettamente passa-tutto
  (510 kΩ contro 30 kΩ) e somma finale sbilanciata (R8 / R13). Sono parte del
  suono: vanno riprodotte, non corrette.
- L'OTA è non lineare: va modellato con la sua transconduttanza, non con un
  filtro lineare. In alternativa un'onda triangolare + saturazione morbida.

Comandi nel plugin: Rate, Color (on/off), Mix. Un selettore sceglie
`Polychrome phaser` oppure `Small Stone`. Mai i due in serie.

### 2.2 Animator + equalizzatore (Siel Orchestra 2, 1983)

L'Orchestra 2 ha due blocchi fissi:

- **Animator**: flanger analogico a linea di ritardo. Passa su tutte le sezioni
  tranne gli ottoni. Regolazione tipica: velocità, profondità, mix.
- **Equalizzatore grafico a 5 bande**: 250, 500, 1.000, 2.000, 4.000 Hz.
  Passa tutto il segnale. Ogni banda circa ±12 dB.

Nel plugin:

- Animator: linea di ritardo modulata, 0,5–20 ms, LFO 0,05–3 Hz, retroazione
  regolabile. Ingresso opzionale al chorus Polychrome per non perdere il
  carattere BBD.
- EQ a 5 bande con le stesse frequenze. Bypass separati per Animator ed EQ.

### 2.3 Cosa resta fuori (deciso il 12 dicembre 2026)

Il plugin non ha più quattro macchine. Resta **solo il Polychrome**, più i due
effetti da schema: **Small Stone** e **Animator + EQ a 5 bande**.

Fuori dal progetto:

- Elka Twin 61;
- Farfisa Syntorchestra;
- Siel Mono.

Motivo: meno codice, meno CPU, e una GUI piccola con pochi comandi. Gli
schemi restano in `polychrome/manual/` se un giorno servono.

### 2.4 Orchestra 2: schemi utili per Animator ed EQ

File: `polychrome/manual/siel/siel_orchestra2.pdf` (17 pagine), pagine rese
in PNG.

- "Filters and delay lines board" 440 99 0217: blocco **ANIMATOR** separato,
  con la sua linea di ritardo TDA1022; VCF a più stadi con LM13600/CA3080
  (trasconduttanza, come il Small Stone); somma finale con squelch e mixer.
- L'EQ a 5 bande è sul pannello, non sulla scheda: 250, 500, 1.000, 2.000,
  4.000 Hz, circa ±12 dB per banda.

## 3. Struttura del plugin

```
Ingresso MIDI
  └─ Polychrome
       ├─ Percussive
       ├─ Ensemble
       ├─ Strings
       └─ Vocal chorus
              └─ mixer ─┬─ uscita asciutta ────────────────────────┐
                        ├─ chorus      × dosaggio chorus        │
                        ├─ phaser      × dosaggio phaser        ├─ somma
                        ├─ animator    × dosaggio animator      │
                        └─ EQ 5 bande  × dosaggio EQ ───────────┘
```

Regola fissa: tutti gli effetti partono spenti. Il Polychrome da solo suona
come l'originale. Ogni effetto ha il suo interruttore e il suo dosaggio.

Gli effetti sono in parallelo, non in serie: ognuno riceve una copia del
segnale della macchina e torna nel mix con il suo dosaggio. Il segnale asciutto
resta sempre presente. Così il chorus non passa nel phaser, e si può usare un
effetto solo o tutti insieme senza cambiare il suono degli altri.

## 4. Ordine di lavoro

1. Motore Polychrome: divisori, TDA1008, inviluppi. (fatto)
2. Filtri, ADSR e VCA delle quattro sezioni. (Percussive fatto, le altre tre
   passano il tono senza filtro)
3. BBD TDA1022 + LFO 0,6 / 5 Hz per il coro.
4. Phaser Polychrome e Small Stone, con selettore.
5. Animator + EQ 5 bande.
6. GUI su macOS.
7. Preset.

## 5. Cosa manca per finire

- Registrazioni o link per il confronto finale.
- Prova della GUI in Bitwig sul Mac (qui non si può aprire).

Nome del plugin: `Italosynth` (bundle, fabbrica VST3 e pannello).

## 5b. Effetti, preset, GUI (quinto blocco)

- `Source/dsp/ChorusBbd.h`: tre linee TDA1022 (0,9 / 2,2 / 3,6 ms) con LFO
  5 Hz, 0,6 Hz e 0,42 Hz, passa-basso prima e dopo ogni linea.
- `Source/dsp/Phaser.h`: sei stadi passa-tutto per il phaser Polychrome,
  quattro per lo Small Stone, con COLOR (retroazione) e scansione più lenta.
  Un solo phaser per volta, scelto dal parametro Mode.
- `Source/dsp/Animator.h`: linea di ritardo modulata 4 ± 6 ms, LFO 0,05–3 Hz,
  retroazione, mix.
- `Source/dsp/Equalizer5.h`: 250, 500, 1k, 2k, 4k Hz, ±12 dB.
- Effetti in parallelo: ognuno prende una copia del segnale asciutto e torna
  nel mix con il suo dosaggio (parametro Amount). Il phaser Polychrome e lo
  Small Stone restano due modi dello stesso effetto, mai insieme. Tutti gli
  effetti partono spenti.
- Sezioni sovrapponibili: ognuna prende una copia del tono, la filtra e la
  somma. Percussive, Ensemble, Strings e Vocal chorus hanno un interruttore e
  un volume ognuna (Percussive Level è nuovo, default 0,7). Quattro sezioni
  aperte danno un picco di 0,654; la sola Percussive 0,318. Con Percussive
  Level a 0 la sezione è muta anche con l'interruttore acceso.
- `Source/Presets.h`: 7 preset di fabbrica sul parametro Preset. Sono solo
  valori di parametri, quindi il host li salva e li richiama come suoi.
- `Source/Editor.cpp` (opzionale, `-DPOLY_BUILD_GUI=ON`): la macchina
disegnata, non una griglia di comandi. Nome in alto: ITALOSYNTH. Legno ai
lati, pannello scuro, tab colorati, manopole e slider, tastiera virtuale di
5 ottave (61 tasti, C2–C7) e barra dei preset in basso. Il disegno è
vettoriale: la finestra si allarga trascinando un vertice e il pannello si
scala, senza immagini pesanti.
- Ogni parametro ha il suo comando sul pannello, in quattro gruppi:
  PERCUSSIVE (5 tab voce, emphasis, tab di sezione, brilliance, attack,
  decay, sustain, release, tremolo rate e depth, slider del livello);
  ENSEMBLE · STRINGS · VOCAL (3 tab di sezione, 3 slider di livello, strings
  attack); MASTER · GATE (accordatura, double octave, drift, vibrato rate e
  depth, volume, gate attack e release, bypass); EFFECTS (tab on/off per
  chorus, phaser, small stone, animator ed EQ, più rate, depth, color,
  feedback e amount di ognuno, le 5 bande dell'EQ e il suo amount).
- La tastiera virtuale suona: i tasti mandano le note al motore con una coda
senza lock, e l'audio le legge all'inizio del blocco.
- Anteprima del disegno: `polychrome/docs/gui_preview.png` (disegnata con
`polychrome/tools/gui_preview.py`, stesse coordinate di `Editor.cpp`).

Misure del test, con una nota C4 tenuta:

| stato | RMS |
|---|---|
| asciutto | 0,428 |
| chorus (dosaggio 0,45) | 0,419 |
| phaser (dosaggio 0,5) | 0,481 |
| animator (dosaggio 0,35) | 0,469 |
| EQ +6 dB a 4 kHz (dosaggio 1) | 0,801 |
| chorus + EQ | 0,778 |
| chorus con dosaggio 0 | 0,428 (uguale all'asciutto) |
| Percussive Level a 0 | 0,000 (sezione muta) |

Preset 2 (Strings + chorus) applicato dal parametro: Percussive 0, Strings 1,
chorus 1. Validatore VST3: 47 test passati, 0 falliti.

La GUI è compilata solo come controllo di sintassi contro gli header VSTGUI
(0 errori). Non è linkata né aperta qui: questa macchina non ha le librerie
grafiche. Va compilata e provata sul Mac, con `-DPOLY_BUILD_GUI=ON`.

Istruzioni passo per passo per Mac e GitHub: `polychrome/docs/come_compilare_sul_mac.md`.

## 6. Piattaforma: macOS Apple Silicon

Il target è un Mac M1 con Sequoia 15.3. Il plugin si compila in locale, con
Xcode e CMake. Non serve niente per Linux: il codice resta portabile, ma le
prove si fanno sul Mac.

Passi sul Mac:

1. Installare Xcode Command Line Tools: `xcode-select --install`.
2. Installare CMake (Homebrew: `brew install cmake`).
3. Scaricare il VST3 SDK: `git clone --recursive https://github.com/steinbergmedia/vst3sdk.git`.
4. Compilare:
   `cmake -S polychrome/plugin -B build -DSMTG_SDK_PATH=<vst3sdk> -DCMAKE_BUILD_TYPE=Release`
   poi `cmake --build build --config Release`.
5. Il bundle esce in `build/VST3/Release/Italosynth.vst3`.
   Copiarlo in `~/Library/Audio/Plug-Ins/VST3/`.
6. In Bitwig: fare "Rescan" dei plugin e cercare "Italosynth".

Nota: il bundle macOS è universale se si compila con
`-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. Per il solo M1 basta `arm64`.

La GUI si può fare con VSTGUI, che è dentro l'SDK: nessuna libreria in più.
Linux non ha gli header X11 in questa macchina, quindi la GUI si prova solo
sul Mac.

Alternativa senza Mac a portata di mano: il file `.github/workflows/build-macos.yml`
compila il bundle su un runner macOS di GitHub e lo mette tra gli artifact.
Basta caricare il progetto su GitHub e lanciare il workflow "build-macos".

Attenzione: il VST3 che si compila in questa macchina di lavoro è per Linux.
Non si apre su macOS.

---

## 7. Stato del codice (primo blocco)

Cartella: `polychrome/plugin`.

### 7.1 Cosa è fatto

- `Source/dsp/MasterOscillator.h`: oscillatore master (4046 + oscillatore
  discreto della DWG 3). Controlli: accordatura (trimmer R43), pitch bend,
  vibrato (modulatore a pedale, CA3080), deriva termica lenta. Frequenza di
  riferimento: 1 MHz.
- `Source/dsp/DividerChain.h`: generatore dei toni e catena dei divisori.
  12 divisori fissi dal clock danno la top octave F1..F12 (C7..B7). Ogni tasto
  prende il suo tono e lo divide per 2 una volta per ottava, come i 4013.
  L'onda è quadra con correzione polyBLEP contro l'aliasing.
  Double octave come opzione, come sulla macchina.
- `Source/dsp/Mixer.h`: stadio di mixer che somma le voci. Il livello totale
  resta quasi costante: `guadagno = 0,7 / N^0,9`, dove N è il numero di tasti
  premuti. Il guadagno si muove in 30 ms, quindi un accordo non fa click.
  Una ginocchiatura morbida a 0,9 ferma il raro caso di dieci onde quadre tutte
  in fase. Sotto 0,9 il segnale non è toccato: una nota resta identica.
- `Source/dsp/Filters.h`: un polo e due poli, per le reti RC delle tavole.
- `Source/dsp/PercussiveSection.h`: filtri di voce, A.D.S.R., V.C.A. e
  tremolo della sezione Percussive (vedi 7.1d).
- `Source/dsp/KeyGate.h`: gate e inviluppo del TDA1008, uno per tasto.
  Il tono gira sempre; il tasto apre solo un interruttore. Il condensatore di
  comando dà un attacco di circa 1,5 ms e un rilascio di circa 30 ms (tempo
  costante). Attacco così corto = attacco duro del coro, senza click.
  Quattro sezioni (Percussive, Ensemble, Strings, Vocal chorus) hanno un
  interruttore ognuna e possono spegnere il tono. Con tutte aperte il livello
  è 1,0; ogni sezione chiusa toglie un quarto.
- `Source/Processor.*`: plugin VST3 (SDK Steinberg), strumento. La GUI sta
  in `Editor.cpp`, qui c'è il motore e la lista dei parametri.
  Parametri: Tune, Double Octave, Drift, Vibrato Rate, Vibrato Depth, Volume,
  Gate Attack, Gate Release, i quattro interruttori di sezione e i loro
  quattro volumi (Percussive, Ensemble, Strings, Vocal), Bypass.
  Ogni parametro è descritto una volta e ha un solo controllo nella GUI.
  Volume va da −60 a +6 dB, default 0 dB. Attacco 0,5–20 ms (default 1,5),
  rilascio 5–300 ms (default 30). Legge note on/off e pitch bend.
- `Source/Entry.cpp`: fabbrica VST3. Nome: `Italosynth`.
- `tests/divider_chain_test.cpp`: misura ogni tasto e scrive due WAV.
- `tests/smoke_host.cpp`: carica il plugin, suona una nota e un accordo,
  scrive un WAV.
  Controlla anche che ogni parametro registrato abbia un comando nel pannello.
- `Source/GuiControls.h`: le tabelle dei comandi del pannello (manopole,
  slider, tab, barra dei preset). `Editor.cpp` disegna da qui e il test legge
  le stesse tabelle: se un parametro nuovo non ha un comando, il test finisce
  con `check: FAIL`.

### 7.1e Ensemble, Strings e Vocal chorus (quarto blocco, prima stesura)

- `Envelope.h`: l'A.D.S.R. comune alle sezioni. Il tempo dichiarato è il tempo
  per finire lo stadio: la curva è esponenziale e al 90 % si arriva a circa
  metà del tempo.
- `SectionUnit.h`: filtro (passa-alto, passa-basso, picco, brilliance) più
  A.D.S.R. e V.C.A. transconduttivo, la forma delle schede PA-1106 DWG 5 e
  PA-1108 DWG 6.

Voci di questa prima stesura:

| sezione | passa-alto | passa-basso | picco | attacco | sustain |
|---|---|---|---|---|---|
| Ensemble | 120 Hz | 5,2 kHz | 1,8 kHz +3 dB | 25 ms | 0,75 |
| Strings | 100 Hz | 3,2 kHz | 900 Hz +2 dB | 350 ms | 0,85 |
| Vocal chorus | 180 Hz | 4,5 kHz | 700 Hz +4 dB | 60 ms | 0,70 |

Frequenze dichiarate come prima passata: sono la forma dello schema, non i
valori letti componente per componente. Si tarano con l'ascolto.

Correzione fatta in questo blocco: prima il V.C.A. moltiplicava l'inviluppo
dentro il tanh, e così comprimeva anche l'attacco; ora il tanh è solo lo stadio
d'ingresso e l'inviluppo moltiplica il segnale, come il guadagno dell'OTA che
segue la corrente di controllo. Dopo la correzione il sustain misurato è 0,40
come impostato (prima era 0,48).

Misure del test:

- C4: picco 0,212, nessun campione a fondo scala;
- A.D.S.R. 50/300/0,4/400 ms: attacco 48 ms, decadimento 224 ms, rilascio
  200 ms al 10 %, sustain 0,40;
- attacco Strings: 80 ms al 90 % con 350 ms impostati (la curva è esponenziale);
- timbro: l'harpsichord ha 19,4 dB in più del piano sulla nona armonica;
- sezioni: Percussive sola 0,318, con le altre tre 0,654, solo le altre 0,579,
  tutte spente 0,000;
- Validatore VST3: 47 test passati, 0 falliti.

### 7.1d Sezione Percussive (terzo blocco)

Cartella: `Source/dsp/`.

- `Filters.h`: i due blocchi che servono alla tavola: un polo (una RC attorno
  a un operazionale) e due poli in forma RBJ (la rete a due condensatori
  attorno a un TL084 o UA741).
- `PercussiveSection.h`: i quattro filtri di voce, il V.C.A. LM13700,
  l'A.D.S.R. e il tremolo CA3080, dalla tavola PA-1106 DWG 7 (pagina 8).
  Valori presi dal disegno: piano 220k/5600p e 160k/1500p (due passa-basso in
  parallelo, 129 e 663 Hz); harpsichord 2 x 2200p con 2 x 39k (passa-alto
  1857 Hz); clarinet/guitar 2 x 10n con 2 x 8.2k (passa-alto 1,94 kHz);
  clavichord 22n con 15k e 2 x 10n con 220k (passa-alto 482 e 145 Hz).
- Il V.C.A. è un OTA: la sua curva è un tanh, quindi un accordo forte comprime
  un poco, come il chip vero.
- Il tremolo è un secondo V.C.A. (CA3080) con LFO da 0,5 a 12 Hz.
- Parti del disegno illeggibili: la stampa è piccola. Due valori sono
  dichiarati come ipotesi nel codice, con il perché: il condensatore del
  clarinet/guitar (1000p darebbe 19 kHz, che non filtra niente) e il picco del
  honky tonk.

Misure del test (`poly_smoke`, 48 kHz, sustain 0,4):

- una nota C4: 262,5 Hz, picco 0,270, nessun campione a fondo scala;
- A.D.S.R. con tempi impostati 50 / 300 / 0,4 / 400 ms: attacco 48 ms,
  decadimento 218 ms, rilascio 204 ms (al 10 %). Il sustain misurato è 0,48
  del picco: la compressione dell'OTA spiega la differenza dal valore 0,4.
- timbro, livello assoluto delle armoniche dispari a C4 in dB:

  | voce | 3f | 5f | 9f |
  |---|---|---|---|
  | piano | −26,4 | −35,2 | −49,0 |
  | honky tonk | −22,8 | −31,5 | −47,9 |
  | harpsichord | −45,8 | −34,5 | −31,9 |
  | clar. guitar | −47,9 | −37,5 | −34,4 |
  | clavichord | −17,0 | −22,4 | −31,5 |

  Il piano perde il registro acuto, l'harpsichord fa il contrario: la parte
  alta sale di 17 dB rispetto al piano. È il comportamento dei due filtri
  disegnati sulla tavola.
- sezioni: Percussive sola picco 0,387; Percussive più le altre tre 0,702;
  solo le altre tre 0,315; tutte spente 0,000.
- Validatore VST3: 47 test passati, 0 falliti.

Il test non scrive più file audio: le misure sono numeriche. L'ascolto si fa
nel host, con il plugin compilato.

### 7.1b Gate e inviluppo (secondo blocco)

Misure del test di carico, 48 kHz:

- attacco: 1,15 ms per arrivare al 90 % del livello (parametro 1,5 ms).
  È un fronte quasi verticale: il coro parte subito.
- rilascio: 22,98 ms per scendere al 10 % (parametro 30 ms). Il parametro è il
  tempo costante, non la durata intera; il decadimento è esponenziale.
- una nota C3: picco 0,700, RMS 0,698, campioni a fondo scala 0.
- dieci note: picco 0,881, campioni a fondo scala 0.
- sezioni, otto note tenute, livello di picco:

  | sezioni aperte | picco |
  |---|---|
  | 4 | 0,862 |
  | 3 | 0,646 |
  | 2 | 0,431 |
  | 1 | 0,214 |
  | 0 | 0,000 |

  Ogni sezione chiusa toglie esattamente un quarto del tono. La sezione 0 è
  silenziosa.

- Validatore VST3: 47 test passati, 0 falliti (rifatto con i nuovi parametri).

File di ascolto `polychrome/listen/poly_gate_envelope.wav` (11,1 s):

1. C3 tenuto 1,5 s: timbro di base e attacco;
2. C6 tenuto 1 s: si sente l'attacco duro e il rilascio;
3. accordo di dieci note, poi rilascio;
4. otto note tenute, con le sezioni chiuse una per volta (Percussive,
   Ensemble, Strings, Vocal chorus), fino al silenzio;
5. tutte le sezioni riaperte e un accordo finale.

### 7.2 Misure fatte

- Tutti i 61 tasti misurati con conteggio dei passaggi per zero: la frequenza
  misurata coincide con quella del modello entro 1 Hz.
- Scarto massimo dal temperamento equabile: 1,40 cent. È la piccola
  irregolarità dei divisori interi, come sulla macchina.
- Rapporto d'ottava: 2,000000000000 esatto.
- Validatore VST3 (SDK): 47 test passati, 0 falliti.
- Livello dopo il mixer, volume a 0 dB, double octave spento:
  - una nota C3: picco 0,700, RMS 0,697, campioni a fondo scala 0;
  - dieci note insieme (48…64): picco 0,881, RMS 0,276, campioni a fondo
    scala 0. Il caso peggiore teorico è 1,26 × 0,7 = 0,88, quindi resta
    sotto il limite anche con le onde tutte in fase.
- Frequenza di C3 nel test di carico: 130,0 Hz contro 130,81 del modello
  (0,8 Hz, cioè 10 cent sotto; è l'arrotondamento dei divisori interi).

File da ascoltare in `polychrome/listen/`:
`scale_dividers.wav`, `chord_double_octave.wav`, `smoke_note_and_chord.wav`.

### 7.3 Come compilare

Serve CMake 3.25 o più e il VST3 SDK di Steinberg:

```
git clone --recursive https://github.com/steinbergmedia/vst3sdk.git
cmake -S polychrome/plugin -B polychrome/plugin/build -DSMTG_SDK_PATH=<vst3sdk>
cmake --build polychrome/plugin/build --config Release
```

Risultato: `build/VST3/Release/Italosynth.vst3`. Su Linux va copiato in
`~/.vst3/`. La GUI non c'è: i comandi si vedono nei parametri del plugin in
Bitwig.

Nota: su Linux il SDK non richiede X11 finché non c'è una GUI. Su Windows e
macOS si compila con lo stesso comando.

### 7.4 Prossimo passo

Coro BBD: tre linee TDA1022 (veloce, lenta, media), i due LFO da 0,6 e 5 Hz,
i filtri passa-basso prima e dopo. Questa è la parte che dà il carattere al
Polychrome, quindi viene prima degli effetti.

Poi, nell'ordine: phaser Polychrome e Small Stone con il selettore, Animator,
EQ a 5 bande, GUI su macOS. Il workflow GitHub `build-macos` è già pronto per
produrre il bundle da provare.
