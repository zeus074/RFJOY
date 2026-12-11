/*
 * RetroFixer Joystick Tester - firmware for Arduino Pro Micro (ATmega32U4, 5 V / 16 MHz)
 * https://retrofixer.it/joystick-retro/
 *
 * Wiring: each pin of a male DE-9 goes to the Pro Micro through its own resistor (470 Ohm to 1 kOhm).
 * Nothing on the DE-9 is tied to +5 V or GND directly: the firmware creates "common", "ground" and
 * "+5 V" by driving pins through their resistors, so a wrong or shorted joystick only ever sees a
 * few milliamps. While the page is not connected (DTR low) the board is a USB joystick / mouse for the PC
 * (1.6): it uses the configuration saved by the page, or the default one (no +5 V).
 *
 *   DE-9 pin:      1   2   3   4   5    6    7    8    9
 *   Pro Micro pin: 4   6   8   9   A0   A1   10   A2   A3     (all of them can be read by the ADC)
 *
 * Protocol (USB serial, text lines, hex numbers; masks have bit 0 = DE-9 pin 1 ... bit 8 = pin 9):
 *   I                          -> "RFJOY 2.1"
 *   P pw pu                    -> SID mode (1.3), for the C64 1351 mouse. Like the C64's SID, every ~520 us
 *                                 (512 cycles of a PAL C64) the POT lines (DE-9 pins 9 and 5) are pulled low for
 *                                 ~260 us, then released, and the time until each line goes high is measured (in
 *                                 C64 cycles, 0..255). Streams "P xxx yyy ll" every 10 ms (last POT X, POT Y, pins low).
 *   Q pw xa xb ya yb pu        -> mouse mode (1.2). pw: power mask (1 = +5 V on DE-9 pin 7, 2 = +5 V on pin 5,
 *                                 4 = ground on pin 8, 8 = ground on pin 9); xa xb / ya yb: DE-9 pins of the two
 *                                 quadrature pairs; pu: pins with pull-up. Streams "Q xxxx yyyy ll eeee" every 10 ms:
 *                                 x, y = 16-bit step counters, ll = pins low, eeee = skipped steps (both lines changed).
 *                                 If the powered pin drops (short), power goes off at once and "S" is sent.
 *   R pw st pu                 -> MSX mouse mode (1.4). st: strobe pin (8). Every 20 ms the strobe toggles high, low,
 *                                 high, low and after each edge DE-9 pins 1-4 (bits 0-3) give X high, X low, Y high,
 *                                 Y low nibble. Streams "R xx yy ll": signed 8-bit deltas (+ = left / up), pins low.
 *   K pw                       -> PS/2 mouse mode (1.5), CLOCK on DE-9 pin 3, DATA on pin 4 (adapter needed). Powers the
 *                                 mouse, sets it up (wheel if present) and streams every 10 ms "K st id xxxx yyyy zzzz bb ee":
 *                                 st 0 = starting, 1 = running, 2 = no answer; id = device id; 16-bit counters (+ = right, up,
 *                                 wheel towards the user); buttons (bit 0 left, 1 right, 2 middle); line errors.
 *   U pw                       -> serial PC mouse (1.5), mouse output on DE-9 pin 6 (adapter needed), 1200 baud, RS-232 polarity
 *                                 (high = space). Streams every 10 ms "U st [bb ..]": st 0 = off/starting, 1 = running, then the
 *                                 bytes received (bit 7 is the stop bit for 7N1 mice).
 *   G                          -> "G id p": saved USB joystick configuration (1.6), "-" = default; p (2.1) = +5 V on the
 *                                 DE-9: 0 none, 1 through the resistors, 2 direct (mouse)
 *   W map id cmd               -> save it (1.6) and answer "G id". map: 12 hex bytes = DE-9 pins of up, down, left, right,
 *                                 buttons 1-4 (0 = none), analog X pin, analog Y pin, potentiometer (value * 10 kOhm against
 *                                 the pull-up, 0 = voltage), flags (bits 0-1: 0 pins, 1 Mega Drive, 2 three-button joystick
 *                                 with pin 7 toggled; bit 2 invert X, bit 3 invert Y, bit 4: joystick read in Q mode, bits 5-7: LED blinks).
 *                                 id: up to 11 characters. cmd: a D, Q, P, R or K command, or Z = do nothing.
 *   X                          -> erase the saved configuration (1.6), back to the default one; answers "G -"
 *   L n                        -> LED test (1.7): n = colour bits (1 red, 2 green, 4 blue) for 3 s; 8 = the LED is R K B G, 16 = it is R K G B
 *                                 (saved in EEPROM). Answers "L s" (s = 1 for R K B G). "L 0" only reads it.
 *   Z                          -> idle: every pin high impedance
 *   M                          -> matrix mode. Streams "M ff r1 r2 r3 r4 r5 r6 r7 r8 r9"
 *                                 ff = pins that are low with only the pull-ups on (nothing driven)
 *                                 rN = pins that go low while pin N is driven low (all others pulled up)
 *   D hi lo pu sel n lv adc    -> drive mode. hi/lo: pins driven high/low; pu: pins with pull-up
 *                                 (the others are plain inputs); sel: DE-9 pin toggled each step (0 = none);
 *                                 n: steps (1..8); lv: level of sel at step s = bit s; adc: pins to measure.
 *                                 Streams "D s1 .. sn a1 a2 .." : sN = pins low at step N, aN = 10-bit readings
 *                                 of the adc pins in pin order.
 * Pins driven high or low are excluded from the readings' meaning but still reported.
 *
 * 1.1: a frame every 2 ms (matrix) / 3 ms (drive), each line sent with a single write,
 *      every ADC channel read twice (the first reading after switching channel is thrown away).
 *
 * 1.2: optional mouse power. Four transistors, each driven through 1 kOhm:
 *        D2 -> BC327 (PNP) +5 V on DE-9 pin 7      D3 -> BC327 (PNP) +5 V on DE-9 pin 5
 *        D5 -> BC337 (NPN) ground on DE-9 pin 8    D7 -> BC337 (NPN) ground on DE-9 pin 9
 *      The PNP emitters take +5 V through 10 Ohm (or a 100 mA PTC). The power is direct (no 470 Ohm), so it is
 *      only switched on by a "Q" command and checked with the ADC every 5 ms.
 * 1.3: "P" mode (SID-like POT timing) for the 1351. Uses Timer1 as a 0.5 us clock and reads the POT lines
 *      straight from PINF (DE-9 pin 9 = A3 = PF4, pin 5 = A0 = PF7).
 * 1.4: "R" mode for MSX mice.
 * 1.7: optional RGB LED (common cathode) on pins 14 (red), 15 (green), 16 (blue), 1 kOhm each. Green: joystick, no +5 V;
 *      purple (2.1, was yellow): joystick, +5 V through the resistors; blue: direct +5 V on the DE-9 (mouse); white: page connected;
 *      red: short, power removed. At start-up it blinks (twice the same count) to tell the saved type.
 * 1.8: yellow looked green on a real board (the green die is much brighter with the same 1 kOhm): in yellow the green
 *      is on 1 ms in 8 (Timer0 compare B, ~122 Hz).
 * 1.9: the green/blue swap saved by 1.7 is used again (1.8 ignored it: an R K B G LED showed blue for green); the page
 *      no longer has the button. In yellow the dimmed pin is the one that really drives green.
 * 2.0: no swap at all: the LED must match the silkscreen R K G B (with an R K B G LED, cross the G and B legs).
 *      The swap saved by 1.7/1.9 is cleared at start-up.
 * 2.1: the pin order is chosen from the page (R K G B or R K B G, the saved one is shown), no toggle; 1.7/1.9 settings are kept.
 *      "+5 V through the resistors" is purple (red + blue, full brightness): on a real board red and green never looked
 *      yellow, red and blue mix well. The green dimming of 1.8 is gone.
 * 1.6: USB joystick and mouse (HID) while the serial port is closed; configuration in EEPROM.
 * 1.5: "K" (PS/2, pin change interrupt) and "U" (serial, Timer3 at 9600 Hz) modes for PC mice.
 *
 * GPL-3.0, RetroFixer 2026.
 */

