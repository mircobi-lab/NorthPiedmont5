# MBStudio91 NorthPiedmont5

Sintetizzatore virtual analog in stile MBStudio91 per Mac, Windows e Linux (VST3, AU su Mac, app autonoma). Segue lo schema del pannello del Nord Lead 4 del 2013: due oscillatori per voce, tavole d'onda sull'OSC 1, modulazione dell'OSC 2 sull'OSC 1, filtro a sette modi, Impulse Morph, arpeggiatore ed effetti. Il motore è scritto da zero e non contiene campioni, suoni, tavole o codice di Clavia.

## Scaricare

Le versioni compilate le prepara GitHub a ogni aggiornamento, nella pagina [Releases](../../releases/latest).

| File | Cosa contiene |
|---|---|
| NorthPiedmont5-VST3-mac.zip | plugin VST3 per Mac (Apple Silicon e Intel) |
| NorthPiedmont5-AU-mac.zip | plugin Audio Unit per Mac |
| NorthPiedmont5-App-mac.zip | versione autonoma per Mac |
| NorthPiedmont5-VST3-win.zip | plugin VST3 per Windows 64 bit |
| NorthPiedmont5-App-win.zip | versione autonoma per Windows |
| NorthPiedmont5-VST3-linux.zip / NorthPiedmont5-App-linux.zip | Linux 64 bit |

