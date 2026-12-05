# MBStudio91 NOVANTUNO

Synth polifonico ibrido in stile MBStudio91 per Mac, Windows e Linux (VST3, AU su Mac, app autonoma).

NOVANTUNO mette insieme quattro strumenti della linea MBStudio91. Gli oscillatori analogici e il filtro ladder vengono da MuMU, l'FM a operatori da OTTO e ICX7, il chorus a due velocità da Giovane6. Il motore è scritto da zero per farli suonare come un solo strumento, pensato per pad caldi e pieni di spettro, medi rotondi, bassi profondi e un'uscita pulita.

![Pannello di NOVANTUNO](docs/pannello.png)

## Scaricare

Le versioni compilate le prepara GitHub a ogni aggiornamento, nella pagina [Releases](../../releases/latest).

| File | Cosa contiene | Dove va |
|---|---|---|
| NOVANTUNO-VST3-mac.zip | plugin VST3 (Apple Silicon e Intel) | ~/Library/Audio/Plug-Ins/VST3/ |
| NOVANTUNO-AU-mac.zip | plugin Audio Unit | ~/Library/Audio/Plug-Ins/Components/ |
| NOVANTUNO-App-mac.zip | app autonoma | Applicazioni |
| NOVANTUNO-VST3-win.zip | plugin VST3 64 bit | C:\Program Files\Common Files\VST3\ |
| NOVANTUNO-App-win.zip | app autonoma | dove vuoi |
| NOVANTUNO-VST3-linux.zip / NOVANTUNO-App-linux.zip | Linux 64 bit | ~/.vst3/ |

Su Mac il plugin non è firmato da Apple. Dopo averlo copiato, nel Terminale:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"MBStudio91 NOVANTUNO.vst3" ~/Library/Audio/Plug-Ins/Components/"MBStudio91 NOVANTUNO.component" /Applications/"MBStudio91 NOVANTUNO.app"
```

## Come è fatta una voce

```
 strato 1..4 (SPETTRO)                         al centro, mono
 VCO 1 + VCO 2 + FM a 4 operatori  ──┐        SUB + RUMORE
                                     ├── CALORE ── PASSA-ALTO ── LADDER 24 dB (stereo) ── VCA
                                     ┘
 dopo le voci:  CHORUS (bassi esclusi) ── SPAZIO (sotto i 180 Hz niente riverbero) ── BASSI MONO ── VOLUME ── LIMITATORE -1 dBFS