#include <EEPROM.h>
#include <HID.h>

const uint8_t PIN[9] = {4, 6, 8, 9, A0, A1, 10, A2, A3};
const uint8_t ANA[9] = {A6, A7, A8, A9, A0, A1, A10, A2, A3};

const uint8_t PW_V7 = 2, PW_V5 = 3, PW_G8 = 5, PW_G9 = 7;   // transistor bases (through 1 kOhm)

enum { IDLE, MATRIX, DRIVE, QUAD, SIDM, MSXM, PS2M, SERM };
uint8_t stPin = 7;
uint8_t mode = IDLE;
uint16_t dHi, dLo, dPu, dAdc;
uint8_t dSel, dN, dLv;

char line[96];
uint8_t len = 0;
unsigned long last = 0;

const uint8_t LED_R = 14, LED_G = 15, LED_B = 16;
const int EE_SWAP = 200;                 // EEPROM: 1 = green and blue swapped (R K B G LED)
uint8_t ledNow = 255;
uint8_t ledBase = 0, ledN = 0, ledTest = 0;
bool ledSwap = false, ledShort = false;
unsigned long ledT = 0, ledTestT = 0;

void ledSet(uint8_t c) {
  if (c == ledNow) return;
  ledNow = c;
  if (ledSwap) c = (c & 1) | (c & 2) << 1 | (c & 4) >> 1;
  digitalWrite(LED_R, c & 1 ? HIGH : LOW); digitalWrite(LED_G, c & 2 ? HIGH : LOW); digitalWrite(LED_B, c & 4 ? HIGH : LOW);
}

void ledSwapSet(bool s) {
  ledSwap = s; EEPROM.update(EE_SWAP, s ? 1 : 0); ledNow = 255;
}

void ledBlink(uint8_t c, uint8_t n) { ledBase = c; ledN = n; ledT = millis(); }

uint8_t pw = 0, lowCnt = 0;
unsigned long pwT = 0, chkT = 0;

void powerOff() {                       // PNP bases high, NPN bases low: all four transistors off
  digitalWrite(PW_V7, HIGH); digitalWrite(PW_V5, HIGH);
  digitalWrite(PW_G8, LOW);  digitalWrite(PW_G9, LOW);
  pw = 0;
}

void powerOn(uint8_t m) {
  powerOff();
  if (m & 4) digitalWrite(PW_G8, HIGH);
  if (m & 8) digitalWrite(PW_G9, HIGH);
  delayMicroseconds(200);
  if (m & 1) digitalWrite(PW_V7, LOW);
  if (m & 2) digitalWrite(PW_V5, LOW);
  pw = m; pwT = millis(); lowCnt = 0; ledShort = false;
}

void pcOff() {                          // PS/2 interrupt and serial sampler off
  PCICR &= ~_BV(PCIE0); PCMSK0 = 0;
  TIMSK3 = 0; TCCR3B = 0;
}

void allInputs() {
  powerOff();
  pcOff();
  for (uint8_t i = 0; i < 9; i++) { pinMode(PIN[i], INPUT); digitalWrite(PIN[i], LOW); }
}

uint16_t readLow() {
  uint16_t m = 0;
  for (uint8_t i = 0; i < 9; i++) if (digitalRead(PIN[i]) == LOW) m |= (1u << i);
  return m;
}

char out[64];
uint8_t olen;

void hex3(uint16_t v) {
  const char *h = "0123456789ABCDEF";
  out[olen++] = ' ';
  out[olen++] = h[(v >> 8) & 15]; out[olen++] = h[(v >> 4) & 15]; out[olen++] = h[v & 15];
}

