# MBStudio91 NOVANTUNO

Synth polifonico ibrido in stile MBStudio91 per Mac, Windows e Linux (VST3, AU su Mac, app autonoma).

NOVANTUNO mette insieme quattro strumenti della linea MBStudio91. Gli oscillatori analogici e il filtro ladder vengono da MuMU, l'FM a operatori da OTTO e ICX7, il chorus a due velocità da Giovane6. Il motore è scritto da zero per farli suonare come un solo strumento, pensato per pad caldi e pieni di spettro, medi rotondi, bassi profondi e un'uscita pulita.

Dalla versione 0.2 c'è l'**IMITATOR**: ascolta la registrazione di uno strumento, vero o digitale, e lo ricrea con NOVANTUNO. Dalla 0.4 c'è la **SCENA**, un drone e una sequenza generativi per tappeti e colonne sonore, e si possono salvare i propri preset.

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
- **MIXER**: VCO 1, VCO 2, FM, SPECTRUM, SUB e RUMORE. Il sub è un seno arrotondato un'ottava sotto il VCO 1 e resta sempre al centro, anche con l'unisono aperto.
- **FILTRO**: passa-alto a 12 dB, poi il ladder a 4 poli con taglio, risonanza (fischia da sola in cima), quantità d'inviluppo (anche negativa) e tastiera.
- **91**: CALORE è una saturazione morbida e un po' asimmetrica, che aggiunge armoniche pari prima del filtro. DERIVA fa muovere piano intonazione e filtro di ogni voce, come in uno strumento analogico vero.
- **SPETTRO**: da 1 a 4 strati per voce, ognuno con i suoi VCO e il suo FM, scordati tra loro (DETUNE fino a 28 cent) e aperti nello stereo (APERTURA).
- **SPECTRUM**: risintesi di un'impronta, cioè di un timbro misurato dall'IMITATOR o costruito per i suoni di fabbrica. Fino a 48 armoniche per voce, ognuna con la sua frequenza (anche fuori dalla serie armonica, come nelle corde del pianoforte), il suo attacco, un decadimento rapido e uno lento, il battimento tra corde gemelle. In più il colpo d'attacco (martelletto, plettro) e il fiato. L'impronta può avere fino a 3 zone di tastiera, interpolate tra loro. DURATA allunga o accorcia i decadimenti, INARMONIA stringe o allarga la serie, RUMORE dosa attacco e fiato, FORMANTI fa seguire al timbro la frequenza invece del numero d'armonica (utile per voci e strumenti con cassa).
- **TOCCO**: tutto quello che cambia con la forza del tasto, in una sezione sola. Suonando piano il suono resta morbido e chiuso, suonando forte si apre, si inasprisce e prende corpo. CURVA decide quanto bisogna picchiare (a sinistra basta un tocco leggero, a destra serve forza); il display mostra la curva e accende un LED sulla dinamica dell'ultima nota. Poi le destinazioni: > VOLUME, > TAGLIO (fino a quasi due ottave tra piano e forte), > INVILUPPO (piano lo riduce, forte lo raddoppia), > RISONANZA (il colpo forte diventa acido), > CALORE (il colpo forte satura e si riempie di armoniche pari), > ATTACCO (il colpo forte accorcia l'attacco di ampiezza e filtro), > FM (indice di modulazione) e > SPECTRUM (le armoniche alte delle impronte).
- **INVILUPPI**: tre ADSR per ampiezza, filtro e indice FM. L'attacco ha la curva di un condensatore che si carica, come negli inviluppi analogici.
- **LFO**: sei forme (TRI, SINE, SAW, SQUARE, S&H, DERIVA che è un casuale liscio), velocità da 0,02 a 20 Hz, ritardo d'ingresso, quattro destinazioni (intonazione, taglio, indice FM, forma d'onda). La rotella di modulazione aggiunge vibrato.
- **VOCE**: POLY a 10 voci oppure MONO con legato e ultima nota. GLIDE funziona in tutti e due i modi. BEND da 0 a 12 semitoni.
- **EFFETTI**: CHORUS I, II e I+II a 0,4 e 0,6 Hz con banda limitata a 9 kHz. SPAZIO è un riverbero a 8 linee con coda da 0,8 a 8 secondi.
- **USCITA**: BASSI MONO porta in mono tutto quello che sta sotto 60, 100, 150 o 200 Hz (24 dB/ottava sul lato stereo). Poi il VOLUME e un limitatore con anticipo di 1,5 ms che tiene il picco a -1 dBFS.
- **PANIC** spegne subito tutto: voci, pedale, pitch bend, chorus e riverbero. Fa lo stesso anche il CC 120.
- **LEARN** e **CONTROLLER**: MIDI Learn su ogni controllo (clic destro sul controllo, oppure LEARN e poi clic), con i profili pronti dei controller come negli altri plugin MBStudio91.
- Doppio clic su una manopola: torna al valore iniziale. La finestra si ridimensiona dall'angolo in basso a destra.

## SCENA