```

- **VCO 1 e VCO 2**: forma d'onda continua dal triangolo alla sega, alla quadra, all'impulso stretto. Il VCO 2 ha ottava, semitoni e fine.
- **FM**: quattro operatori sinusoidali, otto algoritmi (PILA, DOPPIO, RAMO, ALBERO, DUE COPPIE, UNO SU TRE, TRE + MOD, ADDITIVO), feedback sull'operatore 4, ottava. Lo schema dell'algoritmo è disegnato sul pannello: in bianco le portanti. L'FM non va dritto in uscita come su OTTO, passa dal mixer e quindi dal filtro analogico. È qui che nasce il carattere dello strumento.
- **OPERATORI**: rapporto (da 0,5 a 16) e livello di ognuno. Per un modulatore il livello è la profondità di modulazione, per una portante è il volume.
- **MIXER**: VCO 1, VCO 2, FM, SUB e RUMORE. Il sub è un seno arrotondato un'ottava sotto il VCO 1 e resta sempre al centro, anche con l'unisono aperto.
- **FILTRO**: passa-alto a 12 dB, poi il ladder a 4 poli con taglio, risonanza (fischia da sola in cima), quantità d'inviluppo (anche negativa), tastiera e dinamica.
- **91**: CALORE è una saturazione morbida e un po' asimmetrica, che aggiunge armoniche pari prima del filtro. DERIVA fa muovere piano intonazione e filtro di ogni voce, come in uno strumento analogico vero.
- **SPETTRO**: da 1 a 4 strati per voce, ognuno con i suoi VCO e il suo FM, scordati tra loro (DETUNE fino a 28 cent) e aperti nello stereo (APERTURA).
- **INVILUPPI**: tre ADSR per ampiezza, filtro e indice FM. Ampiezza e FM hanno la loro dinamica. L'attacco ha la curva di un condensatore che si carica, come negli inviluppi analogici.
- **LFO**: sei forme (TRI, SINE, SAW, SQUARE, S&H, DERIVA che è un casuale liscio), velocità da 0,02 a 20 Hz, ritardo d'ingresso, quattro destinazioni (intonazione, taglio, indice FM, forma d'onda). La rotella di modulazione aggiunge vibrato.
- **VOCE**: POLY a 10 voci oppure MONO con legato e ultima nota. GLIDE funziona in tutti e due i modi. BEND da 0 a 12 semitoni.
- **EFFETTI**: CHORUS I, II e I+II a 0,4 e 0,6 Hz con banda limitata a 9 kHz. SPAZIO è un riverbero a 8 linee con coda da 0,8 a 8 secondi.
- **USCITA**: BASSI MONO porta in mono tutto quello che sta sotto 60, 100, 150 o 200 Hz (24 dB/ottava sul lato stereo). Poi il VOLUME e un limitatore con anticipo di 1,5 ms che tiene il picco a -1 dBFS.
- **PANIC** spegne subito tutto: voci, pedale, pitch bend, chorus e riverbero. Fa lo stesso anche il CC 120.
- **LEARN** e **CONTROLLER**: MIDI Learn su ogni controllo (clic destro sul controllo, oppure LEARN e poi clic), con i profili pronti dei controller come negli altri plugin MBStudio91.
- Doppio clic su una manopola: torna al valore iniziale. La finestra si ridimensiona dall'angolo in basso a destra.

## La pulizia

- Le voci girano a frequenza doppia sotto i 60 kHz (88,2 o 96 kHz interni) e tornano alla frequenza della DAW con un filtro FIR da 95 coefficienti (finestra di Kaiser). Saturazione, FM e filtro non generano così aliasing udibile.
- La saturazione di CALORE usa l'anti-aliasing per antiderivata (ADAA). Rispetto a una saturazione normale toglie 11-13 dB di aliasing.
- I bassi restano asciutti e centrati. Il chorus non li tocca (sotto i 160 Hz), il riverbero nemmeno (sotto i 180 Hz) e BASSI MONO toglie il lato stereo in basso.
- Quando servono più di 10 voci, quella rubata si spegne in 3 ms prima che parta la nuova nota, quindi niente clic.
- La continua viene tolta in uscita (filtro a 4 Hz).

## Suoni di fabbrica

16 suoni originali, tutti livellati a -18 dBFS RMS (i percussivi a -8 dBFS di picco):

VELLUTO 91, NEBBIA SULLE LANGHE, ALPI DI VETRO, BASSO PROFONDO, DUB DEL PO, FUSION 86, LOUNGE PIEDMONT, ARCHI DI CUNEO, CORO DI NEBBIA, MARE DI SAVONA, ORGANO 91, PIOMBO CALDO, STELLE DI ORIONE, LEAD MORBIDO, PLUCK DI VETRO, INIZIALE.

Si cambiano dal menu in alto, con le frecce o con il Program Change MIDI. La DAW salva il suono insieme al progetto.

## Prove

`tools/test.cpp` gira su GitHub a ogni aggiornamento. Se una prova non passa, la versione non viene pubblicata. Valori misurati su questa versione (Linux, 48 kHz):

| Prova | Risultato |
|---|---|
| valori non validi su tutti i preset a 44,1, 48 e 96 kHz | nessuno |
| picco massimo dei preset (accordo di 4 note, senza limitatore) | -4,2 dBFS |
| scarto dei preset da -18 dBFS RMS | entro 0,4 dB |
| aliasing di una sega sola in C5, CALORE 40%, filtro aperto | -59 dB |
| aliasing di una sega sola in C7, CALORE 40%, filtro aperto | -52,5 dB |
| furto di voce con 16 note su 10 voci a 4 strati, salto massimo tra due campioni | 0,01 |
| BASSI MONO a 150 Hz: lato stereo sotto i 60 Hz rispetto al centro | -28 dB |
| tempo di calcolo, 10 voci a 4 strati a 48 kHz (un core di un server Linux) | 22% |

`tools/render.cpp` suona tutti i preset e scrive i WAV (`novantuno_render -w`) per ascoltarli senza DAW.

## Compilare in locale

Serve CMake 3.22 o successivo. JUCE 9.0.5 viene scaricato da solo.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target NOVANTUNO_VST3 NOVANTUNO_Standalone
```

Solo il motore e le prove, senza JUCE: `cmake -S . -B build -DNOVANTUNO_ONLY_ENGINE=ON`.

## Licenza

GPL v3 (vedi LICENSE). JUCE è usato sotto la sua licenza GPL. I font Bebas Neue e Antonio sono SIL Open Font License 1.1 (file in `MBStudioUI/fonts`).