void sendLine() {                       // the whole line in one go: no half lines if USB is busy
  out[olen++] = '\n';
  Serial.write((const uint8_t *)out, olen);
}

void scanMatrix() {
  for (uint8_t i = 0; i < 9; i++) pinMode(PIN[i], INPUT_PULLUP);
  delayMicroseconds(100);
  uint16_t rows[9], free = readLow();
  for (uint8_t i = 0; i < 9; i++) {
    digitalWrite(PIN[i], LOW);          // pull-up off first, then drive low (through the 1 kOhm)
    pinMode(PIN[i], OUTPUT);
    delayMicroseconds(80);              // cable capacitance against the ~35 kOhm pull-ups
    rows[i] = readLow() & ~(1u << i);
    pinMode(PIN[i], INPUT_PULLUP);
    delayMicroseconds(40);
  }
  olen = 0; out[olen++] = 'M'; hex3(free);
  for (uint8_t i = 0; i < 9; i++) hex3(rows[i]);
  sendLine();
}

void applyDrive() {
  for (uint8_t i = 0; i < 9; i++) {
    uint16_t b = 1u << i;
    if (dHi & b) { digitalWrite(PIN[i], HIGH); pinMode(PIN[i], OUTPUT); }
    else if (dLo & b) { digitalWrite(PIN[i], LOW); pinMode(PIN[i], OUTPUT); }
    else if (dPu & b) pinMode(PIN[i], INPUT_PULLUP);
    else { pinMode(PIN[i], INPUT); digitalWrite(PIN[i], LOW); }
  }
}

uint16_t st[8];

void readSteps() {
  for (uint8_t s = 0; s < dN; s++) {
    if (dSel) {
      uint8_t p = PIN[dSel - 1];
      digitalWrite(p, (dLv >> s) & 1 ? HIGH : LOW);
      pinMode(p, OUTPUT);
    }
    delayMicroseconds(25);
    st[s] = readLow();
  }
}

void scanDrive() {
  readSteps();
  olen = 0; out[olen++] = 'D';
  for (uint8_t s = 0; s < dN; s++) hex3(st[s]);
  for (uint8_t i = 0; i < 9; i++) if (dAdc & (1u << i)) {
    analogRead(ANA[i]);                 // after a channel switch the sample capacitor still holds the old pin
    hex3(analogRead(ANA[i]));
  }
  sendLine();
}

// ---- mouse: quadrature decoding ----
uint8_t qa[2], qb[2], qs[2];
int16_t qc[2];
uint16_t qerr;
// index = previous state << 2 | new state, sequence 00 01 11 10; 2 = both lines changed (a step was missed)
const int8_t QT[16] = {0, 1, -1, 2, -1, 0, 2, 1, 1, 2, 0, -1, 2, -1, 1, 0};

uint8_t qread(uint8_t k) { return (digitalRead(PIN[qa[k] - 1]) ? 2 : 0) | (digitalRead(PIN[qb[k] - 1]) ? 1 : 0); }

void quadStep() {
  for (uint8_t k = 0; k < 2; k++) {
    uint8_t s = qread(k);
    if (s != qs[k]) { int8_t d = QT[(qs[k] << 2) | s]; if (d == 2) qerr++; else qc[k] += d; qs[k] = s; }
  }
}

void hex4q(uint16_t v) {
  const char *h = "0123456789ABCDEF";
  out[olen++] = ' ';
  for (int8_t s = 12; s >= 0; s -= 4) out[olen++] = h[(v >> s) & 15];
}

void sendQuad() {
  olen = 0; out[olen++] = 'Q';
  hex4q(qc[0]); hex4q(qc[1]); hex3(readLow()); hex4q(qerr);
  sendLine();
}

// ---- SID-like POT timing (1351) ----
const uint16_t HALF = 520;              // 260 us in 0.5 us ticks = 256 cycles of a PAL C64 (1.015 us each)
uint8_t potX = 255, potY = 255, sidN = 0;

void sidCycle() {
  uint16_t t0 = TCNT1;
  DDRF |= _BV(4) | _BV(7); PORTF &= ~(_BV(4) | _BV(7));     // pull POT X and POT Y low (through the 470 Ohm)
  while ((uint16_t)(TCNT1 - t0) < HALF) ;
  bool meas = (++sidN & 3) == 0;                            // measure one cycle in four, with interrupts off
  if (meas) cli();
  DDRF &= ~(_BV(4) | _BV(7));                               // release: plain inputs, no pull-up
  uint16_t t1 = TCNT1, tx = 0, ty = 0;
  for (;;) {
    uint16_t d = TCNT1 - t1;
    uint8_t f = PINF;
    if (!tx && (f & _BV(4))) tx = d ? d : 1;
    if (!ty && (f & _BV(7))) ty = d ? d : 1;
    if (d >= HALF || (tx && ty)) break;
  }
  if (meas) {
    sei();
    potX = tx ? (uint8_t)min(255UL, (tx * 64UL + 65) / 130) : 255;   // ticks * 0.5 us / 1.015 us
    potY = ty ? (uint8_t)min(255UL, (ty * 64UL + 65) / 130) : 255;
  }
  while ((uint16_t)(TCNT1 - t1) < HALF) ;                   // keep the 512-cycle period
}

void sendSid() {
  olen = 0; out[olen++] = 'P';
  hex3(potX); hex3(potY); hex3(readLow());
  sendLine();
}

// ---- MSX mouse ----
uint8_t msxNib(bool lv, uint16_t us) {
  digitalWrite(PIN[stPin], lv ? HIGH : LOW);
  delayMicroseconds(us);
  return (uint8_t)(~readLow() & 15);
}

uint8_t msxX, msxY;
uint16_t msxLow;

void readMsx() {
  uint16_t low = readLow() & ~(1u << stPin);  // strobe at rest: buttons
  uint8_t x = msxNib(true, 200) << 4;
  x |= msxNib(false, 100);
  uint8_t y = msxNib(true, 100) << 4;
  y |= msxNib(false, 100);                    // the strobe rests low until the next reading, 20 ms later
  msxX = x; msxY = y; msxLow = low;
}