![SCENA](docs/scena.png)

Il tasto SCENA nell'intestazione apre la sua finestra. La tastiera sotto resta visibile.

- **MODO**: OFF, DRONE, SEQUENZA oppure DRONE+SEQ. **SCALA**: ionico, dorico, frigio, lidio, misolidio, eolio, locrio, minore armonica, pentatonica minore e maggiore, frigio dominante, esatonale.
- **TASTI**: con TRASPONE un tasto sceglie la tonica e fa partire la scena, che resta in moto anche lasciando il tasto. Con SUONA la tastiera suona sopra la scena.
- **PLAY** avvia e ferma la scena. Quando la DAW è in riproduzione la scena segue il suo tempo e la sua posizione (sul tasto compare DAW), altrimenti usa TEMPO. Se la DAW salta (loop, riavvolgimento) la scena riparte pulita, senza note appese.
- **DRONE**: un accordo del modo da 1 a 6 VOCI (tonica, quinta, ottava, terza, nona, settima). Ogni CAMBIO OGNI battute, con probabilità MOVIMENTO, passa a un altro grado (IV, V, vi, ii...) e poi torna alla tonica. Le note comuni restano tenute, le altre si spostano sull'ottava più vicina e si incrociano per mezzo tempo. REGISTRO sposta l'accordo di ottava, RESPIRO e VEL. RESPIRO muovono lentamente filtro e volume.
- **SEQUENZA**: un giro di 4-32 PASSI a 1/4, 1/8, 1/8T, 1/16, 1/16T o 1/32. Lo genera il SEME: lo stesso seme ridà sempre lo stesso giro, NUOVA ne sceglie uno a caso. DENSITÀ decide quanti passi suonano, OTTAVE quanto si allarga, ACCENTI quanto pesano i passi accentati (passano dal TOCCO: forte vuol dire più aperto e acido), EVOLUZIONE quanti passi cambiano a ogni giro, GATE quanto dura ogni nota. Con DRONE+SEQ la sequenza suona un'ottava sopra e segue i cambi d'accordo del drone.
- Il riquadro di sinistra mostra le note del drone, quello di destra il giro, con gli accenti più accesi e il passo corrente in ambra.

## Preset dell'utente

In fondo al menu dei preset ci sono SALVA PRESET... e APRI CARTELLA PRESET. Un preset salvato contiene tutti i parametri, l'impronta SPECTRUM (anche quella misurata dall'IMITATOR) e la tonica della SCENA. Si ritrova nel menu sotto UTENTE. I file `.n91` stanno in `~/Library/Application Support/MBStudio91/NOVANTUNO/Preset` sul Mac, in `%APPDATA%\MBStudio91\NOVANTUNO\Preset` su Windows e in `~/.config/MBStudio91/NOVANTUNO/Preset` su Linux: si possono copiare e scambiare. Salvando con un nome già usato, il preset viene sostituito.

## IMITATOR

![IMITATOR](docs/imitator.png)

Il tasto IMITATOR nell'intestazione apre la sua finestra.

1. Carica o trascina da 1 a 3 registrazioni dello stesso strumento (WAV, AIFF, FLAC, MP3). Una nota tenuta e isolata per file. Con tre note (grave, centrale, acuta) il timbro cambia salendo sulla tastiera come nell'originale.
2. ASCOLTA ORIGINALE fa sentire le registrazioni caricate.
3. IMITA lavora per circa 30 secondi senza fermare l'audio. Per ogni registrazione misura l'altezza e l'accordatura, l'inarmonicità, la traiettoria di ogni armonica (demodulazione), i due decadimenti e il battimento, il rumore d'attacco e di fiato al netto del fruscio della registrazione, il vibrato, l'apertura stereo e il rilascio. Poi prepara due versioni.
   - **SPECTRUM** risuona le armoniche misurate. È la strada per pianoforti, piani elettrici e campane.
   - **SYNTH** è una ricerca evolutiva (CMA-ES) che regola VCO, FM, filtro, inviluppi, LFO e unisono finché il suono somiglia alla registrazione. Il risultato è un suono normale di NOVANTUNO, tutto modificabile. Usa tutti i core meno due, così la DAW resta libera.
4. Per ognuna mostra la somiglianza in percentuale, misurata confrontando gli spettrogrammi mel senza contare il rombo sotto la fondamentale e il fruscio di fondo della registrazione. 2 dB di differenza media valgono circa 85%: è quanto cambia spostando il filtro di un terzo d'ottava. APPLICA mette il suono nel pannello e il nome nel menu dei preset. L'impronta si salva insieme al progetto della DAW.

Cosa sa fare e cosa no, provato su questa versione (server Linux a 2 core, 25 secondi di ricerca):

