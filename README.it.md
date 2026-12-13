<p align="center"><a href="README.md">English</a> · <b>Italiano</b></p>

# RFJOY - tester per joystick e mouse retro

**RFJOY** trasforma un **Arduino Pro Micro** (ATmega32U4, 5 V) in un tester USB per **joystick, paddle, pad e mouse** retro con la spina DB9.
Si usa **da una pagina web** con Web Serial (Chrome, Edge o Firefox 151+ sul computer): niente driver e niente programmi da installare.

### → [Apri il tester: retrofixer.it/tester-joystick-mouse](https://retrofixer.it/tester-joystick-mouse/)

<p align="center"><img src="docs/images/tester-page.png" width="820" alt="La pagina del tester con un mouse Amiga"></p>
<p align="center"><sub>La pagina con un mouse Amiga simulato.</sub></p>

## Joystick USB per il PC (firmware 2.1)

Quando la pagina non è collegata la scheda è un joystick USB (HID) per emulatori e giochi; quando la pagina si collega è il tester. Di base legge i joystick a contatti con il comune sul piedino 8, senza +5 V. Gli altri tipi (MSX, Mega Drive, Vectrex, paddle, mouse...) si salvano dalla pagina e restano nella EEPROM. **Non ancora provato su una scheda vera.**

## Cosa prova