void scanMsx() {
  readMsx();
  olen = 0; out[olen++] = 'R';
  hex3(msxX); hex3(msxY); hex3(msxLow);
  sendLine();
}

// ---- PS/2 mouse: CLOCK = DE-9 pin 3 = D8 = PB4 (PCINT4), DATA = DE-9 pin 4 = D9 = PB5 ----
#define CLK_B _BV(4)
#define DAT_B _BV(5)
volatile uint8_t kBuf[32], kIn = 0, kOut = 0, kBit = 0, kByte, kPar, kErr = 0;
volatile uint8_t kTx = 0, kTxByte, kTxPar, kAck;        // kTx: 0 = receiving, 1..11 = clock number while sending
volatile unsigned long kEdge;
uint8_t kSt = 0, kId = 0, kBtn = 0, kPk[4], kN = 0, kTry = 0;
int16_t kX, kY, kZ;
unsigned long kT, kPkT;

inline void lineLow(uint8_t b)  { PORTB &= ~b; DDRB |= b; }
inline void lineFree(uint8_t b) { DDRB &= ~b; PORTB |= b; }   // open collector: released with pull-up

ISR(PCINT0_vect) {
  uint8_t p = PINB;
  if (p & CLK_B) return;                // falling edges only
  unsigned long now = micros();
  if (kTx) {                            // host to mouse: the mouse clocks, we change DATA after each falling edge
    uint8_t n = kTx++;
    if (n <= 8) { if (kTxByte & 1) { lineFree(DAT_B); kTxPar ^= 1; } else lineLow(DAT_B); kTxByte >>= 1; }
    else if (n == 9) { if (kTxPar) lineFree(DAT_B); else lineLow(DAT_B); }
    else if (n == 10) lineFree(DAT_B);
    else { kAck = (p & DAT_B) ? 2 : 1; kTx = 0; kBit = 0; }
    kEdge = now;
    return;
  }
  if (kBit && now - kEdge > 500) kBit = 0;              // a byte was cut: start again
  kEdge = now;
  uint8_t d = (p & DAT_B) ? 1 : 0;
  if (kBit == 0) { if (d) return; kByte = 0; kPar = 0; kBit = 1; }
  else if (kBit <= 8) { if (d) { kByte |= 1 << (kBit - 1); kPar ^= 1; } kBit++; }
  else if (kBit == 9) { kPar ^= d; kBit++; }
  else {
    kBit = 0;
    if (d && kPar) { uint8_t n = (kIn + 1) & 31; if (n != kOut) { kBuf[kIn] = kByte; kIn = n; } }
    else if (kErr < 255) kErr++;
  }
}

int16_t kGet(uint16_t ms) {             // next byte, or -1 after ms milliseconds
  unsigned long t = millis();
  while (kIn == kOut) if (millis() - t >= ms) return -1;
  uint8_t v = kBuf[kOut]; kOut = (kOut + 1) & 31;
  return v;
}

bool kSend(uint8_t v) {                 // one byte to the mouse, then its FA
  cli(); kIn = kOut = 0; kBit = 0; sei();
  PCMSK0 = 0;
  lineLow(CLK_B); delayMicroseconds(120);
  lineLow(DAT_B);
  kTxByte = v; kTxPar = 1; kAck = 0; kTx = 1;
  lineFree(CLK_B); delayMicroseconds(5);
  PCIFR = _BV(PCIF0); PCMSK0 = _BV(PCINT4);
  unsigned long t = millis();
  while (!kAck && millis() - t < 25) ;
  if (kAck != 1) { PCMSK0 = 0; kTx = 0; kBit = 0; lineFree(DAT_B); lineFree(CLK_B); PCIFR = _BV(PCIF0); PCMSK0 = _BV(PCINT4); return false; }
  return kGet(30) == 0xFA;
}

void kStart() {                         // after AA 00 (or without it): wheel sequence, then data reporting on
  bool ok = kSend(0xF3) && kSend(200) && kSend(0xF3) && kSend(100) && kSend(0xF3) && kSend(80);
  kId = 0;
  if (ok && kSend(0xF2)) { int16_t i = kGet(30); if (i >= 0) kId = i; }
  ok = kSend(0xF3) && kSend(100) && kSend(0xF4);
  kN = 0; kErr = 0;
  kSt = ok ? 1 : 2; kT = millis();
}

void ps2Step() {
  unsigned long now = millis();
  if (!pw) { if (kSt == 0 && now - kT >= 300) { powerOn(kTry); pwT = now; kT = now; cli(); kIn = kOut = 0; kBit = 0; sei(); kN = 0; } return; }
  if (kSt == 0) {                       // waiting for the self test: AA 00
    if (kIn != kOut) { uint8_t v = kGet(0); if (v == 0xAA) kN = 1; else if (v == 0 && kN == 1) { delay(5); kStart(); return; } }
    if (now - kT > 1500) kStart();
    return;
  }
  if (kSt == 2) { if (now - kT > 1000) { kStart(); } return; }
  if (kN == 2 && kPk[0] == 0xAA && kPk[1] == 0 && now - kPkT > 20) { kStart(); return; }   // unplugged and plugged back in
  if (kN && now - kPkT > 40) kN = 0;
  while (kIn != kOut) {
    uint8_t v = kGet(0);
    if (kN == 0 && !(v & 8)) { if (kErr < 255) kErr++; continue; }
    kPk[kN++] = v; kPkT = now;
    if (kN < (kId == 3 ? 4 : 3)) continue;
    kN = 0; kBtn = kPk[0] & 7;
    if (!(kPk[0] & 0xC0)) {
      kX += (int16_t)kPk[1] - ((kPk[0] & 0x10) ? 256 : 0);
      kY += (int16_t)kPk[2] - ((kPk[0] & 0x20) ? 256 : 0);
    }
    if (kId == 3) kZ += (int8_t)(kPk[3] << 4) >> 4;
  }
}

