# Dal codice al plugin in Bitwig sul Mac

Due strade. La prima compila sul tuo Mac. La seconda usa GitHub, che compila
per te su un Mac vero e ti dà uno zip da scaricare.

Il plugin che si compila in questa macchina di lavoro è per Linux: non si apre
su macOS.

---

## A. Compilare sul tuo Mac

Serve: Xcode Command Line Tools, CMake, e la cartella del progetto.

1. Apri Terminale.
2. Installa gli strumenti di compilazione:
   `xcode-select --install`
3. Installa CMake:
   `brew install cmake`
   Se non hai Homebrew: `brew` si installa da `https://brew.sh`.
4. Prendi il codice. Se non usi Git, chiedimi uno zip della cartella
   `polychrome` e mettilo in `~/Developer`.
5. Prendi l'SDK di Steinberg (una volta sola, pesa circa 500 MB):
   `git clone --depth 1 --recursive https://github.com/steinbergmedia/vst3sdk.git ~/Developer/vst3sdk`
6. Compila, con la GUI accesa:
   `cmake -S ~/Developer/polychrome/plugin -B ~/Developer/build -DSMTG_SDK_PATH=$HOME/Developer/vst3sdk -DCMAKE_BUILD_TYPE=Release -DPOLY_BUILD_GUI=ON -DCMAKE_OSX_ARCHITECTURES=arm64`
   `cmake --build ~/Developer/build --config Release -j 8`
7. Il bundle esce in `~/Developer/build/VST3/Release/Italosynth.vst3`.
8. Copialo nella cartella dei plugin:
   `mkdir -p ~/Library/Audio/Plug-Ins/VST3`
   `cp -R ~/Developer/build/VST3/Release/Italosynth.vst3 ~/Library/Audio/Plug-Ins/VST3/`
9. Apri Bitwig. Menu Settings, sezione Plug-ins, premi "Rescan".
10. Nella lista cerca "Italosynth". Trascinalo su una traccia strumento.
    Se macOS blocca il plugin: Impostazioni di Sistema, Privacy e sicurezza,
    "Apri comunque".

Senza GUI: togli `-DPOLY_BUILD_GUI=ON`. Il plugin funziona lo stesso e i
comandi si vedono nel pannello dei parametri di Bitwig.

---

## B. Compilare con GitHub (nessun Mac da usare)

1. Crea un account su `https://github.com`.
2. Crea un repository nuovo, privato se vuoi, chiamato per esempio
   `italosynth`. Non aggiungere README né licenza.
3. Carica i file: nella pagina del repository premi "uploading an existing
   file" e trascina la cartella `polychrome` e la cartella `.github`.
   In alternativa, da Terminale sul Mac:
   `cd ~/Developer`
   `git init`
   `git add polychrome .github`
   `git commit -m "primo caricamento"`
   `git branch -M main`
   `git remote add origin https://github.com/TUONOME/italosynth.git`
   `git push -u origin main`
4. Vai nella scheda "Actions". Il workflow `build-macos` parte da solo a ogni
   caricamento. Se non parte, aprilo e premi "Run workflow".
5. Aspetta 5-10 minuti. Quando la riga diventa verde, aprila e scarica
   l'artifact `Italosynth-vst3-macos`: è uno zip con il bundle.
6. Scompatta lo zip e copia `Italosynth.vst3` in
   `~/Library/Audio/Plug-Ins/VST3/`.
7. In Bitwig fai "Rescan" e carica il plugin.

Nota: GitHub compila su un runner macOS arm64. Il file che ottieni è per il
tuo M1.

---

## C. Se qualcosa non compila

Copia l'ultimo pezzo del messaggio di errore e mandamelo. Di solito è una riga
da correggere. La GUI è passata dal solo controllo di sintassi contro gli
header VSTGUI (0 errori), ma non è mai stata linkata né aperta qui: questa
macchina non ha le librerie grafiche. Se il primo errore arriva da
`Editor.cpp`, mandamelo e lo sistemo.

---

## C2. La GUI

La finestra mostra la macchina con il nome ITALOSYNTH: legno ai lati, pannello
scuro, tab colorati, manopole e slider. In basso c'è la tastiera virtuale di
5 ottave (61 tasti, C2–C7): clicca un tasto per suonare.

- Trascina un vertice della finestra per ingrandire o rimpicciolire. Il
  pannello si scala e resta nitido, perché è disegnato con forme, non con
  immagini.
- Le manopole si girano trascinando in su e in giù.
- Gli slider di livello si spostano cliccando o trascinando. Ogni sezione ha
  il suo: percussive, ensemble, strings, vocal. I livelli si sommano, quindi
  le sezioni si sovrappongono.
- I tab colorati accendono le sezioni e gli effetti. I cinque tab della voce
  Percussive sono uno per volta, come il selettore della macchina.
- Ogni parametro ha il suo comando: nessun controllo manca dal pannello.
- Le frecce `<` e `>` in basso cambiano preset di fabbrica.
- Anteprima del disegno: `polychrome/docs/gui_preview.png`.

---

## D. Preset

Il plugin ha 7 preset di fabbrica nel parametro "Preset" e nella barra in basso
della GUI (frecce `<` e `>`):

1. Italosynth dry — macchina nuda, effetti spenti;
2. Strings;
3. Strings + chorus;
4. Vocal chorus;
5. Percussive piano;
6. Small Stone strings;
7. Ensemble animato.

Per salvare un tuo suono: in Bitwig premi il dischetto nella barra del plugin
(salva un preset .vstpreset con tutti i parametri), oppure salva il progetto.
Il plugin non ha memoria sua: i valori stanno nel host, quindi i tuoi preset
si aprono in ogni host VST3.
