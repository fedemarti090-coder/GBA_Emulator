# GBA Emulator (C++20)

Emulatore Game Boy Advance scritto in **C++20** con focus su chiarezza architetturale, zero dipendenze esterne e sincronizzazione video/input su Windows.

<p align="center">
  <img src="./doc/img/img-1.png" alt="Pong" width="820" />
</p>

Attualmente l'emulatore esegue correttamente **`Pong-Homebrew-GBA.gba`**, gestendo transizioni da menu a partita, rendering diretto in **Mode 3** ($240 \times 160$, `BGR555` $\rightarrow$ `RGB8`), esportazione frame in **PPM (P6)**, timing di base tramite `VCOUNT` / `DISPSTAT` / `SWI 5` e finestra nativa **Win32** a pixel netti.

---

## Caratteristiche principali

* **CPU ARM7TDMI (ARM & Thumb):** decodifica ed esecuzione istruzioni ARM e Thumb (inclusi formati `add/sub` con corretta gestione del bit `I`, trasferimenti con offset da registro, `LDR`/`STR` relativi a `SP` e halfword, `ADD` relativi a `PC`/`SP`, modifica `SP`, operazioni ALU e `CMN`), con gestione di `SWI 5` (`VBlankIntrWait`).
* **Bus & Registri I/O:** gestione della memoria e dei registri I/O essenziali (`DISPCNT`, `DISPSTAT`, `VCOUNT`, `KEYINPUT`, `IF`), con `KEYINPUT` attivo-basso (`0x03FF` a riposo), `KEYINPUT`/`VCOUNT` read-only, preservazione dei bit di stato di `DISPSTAT` e semantica *write-1-to-clear* su `IF`. Letture ROM oltre la dimensione dell'immagine restituiscono `0` senza mirror o dati sintetici.
* **Rendering Mode 3 ($240 \times 160$):** lettura condivisa del framebuffer BGR555 con conversione a RGB8 (`0..255`), supporto per esportazione `.ppm` (P6) e finestra nativa.
* **Finestra Win32 (`--window`):** finestra nativa zero-dipendenze con area client $960 \times 640$ ($4\times$ nearest-neighbor), aggiornamento agganciato al VBlank (`~59,7 Hz` in modalità finestra) e chiusura con `Esc`.
* **Modalità CLI & Debug (`--steps`, `--ppm`, `--start`, `--a`):** esecuzione deterministica da terminale con avanzamento virtuale di `VCOUNT` in `SWI 5` per test rapidi e cattura di frame.

---

## Struttura del progetto

```text
.
├── data/
│   ├── instruction/
│   ├── src/
│   └── ROM.gba // il gioco
├── src/
│   ├── main.cpp
│   ├── include/
│   └── code/
│       ├── arm_instr.cpp
│       ├── bus.cpp
│       ├── cpu.cpp
│       ├── thumb_instr.cpp
│       ├── video.cpp
│       └── win32_window.cpp
├── doc/
│   ├── architecture
│   └── img/
├── visual/
│   ├── convert_ppm_to_png.py
│   └── img.png
└── build/
```

---

## Compilazione

Richiede un compilatore **C++20** su Windows (es. MinGW-w64 / `g++`) con link alle librerie Win32 `gdi32` e `user32`:

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -g -Isrc -Isrc/include `
  src/main.cpp `
  src/code/bus.cpp `
  src/code/cpu.cpp `
  src/code/arm_instr.cpp `
  src/code/thumb_instr.cpp `
  src/code/video.cpp `
  src/code/win32_window.cpp `
  -lgdi32 -luser32 -o build/gba_emu.exe
```

---

## Utilizzo

### Modalità finestra interattiva

```powershell
.\build\gba_emu.exe .\data\Pong-Homebrew-GBA.gba --window
```

Per limitare il numero di step anche in modalità finestra:

```powershell
.\build\gba_emu.exe .\data\Pong-Homebrew-GBA.gba --window --steps 2000000
```

#### Controlli in finestra

| Tasto PC | Tasto GBA |
| :--- | :--- |
| Frecce direzionali | D-Pad (`Up`, `Down`, `Left`, `Right`) |
| `Z` / `J` | `A` |
| `X` / `K` | `B` |
| `Enter` | `START` |
| `Backspace` / `Shift` | `SELECT` |
| `Esc` | Chiudi emulatore |

---

## Giochi compatibili

* **Pong-Homebrew-GBA** (`data\Pong-Homebrew-GBA.gba`) — supportato e testato.
* **Cnake++ (Snake)** (`games\xerokimo_gba-cnake\files\Cnakepp.gba`) — eseguibile, ma la ricomparsa della mela dopo averla mangiata è ancora da verificare; compatibilità parziale.