void hex2(uint8_t v) {
  const char *h = "0123456789ABCDEF";
  out[olen++] = ' '; out[olen++] = h[v >> 4]; out[olen++] = h[v & 15];
}

void sendPs2() {
  olen = 0; out[olen++] = 'K';
  hex2(kSt); hex2(kId); hex4q(kX); hex4q(kY); hex4q(kZ); hex2(kBtn); hex2(kErr);
  sendLine();
}

// ---- serial PC mouse: DE-9 pin 6 = A1 = PF6, sampled at 8 x 1200 Hz by Timer3 ----
volatile uint8_t uBuf[32], uIn = 0, uOut = 0, uTick = 0, uBit = 0, uByte;   // uBit: 0 = waiting mark, 1 = waiting start, 2..10
ISR(TIMER3_COMPA_vect) {
  uint8_t space = PINF & _BV(6);        // RS-232: positive = space = 0
  if (uBit == 0) { if (!space) uBit = 1; return; }
  if (uBit == 1) { if (space) { uBit = 2; uTick = 12; uByte = 0; } return; }
  if (uBit == 2 && uTick == 8 && !space) { uBit = 1; return; }               // glitch, not a start bit
  if (--uTick) return;
  uTick = 8;
  if (!space) uByte |= 1 << (uBit - 2);
  if (++uBit < 10) return;
  uint8_t n = (uIn + 1) & 31; if (n != uOut) { uBuf[uIn] = uByte; uIn = n; }
  uBit = space ? 0 : 1;                 // 8th bit low: wait for the stop bit; high: stop bit of a 7N1 byte, or 8th bit followed by the stop bit
}

void sendSerial() {
  olen = 0; out[olen++] = 'U'; hex2(pw ? 1 : 0);
  while (uIn != uOut && olen < 50) { hex2(uBuf[uOut]); uOut = (uOut + 1) & 31; }
  sendLine();
}

void checkShort() {                     // the powered pin must stay near +5 V
  if (!(pw & 3)) return;
  uint8_t a = (pw & 1) ? ANA[6] : ANA[4];
  analogRead(a);
  if (analogRead(a) < 700) {            // about 3.4 V
    if (++lowCnt >= 2) { ledShort = true; powerOff(); allInputs(); mode = IDLE; Serial.print(F("S\n")); }
  } else lowCnt = 0;
}

uint16_t num(char **p) {
  while (**p == ' ') (*p)++;
  uint16_t v = 0;
  for (;;) {
    char c = **p;
    if (c >= '0' && c <= '9') v = v * 16 + (c - '0');
    else if (c >= 'A' && c <= 'F') v = v * 16 + (c - 'A' + 10);
    else if (c >= 'a' && c <= 'f') v = v * 16 + (c - 'a' + 10);
    else break;
    (*p)++;
  }
  return v;
}

// ---- USB joystick / mouse (1.6) ----
const uint8_t HIDD[] PROGMEM = {
  0x05, 0x01, 0x09, 0x04, 0xA1, 0x01, 0x85, 0x01,             // joystick, report 1
  0x09, 0x01, 0xA1, 0x00, 0x09, 0x30, 0x09, 0x31, 0x16, 0x01, 0x80, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02, 0xC0,   // X, Y 16 bit
  0x05, 0x09, 0x19, 0x01, 0x29, 0x0C, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x0C, 0x81, 0x02, 0x95, 0x04, 0x81, 0x03, 0xC0,   // 12 buttons
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00,                                                         // mouse, report 2
  0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x03, 0x81, 0x02, 0x95, 0x05, 0x81, 0x03,
  0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06, 0xC0, 0xC0
};
struct PadRep { int16_t x, y; uint16_t b; };
struct MouRep { uint8_t b; int8_t x, y, w; };
struct Cfg { uint8_t magic; uint8_t map[12]; char id[12]; char cmd[40]; uint8_t sum; };
const uint8_t MAGIC = 0x5A;
enum { M_U, M_D, M_L, M_R, M_B1, M_B2, M_B3, M_B4, M_AX, M_AY, M_POT, M_FL };

Cfg cfg;
PadRep pad, padSent;
MouRep mouSent;
bool gp = false, axOk;
unsigned long dtrT = 0, gpT = 0;
int16_t axV[2], gmX, gmY, gmZ;           // filtered axes; movement not sent yet
int16_t gqX, gqY, gkZ;                   // counters at the last reading
uint8_t sidX, sidY, sidOk, msxFF;

void command();

void cfgDefault() {                      // plain switch joystick, common on pin 8, no +5 V: C64, Atari, Amiga, ST, Amstrad...
  memset(&cfg, 0, sizeof cfg);
  static const uint8_t m[6] = {1, 2, 3, 4, 6, 9};
  memcpy(cfg.map, m, 6);
  cfg.map[M_FL] = 1 << 5;
  strcpy(cfg.id, "-");
  strcpy(cfg.cmd, "D 0 80 12F 0 1 0 0");
}

uint8_t cfgSum() {
  uint8_t s = 0x33;
  for (uint8_t i = 0; i < sizeof(Cfg) - 1; i++) s = (s << 1 | s >> 7) ^ ((uint8_t *)&cfg)[i];
  return s;
}

void cfgLoad() {
  EEPROM.get(0, cfg);
  if (cfg.magic != MAGIC || cfg.sum != cfgSum()) cfgDefault();
}


