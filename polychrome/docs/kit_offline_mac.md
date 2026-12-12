# Compilare il plugin su un Mac senza rete

Questa macchina di lavoro è Linux. Un file compilato qui non si apre su macOS:
il compilatore Apple e la firma del sistema esistono solo sul Mac. Quindi il
plugin si deve compilare sul Mac.

Il Mac non deve andare in rete. Serve solo portare i file con la chiavetta.

---

## Cosa procurarsi da un PC con internet

| cosa | da dove | peso | a cosa serve |
|---|---|---|---|
| Xcode Command Line Tools | `https://developer.apple.com/download/all/` (serve un Apple ID gratuito) | circa 700 MB, file `.dmg` | il compilatore `clang` del Mac |
| CMake per macOS | `https://cmake.org/download/` → `macOS 10.13+` → `.tar.gz` | circa 50 MB | sistema di compilazione, non serve installarlo |
| SDK VST3 | `vst3sdk-senza-git.zip` (te lo do io) | 73 MB | le librerie di Steinberg |
| Codice del plugin | `italosynth-sorgente.zip` (te lo do io) | circa 100 KB | il nostro progetto |

Prima controlla se il Mac ha già il compilatore. Apri Terminale e scrivi:

```
xcode-select -p
```

Se risponde con un percorso, per esempio
`/Library/Developer/CommandLineTools`, il compilatore c'è: non serve scaricare
Xcode né i Command Line Tools. Se risponde con un errore, installa il `.dmg`
che hai messo sulla chiavetta.

### Se risponde "unable to get active developer directory"

Questo vuol dire che il compilatore non c'è, oppure che Xcode è installato ma
mai avviato. Controlla:

```
sw_vers -productVersion
ls /Applications | grep -i xcode
```

- Se la seconda riga elenca `Xcode.app`, basta aprire Xcode una volta e
  accettare la licenza. Poi `xcode-select -p` funziona.
- Se `Xcode.app` non c'è, scarica i Command Line Tools dal PC con internet.
  Scegli la versione per il tuo macOS, fra quelle più recenti:
  - macOS 15.x → Command Line Tools for Xcode 16.x
  - macOS 14.x → Command Line Tools for Xcode 15.3 o 15.4
  - macOS 13.x → Command Line Tools for Xcode 15.2
  - macOS 12.x → Command Line Tools for Xcode 14.2
  Dopo l'installazione, `xcode-select -p` deve rispondere
  `/Library/Developer/CommandLineTools`. Verifica con `xcrun clang --version`.

---

## Passi sul Mac, senza rete

1. Copia dalla chiavetta sul disco del Mac:
   - il file `.dmg` dei Command Line Tools (se serve)
   - il file `.tar.gz` di CMake
   - `vst3sdk-senza-git.zip`
   - `italosynth-sorgente.zip`
2. Se `xcode-select -p` ha dato errore, apri il `.dmg` e installa.
3. Scompatta CMake: doppio clic sul `.tar.gz`. Esce una cartella `cmake-...`
   con dentro un `.app`. Non serve installarla.
4. Scompatta il SDK in `~/Developer`, così:
   `unzip ~/Downloads/vst3sdk-senza-git.zip -d ~/Developer/vst3sdk`
   Deve esistere `~/Developer/vst3sdk/public.sdk`.
5. Scompatta il codice in `~/Developer`. Deve esistere
   `~/Developer/polychrome/plugin/CMakeLists.txt`.
6. Avvia la compilazione. Se CMake è sul Desktop:
   ```
   cd ~/Developer/polychrome/tools
   ./build_mac_offline.sh ~/Developer/vst3sdk ~/Desktop/cmake-*/CMake.app/Contents/bin/cmake
   ```
   Lo script compila e copia il plugin in
   `~/Library/Audio/Plug-Ins/VST3/Italosynth.vst3`.
7. Apri Bitwig. Settings → Plug-ins → Rescan. Cerca "Italosynth" e trascinalo
   su una traccia strumento.
8. Se macOS blocca il plugin: Impostazioni di Sistema → Privacy e sicurezza →
   "Apri comunque".

La prima compilazione dura circa 10-20 minuti: il Mac compila anche VSTGUI.

---

## Se qualcosa non compila

Copia le ultime 20 righe del messaggio di errore e mandamele. Di solito è una
riga da correggere.

La GUI è passata solo dal controllo di sintassi contro gli header VSTGUI, con 0
errori. Non è mai stata linkata né aperta qui, perché questa macchina non ha le
librerie grafiche del Mac. Se il primo errore arriva da `Editor.cpp` o dal link
di `vstgui`, mandamelo e lo sistemo.

Senza GUI il plugin funziona lo stesso. Per provarlo, nello script sostituisci
`-DPOLY_BUILD_GUI=ON` con `-DPOLY_BUILD_GUI=OFF`. I comandi si vedono nel
pannello dei parametri di Bitwig.
