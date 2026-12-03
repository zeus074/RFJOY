/*
 * RetroFixer Joystick Tester - firmware for Arduino Pro Micro (ATmega32U4, 5 V / 16 MHz)
 * https://retrofixer.it/joystick-retro/
 *
 * Wiring: each pin of a male DE-9 goes to the Pro Micro through its own resistor (470 Ohm to 1 kOhm).
 * Nothing on the DE-9 is tied to +5 V or GND directly: the firmware creates "common", "ground" and
 * "+5 V" by driving pins through their resistors, so a wrong or shorted joystick only ever sees a
 * few milliamps. While the page is not connected (DTR low) every pin is a plain input (high impedance).
 *
 *   DE-9 pin:      1   2   3   4   5    6    7    8    9
 *   Pro Micro pin: 4   6   8   9   A0   A1   10   A2   A3     (all of them can be read by the ADC)
 *
 * Protocol (USB serial, text lines, hex numbers; masks have bit 0 = DE-9 pin 1 ... bit 8 = pin 9):
 *   I                          -> "RFJOY 1.5"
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
 * 1.5: "K" (PS/2, pin change interrupt) and "U" (serial, Timer3 at 9600 Hz) modes for PC mice.
 *
 * GPL-3.0, RetroFixer 2026.
 */

const uint8_t PIN[9] = {4, 6, 8, 9, A0, A1, 10, A2, A3};
const uint8_t ANA[9] = {A6, A7, A8, A9, A0, A1, A10, A2, A3};

const uint8_t PW_V7 = 2, PW_V5 = 3, PW_G8 = 5, PW_G9 = 7;   // transistor bases (through 1 kOhm)

enum { IDLE, MATRIX, DRIVE, QUAD, SIDM, MSXM, PS2M, SERM };
uint8_t stPin = 7;
uint8_t mode = IDLE;
uint16_t dHi, dLo, dPu, dAdc;
uint8_t dSel, dN, dLv;

char line[64];
uint8_t len = 0;
unsigned long last = 0;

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
  pw = m; pwT = millis(); lowCnt = 0;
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

void scanDrive() {
  uint16_t st[8];
  for (uint8_t s = 0; s < dN; s++) {
    if (dSel) {
      uint8_t p = PIN[dSel - 1];
      digitalWrite(p, (dLv >> s) & 1 ? HIGH : LOW);
      pinMode(p, OUTPUT);
    }
    delayMicroseconds(25);
    st[s] = readLow();
  }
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

void scanMsx() {
  uint16_t low = readLow() & ~(1u << stPin);  // strobe at rest: buttons
  uint8_t x = msxNib(true, 200) << 4;
  x |= msxNib(false, 100);
  uint8_t y = msxNib(true, 100) << 4;
  y |= msxNib(false, 100);                    // the strobe rests low until the next reading, 20 ms later
  olen = 0; out[olen++] = 'R';
  hex3(x); hex3(y); hex3(low);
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
    if (++lowCnt >= 2) { powerOff(); allInputs(); mode = IDLE; Serial.print(F("S\n")); }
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

void command() {
  char *p = line + 1;
  switch (line[0]) {
    case 'I': Serial.print(F("RFJOY 1.5\n")); break;
    case 'Z': mode = IDLE; allInputs(); break;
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

void setup() {
  // transistor bases first: PNP off = high, NPN off = low
  digitalWrite(PW_V7, HIGH); digitalWrite(PW_V5, HIGH); pinMode(PW_V7, OUTPUT); pinMode(PW_V5, OUTPUT);
  digitalWrite(PW_G8, LOW);  digitalWrite(PW_G9, LOW);  pinMode(PW_G8, OUTPUT); pinMode(PW_G9, OUTPUT);
  allInputs();
  Serial.begin(115200);
}

void loop() {
  // page closed or cable pulled: back to high impedance at once
  if (mode != IDLE && !Serial.dtr()) { mode = IDLE; allInputs(); }
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') { if (len) { line[len] = 0; command(); len = 0; } }
    else if (len < sizeof(line) - 1) line[len++] = c;
  }
  unsigned long now = millis();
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