bool cfgParse(char *p) {                 // "map id cmd"
  Cfg old = cfg;
  memset(&cfg, 0, sizeof cfg);
  while (*p == ' ') p++;
  bool ok = true;
  for (uint8_t i = 0; i < 12 && ok; i++) {
    char b[3] = {p[0], p[0] ? p[1] : (char)0, 0}; char *q = b;
    cfg.map[i] = num(&q);
    if (!b[1] || q != b + 2 || (i < 10 && cfg.map[i] > 9)) ok = false; else p += 2;
  }
  if (ok && *p == ' ') {
    while (*p == ' ') p++;
    uint8_t n = 0;
    while (*p && *p != ' ') { if (n < 11) cfg.id[n++] = *p; p++; }
    while (*p == ' ') p++;
    uint8_t c = strlen(p);
    if (!n || !c || c >= sizeof cfg.cmd || !strchr("DQPRKZ", *p)) ok = false; else strcpy(cfg.cmd, p);
  } else ok = false;
  if (!ok) { cfg = old; return false; }
  cfg.magic = MAGIC; cfg.sum = cfgSum();
  EEPROM.put(0, cfg);                    // put() only writes the bytes that changed
  return true;
}

uint16_t cmdArg() {                      // first argument of the saved command (D: pins driven high)
  char *q = cfg.cmd + 1;
  return num(&q);
}

uint8_t cfgColor() {
  if (cfg.cmd[0] == 'Z') return 0;
  if (cfg.cmd[0] != 'D') return 4;       // mouse: direct +5 V
  uint8_t k = cfg.map[M_FL] & 3;
  return cmdArg() || k == 1 || k == 2 ? 5 : 2;   // purple (red + blue) or green
}

void cfgReply() {
  uint8_t c = cfgColor();
  Serial.print(F("G ")); Serial.print(cfg.id); Serial.print(' '); Serial.print(c == 5 ? '1' : c == 4 ? '2' : '0'); Serial.print('\n');
}

void ledCfg() { ledBlink(cfgColor(), cfg.map[M_FL] >> 5); }

void ledStep(unsigned long now) {        // never blocks
  if (ledTest && now - ledTestT < 3000) { ledSet(ledTest); return; }
  ledTest = 0;
  if (ledShort) { ledSet(1); return; }
  if (ledN) {                            // n blinks, pause, n blinks, pause, then steady
    unsigned long t = now - ledT, g = ledN * 400UL + 800;
    if (t < 2 * g) { t %= g; ledSet(t < ledN * 400UL && t % 400 < 200 ? ledBase : 0); return; }
    ledN = 0;
  }
  ledSet(gp ? ledBase : Serial.dtr() ? (pw & 3 ? 4 : 7) : 0);
}

void padSend(bool force) {
  if (!force && !memcmp(&pad, &padSent, sizeof pad)) return;
  HID().SendReport(1, &pad, sizeof pad);
  padSent = pad;
}

int8_t clip(int16_t *v) {                // part of the movement that fits in one report
  int16_t d = *v; if (d > 127) d = 127; if (d < -127) d = -127;
  *v -= d; return d;
}

void mouSend(uint8_t b, bool force) {
  if (!force && b == mouSent.b && !gmX && !gmY && !gmZ) return;
  MouRep r; r.b = b; r.x = clip(&gmX); r.y = clip(&gmY); r.w = clip(&gmZ);
  HID().SendReport(2, &r, sizeof r);
  mouSent = r;
}

bool isLow(uint16_t m, uint8_t p) { return p && (m & (1u << (p - 1))); }

void padPins(uint16_t m) {               // directions and buttons from the pins that are low
  bool u = isLow(m, cfg.map[M_U]), d = isLow(m, cfg.map[M_D]), l = isLow(m, cfg.map[M_L]), r = isLow(m, cfg.map[M_R]);
  pad.x = l == r ? 0 : l ? -32767 : 32767;       // opposite directions together = centre
  pad.y = u == d ? 0 : u ? -32767 : 32767;
  pad.b = 0;
  for (uint8_t i = 0; i < 4; i++) if (isLow(m, cfg.map[M_B1 + i])) pad.b |= 1 << i;
}

void padAxis(uint8_t k) {
  uint8_t p = cfg.map[M_AX + k];
  if (!p) return;
  analogRead(ANA[p - 1]);
  int16_t v = analogRead(ANA[p - 1]);
  if (cfg.map[M_POT]) {                  // potentiometer against the ~35 kOhm pull-up: back to 0..1023 of its travel
    if (v > 1022) v = 1022;
    long r = 35L * v * 1023 / ((long)(1023 - v) * cfg.map[M_POT] * 10);
    v = r > 1023 ? 1023 : r;
  }
  if (cfg.map[M_FL] & (4 << k)) v = 1023 - v;
  v *= 16;                               // filtered in 1/16 steps
  if (!axOk) axV[k] = v; else axV[k] += (v - axV[k]) / 4;
  int16_t n = (int16_t)constrain((axV[k] / 16 - 512L) * 64, -32767L, 32767L);
  int16_t *o = k ? &pad.y : &pad.x, q = k ? padSent.y : padSent.x;
  long df = (long)n - q;
  *o = axOk && df > -96 && df < 96 ? q : n;      // 1 step of noise is ignored
}

void gpStart() {
  memset(&pad, 0, sizeof pad); padSent = pad;
  memset(&mouSent, 0, sizeof mouSent);
  gmX = gmY = gmZ = 0; gqX = gqY = gkZ = 0; sidOk = 0; msxFF = 0; axOk = false;
  gp = true;
  ledShort = false;
  strcpy(line, cfg.cmd); command(); len = 0;
  ledCfg();
}

void gpStop() {                          // everything released, pins to high impedance
  gp = false; ledN = 0; ledShort = false;
  mode = IDLE; allInputs();
  memset(&pad, 0, sizeof pad); gmX = gmY = gmZ = 0;
  padSend(false); mouSend(0, mouSent.b != 0);
}

uint8_t mouBtn(uint16_t low) {
  uint8_t b = 0;
  for (uint8_t i = 0; i < 3; i++) if (isLow(low, cfg.map[M_B1 + i])) b |= 1 << i;
  return b;
}

int8_t sidD(uint8_t a, uint8_t b) { int8_t d = ((a >> 1) - (b >> 1)) & 63; return d >= 32 ? d - 64 : d; }