Su Mac il plugin non è firmato da Apple. Dopo averlo copiato, nel Terminale:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/NorthPiedmont5.vst3 ~/Library/Audio/Plug-Ins/Components/NorthPiedmont5.component /Applications/NorthPiedmont5.app
```

## Il pannello

Prima fila:

- **VOCE**: modo POLY (20 voci), LEGATO (glide solo tra note legate), MONO, UNISON 1, 2 e 3 (2, 3 o 4 voci per nota, allargate nello stereo). GLIDE, DETUNE dell'unison, escursione del BEND. ACCORDO con SET: tieni un accordo, premi SET, e ogni tasto suonerà quell'accordo trasportato.
- **LFO 1**: triangolo, quadra e quattro denti di sega (dritto, rovescio e due morbidi). Destinazioni filtro, OSC MOD, OSC MIX, altezza dell'OSC 2, ampiezza, quantità dell'FX. CLOCK lo aggancia al tempo, KBD SYNC lo fa ripartire alla prima nota.
- **ARPEGGIATORE**: su, giù, su/giù, casuale, POLY (tutto l'accordo a ogni passo), da 1 a 4 ottave, durata della nota. Col CLOCK segue il tempo dell'host, altrimenti il BPM interno.
- **OSC 1**: sinusoide, triangolo, sega, impulso fisso (50, 25, 10%), PWM e 32 tavole in otto famiglie: analogiche, campane, classiche, digitali, elettriche, formanti, organi, pianoforti. Lo schermo mostra la forma scelta. Le quattro FORMANTI (vocali A, E, I, O) restano alla stessa frequenza su tutta la tastiera, come succede alla voce.
- **OSC MOD** (l'OSC 2 agisce sull'OSC 1): FM 1 (modulazione di fase dalla sinusoide dell'OSC 2), FM 2 (dalla forma vera dell'OSC 2, più ruvida), FM 3 (FM esponenziale, più analogica), SYNC MORB (l'OSC 1 inverte la direzione a ogni ciclo dell'OSC 2: sync senza salti), SYNC DURO (con correzione anti-aliasing del salto). Nei due sync la quantità alza l'OSC 1 fino a 3 e 4 ottave.
- **OSC 2**: triangolo, sega, impulso, PWM, rumore. Con il rumore SEMITONI regola il colore e FINE la risonanza. KBD OFF lo stacca dalla tastiera. OSC MIX dosa i due oscillatori.
- **AMPLIFICATORE**: ADSR, velocity, livello. Accanto, i LED delle 20 voci.

Seconda fila:

- **LFO 2**: quadra, sega, sega rovescia, rumore filtrato, casuale a gradini. Destinazioni filtro, OSC MOD, altezza OSC 1+2, altezza OSC 2, pan, larghezza d'impulso.
- **MOD ENV**: attacco e decadimento/rilascio, quantità positiva o negativa. Destinazioni OSC MIX, OSC MOD, altezza OSC 1+2, altezza OSC 2, FX, quantità dell'LFO 2. DA IMPULSE lo fa ripartire quando premi un tasto Impulse Morph.
- **FILTRO**: LP 12, LP 24, LP 48, LADDER M (scala a transistor), LADDER TB (tre poli con la reazione presa dopo un passa alto, risonanza sottile e bassi pieni), BP 24, HP 24. Inviluppo positivo o negativo, drive graduale, velocity sulla quantità d'inviluppo, inseguimento della tastiera OFF, 1/3, 2/3, 1/1.
- **INVILUPPO FILTRO**: ADSR.
- **FX**: CRUSH, DRIVE, TALK 1 e TALK 2 (vocali A-E-I-O-U con formanti maschili e femminili), COMP, COMB. La quantità si può muovere con LFO 1, MOD ENV e morph. Accanto il VOLUME generale.
- **DELAY / RIVERBERO**: delay fino a 1,4 s (anche a tempo, con ping pong) oppure riverbero ROOM, STAGE, HALL con coda, brillanza e dry/wet.

In basso:

- **MOD**: ruota di modulazione sul pannello (si somma a quella della tastiera MIDI, CC 1).
- **IMPULSE MORPH 1, 2, 3**: finché tieni premuto, i controlli saltano ai loro punti d'arrivo; premuti insieme si sommano (7 combinazioni). Funzionano anche su tipi di filtro, forme d'onda e scelte.
- **MORPH**: scegli MODIFICA RUOTA, VELOCITÀ o IMPULSE 1-3, gira i controlli fino a dove vuoi arrivare, poi torna su MORPH: SUONA. I controlli tornano ai valori di base e quelli con un punto d'arrivo hanno un LED ambra. CANCELLA toglie i punti d'arrivo della sorgente in modifica.
- **MUTATORE**: VARIA ritocca poco, MUTA ritocca di più e cambia qualche scelta, CASUALE crea un suono nuovo entro limiti suonabili. Modo voce, arpeggiatore, volume e clock restano fermi.
- **PANIC**, **LEARN** e **CONTROLLER** come negli altri plugin MBStudio91 (clic destro su un controllo per il MIDI Learn).

25 suoni di fabbrica originali MBStudio91, più INIT. CARICA e SALVA lavorano con file `.np5` nella cartella `Documenti/MBStudio91/NorthPiedmont5`; i file contengono anche i morph e l'accordo memorizzato.

## Cosa manca rispetto allo strumento originale

- Un solo strato di suono: lo strumento originale ha 4 slot multitimbrici con split e layer. Per ora si ottiene la stessa cosa con quattro istanze nella DAW.
- Mancano i 128 pattern che sostituiscono le forme degli LFO e la memoria delle Performance.
- Il morph della velocity usa la velocity dell'ultima nota per tutte le voci, non nota per nota.
- Clavia non pubblica come sono fatti dentro i tre modi FM, il sync morbido e i filtri ladder: qui sono un'interpretazione MBStudio91, descritta sopra.

## Fonti per lo schema

Controllate il 17 dicembre 2026:

- 20 voci, 4 parti, due oscillatori per voce, True Voice Unison fino a 4 oscillatori, sezione FX con riverbero, delay, crush e distorsione ([Wikipedia, Nord Lead](https://en.wikipedia.org/wiki/Nord_Lead));
- forme dell'OSC 1 e dell'OSC 2, OSC MOD con sync morbido e duro e tre modi FM, filtro 12/24/48 dB passa basso, passa banda, passa alto, Ladder M e Ladder TB, inseguimento della tastiera off, 1/3, 2/3, 1/1, drive graduale, forme e destinazioni dei due LFO, destinazioni del MOD ENV, arpeggiatore su, giù, su/giù, casuale e poly su 1-4 ottave, effetti crush, drive, due talk, compressore e comb, delay fino a 1400 ms, riverbero room, stage e hall, Impulse Morph a 7 combinazioni, mutatore, modi poly, legato, mono e True Unison 1-3 ([Nord Keyboards, Nord Lead 4](https://nordkeyboards.com/legacy-products/nord-lead-4));
- tavole d'onda sull'OSC 1 e formanti indipendenti dall'altezza, filtri ispirati alla Mini e alla TB-303 ([Nord Keyboards](https://www.nordkeyboards.com/node/117));
- sette modi del filtro, cinque passa basso, un passa alto e un passa banda ([Sound On Sound, gennaio 2014](https://www.soundonsound.com/reviews/clavia-nord-lead-4)).

Nord e Nord Lead sono marchi di Clavia DMI AB. NorthPiedmont5 non è collegato a Clavia e non ne contiene suoni, programmi, tavole o codice. Le 32 tavole d'onda sono calcolate dal programma all'avvio con spettri disegnati per MBStudio91.

## Compilare in locale

Serve CMake 3.22 o successivo; JUCE 9.0.5 viene scaricato da solo.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target NorthPiedmont5_VST3 NorthPiedmont5_Standalone
```

`np5_render` prova il motore senza JUCE: i sette filtri, i cinque modi OSC MOD, le tavole, unison, arpeggiatore, accordo, tutti gli effetti, riverberi e 20 voci insieme, e si ferma con errore se trova silenzi, valori non validi o livelli troppo alti. L'icona delle app la genera `Assets/brand/make_icon.py`.
