<p align="center"><b>English</b> · <a href="README.it.md">Italiano</a></p>

# RFJOY - retro joystick and mouse tester

**RFJOY** turns an **Arduino Pro Micro** (ATmega32U4, 5 V) into a USB tester for retro **joysticks, paddles, pads and mice**
with a DB9 plug. It is driven **from a web page** through Web Serial (Chrome, Edge or Firefox 151+ on a computer): no drivers, no programs to install.

### → [Open the tester: retrofixer.it/en/tester-joystick-mouse](https://retrofixer.it/en/tester-joystick-mouse/)

<p align="center"><img src="docs/images/tester-page.png" width="820" alt="The tester page with an Amiga mouse"></p>
<p align="center"><sub>The page with a simulated Amiga mouse.</sub></p>

## USB joystick for the PC (firmware 2.1)

While the page is not connected the board is a USB (HID) joystick for emulators and games; when the page connects it is the tester. By default it reads switch joysticks with the common on pin 8, no +5 V. Other types (MSX, Mega Drive, Vectrex, paddles, mice...) are saved from the page and stay in EEPROM. **Not yet tested on a real board.**

## What it tests

| Device | Status |
|---|---|
| C64 / Atari joysticks, with autofire | tested on real hardware |
| Multi-system Quickshot (C64, Amstrad and MSX modes) | tested on real hardware |
| Vectrex controller, C64 paddles | tested on real hardware |
| Amiga and Atari ST mice | tested on real hardware |
| C64 1351 mouse, proportional and joystick mode | tested on real hardware |
| MSX mouse | tested on real hardware |
| Mega Drive (3 and 6 buttons), Master System pads | simulated only |
| 5-button joystick ([crystalct's project](https://github.com/crystalct/5plusbuttonsJoystick/)) | simulated only |
| Acorn Archimedes mouse, with an adapter | simulated only |
| Apple mouse (Mac 128K/512K/Plus, IIc, IIe), with an adapter | simulated only |
| PS/2 PC mouse (wheel too), with an adapter | new in 1.5, simulated only |
| Serial PC mouse (Microsoft, Logitech, Mouse Systems), with an adapter | new in 1.5, simulated only; made for 6-15 V, the tester gives 5 |

Unknown joystick? **Automatic** mode finds the common pin and suggests the machines it fits. The page also reports stuck contacts,
bouncing, unexpected links, dirty contacts (in kΩ) and jumps in potentiometers. ADB mice are not supported.

## Hardware

Each DB9 pin goes to a Pro Micro pin through its own **470 Ω** resistor (470 Ω to 1 kΩ), so a wrong or shorted joystick only sees a few mA.

| DB9 (male) | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| Pro Micro | 4 | 6 | 8 | 9 | A0 | A1 | 10 | A2 | A3 |

**For mice** (optional) four transistors give real +5 V and ground, each driven through 1 kΩ:

| Pro Micro | Transistor | Emitter | Collector |
|---|---|---|---|
| D2 | BC327 | +5 V through 10 Ω | DB9 7 |
| D3 | BC327 | +5 V through 10 Ω | DB9 5 |
| D5 | BC337 | GND | DB9 8 |
| D7 | BC337 | GND | DB9 9 |

The power only comes on when you pick a mouse and tick the box, and the firmware cuts it when the powered pin drops.
The 1351 also needs **1 nF** from DB9 pin 9 to GND and from pin 5 to GND.

**Status LED** (optional, firmware 1.7): a 5 mm through-hole diffused **common cathode** RGB (cathode to GND), 1 kΩ per colour: red on 14, green on 15, blue on 16.
Green = joystick without +5 V, purple = +5 V through the resistors, blue = direct +5 V (mouse), white = page connected, red = short, off = not acting as a joystick.
The blinks at start-up tell the saved type:

| Blinks | Green | Purple | Blue |
|---|---|---|---|
| 1 | C64, Atari, Amiga, ST, Amstrad | MSX | Amiga, Acorn |
| 2 | paddles | Master System | Atari ST |
| 3 | other switch types | Mega Drive | C64 1351 |
| 4 | | Vectrex | MSX |
| 5 | | 3 buttons, powered autofire | Apple |
| 6 | | | PS/2 |

Pins go in R K G B order; R K B G LEDs exist too: pick «LED R K G B» or «LED R K B G» on the page (firmware 2.1, saved in the board; the highlighted button is the current order). Tested on PCB 1.1: red and green together never looked yellow, so since 2.1 «+5 V through the resistors» is purple (red + blue), which mixes better.

### Adapters

| Mouse | Adapter (mouse pin → tester DB9 pin) |
|---|---|
| Acorn Archimedes (9-pin mini-DIN) | 1→4, 5→2, 7→1, 9→3, 2→6, 3→5, 8→9, 6→7, 4→8 |
| Apple M0100 / IIc / IIe | 2→7, 3→8, 5→1, 4→2, 9→3, 8→4, 7→6 |
| PS/2 (mini-DIN 6) | 4 (+5 V)→7, 3 (GND)→8, 5 (CLOCK)→3, 1 (DATA)→4 |
| Serial (DB9) | 7 and 4 (RTS, DTR)→7, 5 and 3 (GND, TXD)→8, 2 (RXD)→6. Do not plug it in directly |

### PCB

<p align="center"><img src="docs/images/pcb-top.png" width="330" alt="PCB, top"> <img src="docs/images/pcb-bottom.png" width="330" alt="PCB, bottom"></p>

The PCB is shared on **[PCBWay](https://www.pcbway.com/project/shareproject/RFJOY_Retro_joystick_and_mouse_tester_USB_gamepad_Pro_Micro_18a9b7a6.html)**: gerbers, KiCad 10 project, schematic and BOM. Here you find the [schematic (PDF)](hardware/pcb/schema.pdf) and the [parts list](hardware/pcb/bom.csv). 45 × 60 mm, two layers. DRC clean. **Version 1.1 (with the LED) has been manufactured and works.** Before ordering, check:

- the DB9: male, right angle, 2.84 mm between the rows;
- the Pro Micro: 15.24 mm between the pin rows, USB flush with the board edge;
- the transistors: C-B-E pinout, flat side towards the Pro Micro.

R14 (10 Ω): a 0.5 W 1206 is recommended.

### Case

<p align="center"><img src="docs/images/case-exploded.png" width="400" alt="Case, exploded"> <img src="docs/images/case.png" width="400" alt="Case, closed"></p>

[`hardware/case`](hardware/case): STEP (editable in Fusion 360), STL and the CadQuery source. Two versions: **basso** (Pro Micro soldered on its pin headers) and
**zoccolo** (Pro Micro on female headers, 8.5 mm). Four M3 × 10 or M3 × 12 self-tapping screws from below. The first print (zoccolo version) showed that the Pro Micro sticks out about 1 mm past the PCB edge and did not fit past the USB-side wall: the inner wall is now 3.2 mm further back (the case is 3.2 mm longer). This version has been **printed and tested in the basso version**: the board fits and the case closes well.

[`custodia-basso.3mf`](hardware/case/custodia-basso.3mf) is the Bambu Studio project of the basso version as I printed it, multicolour on a Bambu Lab printer: open it in Bambu Studio (or OrcaSlicer) and check the filaments before slicing.

## Install the firmware

From the [tester page](https://retrofixer.it/en/tester-joystick-mouse/), *Firmware* section, with one click. Or upload [`hex/rfjoy-v2.1.hex`](hex) with any AVR109 tool,
or open [`firmware/rfjoy`](firmware/rfjoy) in the Arduino IDE (board *Arduino Leonardo*).

Command-line build:

```
arduino-cli compile --fqbn arduino:avr:leonardo firmware/rfjoy
```

## Protocol

Text lines over USB serial; the commands are documented at the top of [`rfjoy.ino`](firmware/rfjoy/rfjoy.ino): `I` version, `Z` idle, `M` pin matrix, `D` driven mode and ADC,
`Q` quadrature mice, `P` SID-like POT timing (1351), `R` MSX mouse, `K` PS/2 mouse, `U` serial PC mouse.

## License

[GPL-3.0](LICENSE). A [RetroFixer](https://retrofixer.it/) project. Joystick pinouts of 25 machines: [retrofixer.it/en/joystick-retro](https://retrofixer.it/en/joystick-retro/).