void gpStep(unsigned long now) {
  uint8_t kind = cfg.map[M_FL] & 3;
  if (pw && now - pwT >= 3 && now - chkT >= 5) { chkT = now; checkShort(); if (mode == IDLE) { memset(&pad, 0, sizeof pad); padSend(false); mouSend(0, mouSent.b != 0); } }
  if (mode == DRIVE) {
    if (now - gpT < (kind == 1 ? 3 : 1)) return;       // a 6-button Mega Drive pad needs a pause between readings
    gpT = now;
    readSteps();
    uint16_t s = st[0];
    if (kind == 1 && dN >= 7) {
      padPins(st[0]);
      bool p3 = (st[1] & 12) == 12;                     // 3- or 6-button pad: left and right low with select low
      pad.b = (isLow(st[0], 6) ? 2 : 0) | (isLow(st[0], 9) ? 4 : 0);
      if (p3) pad.b |= (isLow(st[1], 6) ? 1 : 0) | (isLow(st[1], 9) ? 8 : 0);
      if (p3 && (st[5] & 15) == 15)
        pad.b |= (isLow(st[6], 3) ? 16 : 0) | (isLow(st[6], 2) ? 32 : 0) | (isLow(st[6], 1) ? 64 : 0) | (isLow(st[6], 4) ? 128 : 0);
    } else if (kind == 2 && dN >= 2) {                  // buttons 2 and 3 in step 0 (pin 7 low), the rest in step 1
      padPins(st[1]);
      pad.b = (pad.b & 1) | (isLow(st[0], cfg.map[M_B2]) ? 2 : 0) | (isLow(st[0], cfg.map[M_B3]) ? 4 : 0);
    } else {
      int16_t ox = pad.x, oy = pad.y;
      padPins(s);
      if (cfg.map[M_AX]) pad.x = ox;
      if (cfg.map[M_AY]) pad.y = oy;
      padAxis(0); padAxis(1); axOk = true;
    }
    padSend(false);
    return;
  }
  if (mode == QUAD) {
    quadStep();
    if (now - gpT < 2) return;
    gpT = now;
    uint16_t low = readLow();
    if (cfg.map[M_FL] & 16) { padPins(low); padSend(false); return; }   // 1351 in joystick mode
    gmX += qc[0] - gqX; gmY += qc[1] - gqY; gqX = qc[0]; gqY = qc[1];
    quadStep();
    mouSend(mouBtn(low), false);
    return;
  }
  if (mode == SIDM) {
    sidCycle();
    if (now - gpT < 4) return;
    gpT = now;
    if (potX != 255 && potY != 255) {
      if (sidOk) { gmX += sidD(potX, sidX); gmY -= sidD(potY, sidY); }
      sidX = potX; sidY = potY; sidOk = 1;
    }
    mouSend(mouBtn(readLow()), false);
    return;
  }
  if (mode == MSXM) {
    if (now - gpT < 20) return;
    gpT = now;
    readMsx();
    if (msxX == 255 && msxY == 255) { if (msxFF < 250) msxFF++; } else msxFF = 0;
    if (msxFF < 5) { gmX -= (int8_t)msxX; gmY -= (int8_t)msxY; }        // no mouse: always FF FF
    mouSend(mouBtn(msxLow), false);
    return;
  }
  if (mode == PS2M) {
    ps2Step();
    if (now - gpT < 4) return;
    gpT = now;
    if (kSt != 1) { kX = kY = kZ = 0; gqX = gqY = gkZ = 0; return; }
    gmX += kX - gqX; gmY -= kY - gqY; gmZ -= kZ - gkZ; gqX = kX; gqY = kY; gkZ = kZ;
    mouSend(kBtn, false);
  }
}