| Dispositivo | Stato |
|---|---|
| Joystick C64 / Atari, anche con autofire | provato sul vero |
| Quickshot multi-sistema (modi C64, Amstrad e MSX) | provato sul vero |
| Controller Vectrex, paddle C64 | provati sul vero |
| Mouse Amiga e Atari ST | provati sul vero |
| Mouse C64 1351, proporzionale e modo joystick | provato sul vero |
| Mouse MSX | provato sul vero |
| Pad Mega Drive (3 e 6 tasti) e Master System | solo simulati |
| Joystick a 5 pulsanti ([progetto di crystalct](https://github.com/crystalct/5plusbuttonsJoystick/)) | solo simulato |
| Mouse Acorn Archimedes, con adattatore | solo simulato |
| Mouse Apple (Mac 128K/512K/Plus, IIc, IIe), con adattatore | solo simulato |
| Mouse PC PS/2 (anche rotella), con adattatore | novità della 1.5, solo simulato |
| Mouse PC seriale (Microsoft, Logitech, Mouse Systems), con adattatore | novità della 1.5, solo simulato; è fatto per 6-15 V, il tester ne dà 5 |

Joystick sconosciuto? Il modo **Automatico** trova il comune e propone le macchine compatibili. La pagina segnala anche contatti sempre chiusi,
rimbalzi, collegamenti inattesi, contatti sporchi (in kΩ) e salti dei potenziometri. I mouse ADB non sono supportati.

## Hardware

Ogni piedino del DB9 va a un piedino del Pro Micro attraverso la sua resistenza da **470 Ω** (da 470 Ω a 1 kΩ): un joystick sbagliato o in corto vede solo pochi mA.

| DB9 (maschio) | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| Pro Micro | 4 | 6 | 8 | 9 | A0 | A1 | 10 | A2 | A3 |

**Per i mouse** (facoltativo) quattro transistor danno +5 V e massa veri, ognuno comandato attraverso 1 kΩ:

| Pro Micro | Transistor | Emettitore | Collettore |
|---|---|---|---|
| D2 | BC327 | +5 V attraverso 10 Ω | DB9 7 |
| D3 | BC327 | +5 V attraverso 10 Ω | DB9 5 |
| D5 | BC337 | GND | DB9 8 |
| D7 | BC337 | GND | DB9 9 |

L'alimentazione si accende solo se scegli un mouse e spunti la casella, e il firmware la spegne se la tensione sul piedino alimentato cala.
Per il 1351 servono anche **1 nF** tra il piedino 9 del DB9 e GND e tra il piedino 5 e GND.

**LED di stato** (facoltativo, firmware 1.7): un RGB da 5 mm a fori passanti, diffuso, a **catodo comune** (catodo a GND), con 1 kΩ per colore: rosso sul 14, verde sul 15, blu sul 16.
Verde = joystick senza +5 V, viola = +5 V attraverso le resistenze, blu = +5 V diretto (mouse), bianco = pagina collegata, rosso = corto, spento = non fa da joystick.
I lampeggi all'avvio dicono il tipo salvato:

| Lampeggi | Verde | Viola | Blu |
|---|---|---|---|
| 1 | C64, Atari, Amiga, ST, Amstrad | MSX | Amiga, Acorn |
| 2 | paddle | Master System | Atari ST |
| 3 | altri a contatti | Mega Drive | C64 1351 |
| 4 | | Vectrex | MSX |
| 5 | | 3 tasti, autofire alimentato | Apple |
| 6 | | | PS/2 |

I piedini vanno nell'ordine R K G B; esistono anche LED R K B G: dalla pagina scegli «LED R K G B» o «LED R K B G» (firmware 2.1, salvato nella scheda; il pulsante evidenziato è l'ordine attuale). Provato sul PCB 1.1: rosso e verde insieme non sembravano mai giallo, perciò dalla 2.1 il «+5 V attraverso le resistenze» è viola (rosso + blu), che si miscela meglio.

### Adattatori

| Mouse | Adattatore (piedino del mouse → piedino DB9 del tester) |
|---|---|
| Acorn Archimedes (mini-DIN 9) | 1→4, 5→2, 7→1, 9→3, 2→6, 3→5, 8→9, 6→7, 4→8 |
| Apple M0100 / IIc / IIe | 2→7, 3→8, 5→1, 4→2, 9→3, 8→4, 7→6 |
| PS/2 (mini-DIN 6) | 4 (+5 V)→7, 3 (GND)→8, 5 (CLOCK)→3, 1 (DATA)→4 |
| Seriale (DB9) | 7 e 4 (RTS, DTR)→7, 5 e 3 (GND, TXD)→8, 2 (RXD)→6. Non infilarlo direttamente |

### PCB

<p align="center"><img src="docs/images/pcb-top.png" width="330" alt="PCB, sopra"> <img src="docs/images/pcb-bottom.png" width="330" alt="PCB, sotto"></p>

Il PCB è condiviso su **[PCBWay](https://www.pcbway.com/project/shareproject/RFJOY_Retro_joystick_and_mouse_tester_USB_gamepad_Pro_Micro_18a9b7a6.html)**: gerber, progetto KiCad 10, schema e componenti. Qui trovi lo [schema (PDF)](hardware/pcb/schema.pdf) e la [lista componenti](hardware/pcb/bom.csv). 45 × 60 mm, due facce. DRC senza errori. **La versione 1.1 (con il LED) è stata prodotta e funziona.** Prima di ordinare controlla:

- il DB9: maschio, ad angolo, 2,84 mm tra le file;
- il Pro Micro: 15,24 mm tra le file, USB a filo del bordo;
- i transistor: piedini C-B-E, lato piatto verso il Pro Micro.

R14 (10 Ω): meglio una 1206 da 0,5 W.

### Custodia

<p align="center"><img src="docs/images/case-exploded.png" width="400" alt="Custodia esplosa"> <img src="docs/images/case.png" width="400" alt="Custodia chiusa"></p>

[`hardware/case`](hardware/case): STEP (modificabile in Fusion 360), STL e sorgente CadQuery. Due versioni: **basso** (Pro Micro saldato sui suoi pin) e
**zoccolo** (Pro Micro su strip femmina da 8,5 mm). Quattro viti autofilettanti M3 × 10 o M3 × 12 da sotto. La prima stampa (versione zoccolo) ha mostrato che il Pro Micro sporge circa 1 mm dal bordo del PCB e non entrava nella parete lato USB: ora la parete interna è 3,2 mm più indietro (la custodia è più lunga di 3,2 mm). Questa versione è stata **stampata e provata nella versione basso**: la scheda entra e chiude bene.

[`custodia-basso.3mf`](hardware/case/custodia-basso.3mf) è il progetto Bambu Studio della versione basso così come l'ho stampata, multicolore su una stampante Bambu Lab: aprilo in Bambu Studio (o OrcaSlicer) e controlla i filamenti prima di fare lo slicing.

## Installare il firmware

Dalla [pagina del tester](https://retrofixer.it/tester-joystick-mouse/), sezione *Firmware*, con un clic. Oppure carica [`hex/rfjoy-v2.1.hex`](hex) con un programma AVR109,
o apri [`firmware/rfjoy`](firmware/rfjoy) nell'IDE di Arduino (scheda *Arduino Leonardo*).

## Protocollo

Righe di testo sulla seriale USB; i comandi sono descritti in testa a [`rfjoy.ino`](firmware/rfjoy/rfjoy.ino).

## Licenza

[GPL-3.0](LICENSE). Un progetto [RetroFixer](https://retrofixer.it/). I pinout dei joystick di 25 macchine: [retrofixer.it/joystick-retro](https://retrofixer.it/joystick-retro/).