| Registrazione | SPECTRUM | SYNTH |
|---|---|---|
| pianoforte a coda vero, una nota (Salamander Grand, C2 / C4 / C6) | 78% / 79% / 69% | 59% / 58% / 55% |
| pianoforte a coda vero, tre note insieme | 75% | 52% |
| piano elettrico vero a lamella, una nota (jRhodes3c, D4, campione di 1,7 s) | 57% | 78% |
| pad di NOVANTUNO con PWM e LFO (LOUNGE PIEDMONT) | 44% | 69% (81% con 150 secondi di ricerca) |
| EP in FM di NOVANTUNO (FUSION 86) | 81% | 61% |

I campioni Salamander (CC-BY 3.0) e jRhodes3c sono serviti solo per le prove e non sono nel plugin. Sul Mac con più core la ricerca SYNTH fa molte più prove nello stesso tempo e arriva più in alto.

Limiti di questa versione: servono note isolate, non una frase suonata; i suoni con modulazioni lente e marcate (PWM, filtri che si muovono) vengono meglio con la versione SYNTH; la risintesi non riproduce il riverbero della stanza, che va aggiunto con SPAZIO.

## La pulizia

- Le voci girano a frequenza doppia sotto i 60 kHz (88,2 o 96 kHz interni) e tornano alla frequenza della DAW con un filtro FIR da 95 coefficienti (finestra di Kaiser). Saturazione, FM e filtro non generano così aliasing udibile.
- La saturazione di CALORE usa l'anti-aliasing per antiderivata (ADAA). Rispetto a una saturazione normale toglie 11-13 dB di aliasing.
- I bassi restano asciutti e centrati. Il chorus non li tocca (sotto i 160 Hz), il riverbero nemmeno (sotto i 180 Hz) e BASSI MONO toglie il lato stereo in basso.
- Quando servono più di 10 voci, quella rubata si spegne in 3 ms prima che parta la nuova nota, quindi niente clic.
- La continua viene tolta in uscita (filtro a 4 Hz).

## Suoni di fabbrica

24 suoni originali, tutti livellati a -18 dBFS RMS (i percussivi e quelli SPECTRUM a -8 dBFS di picco):

VELLUTO 91, NEBBIA SULLE LANGHE, ALPI DI VETRO, BASSO PROFONDO, DUB DEL PO, FUSION 86, LOUNGE PIEDMONT, ARCHI DI CUNEO, CORO DI NEBBIA, MARE DI SAVONA, ORGANO 91, PIOMBO CALDO, STELLE DI ORIONE, LEAD MORBIDO, PLUCK DI VETRO, PIANOFORTE 91, LAMELLA ELETTRICA, ANCIA ELETTRICA, CAMPANA DI VETRO, DRONE DELLE LANGHE, SEQUENZA 91, COLONNA SONORA, VUOTO COSMICO, INIZIALE.

DRONE DELLE LANGHE (dorico), SEQUENZA 91 (eolio, 1/16 a 110 BPM), COLONNA SONORA (eolio, drone più sequenza a 1/8) e VUOTO COSMICO (lidio, sei voci) usano la SCENA: premi PLAY o un tasto.

Le impronte di PIANOFORTE 91, LAMELLA ELETTRICA, ANCIA ELETTRICA e CAMPANA DI VETRO non vengono da campioni: sono costruite dalla fisica degli strumenti (corda battuta a circa 1/8 della lunghezza con inarmonicità crescente verso gli acuti e corde gemelle che battono; lamella con fondamentale dominante e componente a campana; ancia con seconda e terza armonica forti; campana con rapporti inarmonici fissi).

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
| tempo di calcolo, 4 note di PIANOFORTE 91 (SPECTRUM, 48 armoniche) | 10% |
| IMITATOR sul pianoforte di fabbrica: nota, inarmonicità misurata / vera, somiglianza | +0,04 semitoni, 1,02, 78% |
| SCENA: note del drone fuori dal modo, note appese dopo lo stop o un salto della DAW | 0, 0 |
| SCENA: scarto della sequenza dal passo (1/16 a 120 BPM, blocchi di 333 campioni) | 1 campione |
| SCENA: stesso seme, stessa sequenza | sì |
| TOCCO, energia sopra 1,5 kHz tra forte e piano: BASSO PROFONDO / PIANOFORTE 91 / LAMELLA ELETTRICA / VELLUTO 91 | +45 / +23 / +28 / +2,4 dB |

`tools/render.cpp` suona tutti i preset e scrive i WAV (`novantuno_render -w`) per ascoltarli senza DAW. `tools/imitate.cpp` è l'IMITATOR da riga di comando: `novantuno_imitate nota1.wav nota2.wav nota3.wav` stampa l'analisi e scrive le due versioni in WAV.

## Compilare in locale

Serve CMake 3.22 o successivo. JUCE 9.0.5 viene scaricato da solo.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target NOVANTUNO_VST3 NOVANTUNO_Standalone
```

Solo il motore e le prove, senza JUCE: `cmake -S . -B build -DNOVANTUNO_ONLY_ENGINE=ON`.

## Licenza

GPL v3 (vedi LICENSE). JUCE è usato sotto la sua licenza GPL. I font Bebas Neue e Antonio sono SIL Open Font License 1.1 (file in `MBStudioUI/fonts`).