void command() {
  char *p = line + 1;
  switch (line[0]) {
    case 'I': Serial.print(F("RFJOY 2.1\n")); break;
    case 'Z': mode = IDLE; allInputs(); ledShort = false; break;
    case 'G': cfgReply(); break;
    case 'L': {
      uint8_t n = num(&p);
      if (n & 7) { ledTest = n & 7; ledTestT = millis(); }
      if (n & 8) ledSwapSet(true); else if (n & 16) ledSwapSet(false);
      Serial.print(F("L ")); Serial.print(ledSwap ? '1' : '0'); Serial.print('\n');
      break;
    }
    case 'W': if (cfgParse(p)) { cfgReply(); ledCfg(); } else Serial.print(F("E\n")); break;
    case 'X': EEPROM.update(0, 0xFF); cfgDefault(); cfgReply(); ledCfg(); break;
    case 'M': allInputs(); mode = MATRIX; break;
    case 'D': {
      uint16_t hi = num(&p) & 0x1FF, lo = num(&p) & 0x1FF, pu = num(&p) & 0x1FF;
      uint8_t sel = num(&p), n = num(&p), lv = num(&p);
      uint16_t adc = num(&p) & 0x1FF;
      if (sel > 9 || n < 1 || n > 8 || (hi & lo)) { Serial.print(F("E\n")); break; }
      allInputs();
      dHi = hi; dLo = lo; dPu = pu; dSel = sel; dN = n; dLv = lv; dAdc = adc;
      applyDrive();
      mode = DRIVE;
      break;
    }
    case 'Q': {
      uint8_t m = num(&p) & 15, a0 = num(&p), b0 = num(&p), a1 = num(&p), b1 = num(&p);
      uint16_t pu = num(&p) & 0x1FF;
      if (!a0 || a0 > 9 || !b0 || b0 > 9 || !a1 || a1 > 9 || !b1 || b1 > 9 || ((m & 1) && (m & 2)) || ((m & 4) && (m & 8))) { Serial.print(F("E\n")); break; }
      allInputs();
      for (uint8_t i = 0; i < 9; i++) if (pu & (1u << i)) pinMode(PIN[i], INPUT_PULLUP);
      qa[0] = a0; qb[0] = b0; qa[1] = a1; qb[1] = b1; qc[0] = qc[1] = 0; qerr = 0;
      powerOn(m);
      delayMicroseconds(500);
      qs[0] = qread(0); qs[1] = qread(1);
      mode = QUAD;
      break;
    }
    case 'P': {
      uint8_t m = num(&p) & 15; uint16_t pu = num(&p) & 0x1FF;
      if (((m & 1) && (m & 2)) || ((m & 4) && (m & 8))) { Serial.print(F("E\n")); break; }
      allInputs();
      for (uint8_t i = 0; i < 9; i++) if (pu & (1u << i)) pinMode(PIN[i], INPUT_PULLUP);
      TCCR1A = 0; TCCR1B = _BV(CS11);                       // Timer1: 16 MHz / 8 = 0.5 us per tick
      potX = potY = 255; sidN = 0;
      powerOn(m);
      mode = SIDM;
      break;
    }
    case 'K': case 'U': {
      uint8_t m = num(&p) & 15;
      if (!m || ((m & 1) && (m & 2)) || ((m & 4) && (m & 8))) { Serial.print(F("E\n")); break; }
      allInputs();                      // power off for 300 ms first: the mouse starts from scratch
      kTry = m; kT = last = millis();
      if (line[0] == 'K') {
        kSt = 0; kId = 0; kBtn = 0; kX = kY = kZ = 0; kErr = 0; kIn = kOut = 0; kBit = 0; kTx = 0; kN = 0;
        lineFree(CLK_B); lineFree(DAT_B);
        PCIFR = _BV(PCIF0); PCMSK0 = _BV(PCINT4); PCICR |= _BV(PCIE0);
        mode = PS2M;
      } else {
        uIn = uOut = 0; uBit = 0;
        TCCR3A = 0; OCR3A = 207; TCNT3 = 0; TCCR3B = _BV(WGM32) | _BV(CS31); TIMSK3 = _BV(OCIE3A);   // 2 MHz / 208 = 9615 Hz
        mode = SERM;
      }
      break;
    }
    case 'R': {
      uint8_t m = num(&p) & 15, st = num(&p); uint16_t pu = num(&p) & 0x1FF;
      if (st < 1 || st > 9 || (pu & (1u << (st - 1))) || ((m & 1) && (m & 2)) || ((m & 4) && (m & 8)) ||
          ((m & 1) && st == 7) || ((m & 2) && st == 5) || ((m & 4) && st == 8) || ((m & 8) && st == 9)) { Serial.print(F("E\n")); break; }
      allInputs();
      for (uint8_t i = 0; i < 9; i++) if (pu & (1u << i)) pinMode(PIN[i], INPUT_PULLUP);
      stPin = st - 1;
      digitalWrite(PIN[stPin], LOW); pinMode(PIN[stPin], OUTPUT);
      powerOn(m);
      mode = MSXM; last = millis();
      break;
    }
    default: Serial.print(F("E\n"));
  }
}

static HIDSubDescriptor hidNode(HIDD, sizeof HIDD);
struct HidInit { HidInit() { HID().AppendDescriptor(&hidNode); } } hidInit;   // before USB starts

void setup() {
  // transistor bases first: PNP off = high, NPN off = low
  digitalWrite(PW_V7, HIGH); digitalWrite(PW_V5, HIGH); pinMode(PW_V7, OUTPUT); pinMode(PW_V5, OUTPUT);
  digitalWrite(PW_G8, LOW);  digitalWrite(PW_G9, LOW);  pinMode(PW_G8, OUTPUT); pinMode(PW_G9, OUTPUT);
  allInputs();
  pinMode(LED_R, OUTPUT); pinMode(LED_G, OUTPUT); pinMode(LED_B, OUTPUT);
  ledSwap = EEPROM.read(EE_SWAP) == 1;
  ledSet(0);
  cfgLoad();
  Serial.begin(115200);
}

void loop() {
  unsigned long now = millis();
  if (Serial.dtr()) {                   // the page (or another program) has opened the port: tester
    if (gp) gpStop();
    dtrT = now;
  } else if (!gp) {                     // page closed or cable pulled: high impedance at once, USB joystick after 400 ms
    if (mode != IDLE) { mode = IDLE; allInputs(); }
    if (now - dtrT >= 400) gpStart();
  }
  ledStep(now);
  if (gp) { while (Serial.available()) Serial.read(); gpStep(now); return; }
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') { if (len) { line[len] = 0; command(); len = 0; } }
    else if (len < sizeof(line) - 1) line[len++] = c;
  }
  now = millis();
  if (mode == MATRIX && now - last >= 2) { last = now; scanMatrix(); }
  if (mode == DRIVE && now - last >= 3) { last = now; scanDrive(); }
  if (mode == SIDM) {
    sidCycle();
    if (pw && now - pwT >= 3 && now - chkT >= 5) { chkT = now; checkShort(); }
    if (mode == SIDM && now - last >= 10) { last = now; sendSid(); }
  }
  if (mode == PS2M) {
    ps2Step();
    if (pw && now - pwT >= 3 && now - chkT >= 5) { chkT = now; checkShort(); }
    if (mode == PS2M && millis() - last >= 10) { last = millis(); sendPs2(); }
  }
  if (mode == SERM) {
    if (!pw && now - kT >= 300) { powerOn(kTry); pwT = now; }
    if (pw && now - pwT >= 3 && now - chkT >= 5) { chkT = now; checkShort(); }
    if (mode == SERM && now - last >= 10) { last = now; sendSerial(); }
  }
  if (mode == MSXM) {
    if (pw && now - pwT >= 3 && now - chkT >= 5) { chkT = now; checkShort(); }
    if (mode == MSXM && now - last >= 20) { last = now; scanMsx(); }
  }
  if (mode == QUAD) {
    quadStep();
    if (pw && now - pwT >= 3 && now - chkT >= 5) { chkT = now; checkShort(); quadStep(); }
    if (mode == QUAD && now - last >= 10) { last = now; sendQuad(); }
  }
}
