// ===================================================================
// 02 BIT DEPTH                         Module 3 · Part A · Session 1
// Concept: quantisation. N bits give 2^N levels; the step size decides
//          what small changes survive. Quiet sounds can vanish entirely.
//
// Serial Plotter (921600) in plot mode, Serial Monitor in stats mode.
// Commands:
//   b N   re-quantise the 24-bit samples to N bits (1..24). Try 16, 12, 8, 4.
//   m     switch between plot mode and stats mode
//   p N   plot every Nth sample (default 16)
// In stats mode, each line shows: bits, step size, levels actually used,
// signal level in dBFS and the measured SQNR. Compare with 6.02*N + 1.76 dB.
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;

I2SClass i2s;
int32_t buf[256];
int bits = 24, every = 16;
bool plotMode = true;
double dc = 0;
double sigPow = 0, errPow = 0;
int32_t qMin = 0, qMax = 0;
uint32_t count = 0, lastReport = 0;

int32_t quantise(int32_t s, int nbits) {            // round to the nearest step of a nbits converter
  int k = 24 - nbits;
  if (k <= 0) return s;
  int32_t half = (int32_t)1 << (k - 1);
  int32_t q = ((s + half) >> k) << k;
  const int32_t top = ((int32_t)1 << 23) - ((int32_t)1 << k);
  if (q > top) q = top;                              // stay inside the converter's range
  return q;
}

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  char c = s[0];
  long v = s.substring(1).toInt();
  if (c == 'b' && v >= 1 && v <= 24) bits = v;
  else if (c == 'm') plotMode = !plotMode;
  else if (c == 'p' && v >= 1) every = v;
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("02 Bit depth. Commands: b N, m, p N");
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void loop() {
  handleCommand();
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  for (size_t i = 0; i < n; i++) {
    int32_t s = buf[i] >> 8;
    int32_t q = quantise(s, bits);
    dc += 0.0005 * (s - dc);
    double a = s - dc, e = q - s;
    sigPow += a * a;
    errPow += e * e;
    if (count == 0) { qMin = q; qMax = q; }
    if (q < qMin) qMin = q;
    if (q > qMax) qMax = q;
    count++;
    if (plotMode && (i % every == 0)) {
      Serial.print("original:");
      Serial.print(s);
      Serial.print("\tquantised:");
      Serial.println(q);
    }
  }
  if (millis() - lastReport >= 500 && count > 0) {
    if (!plotMode) {
      long step = 1L << (24 - bits);
      long used = (qMax - qMin) / step + 1;
      double rmsDbfs = 10 * log10(sigPow / count + 1e-20) - 20 * log10(8388608.0);
      Serial.printf("bits=%2d  step=%8ld  levels used=%6ld of %ld  signal=%6.1f dBFS  ",
                    bits, step, used, bits >= 31 ? 0L : (1L << bits), rmsDbfs);
      if (errPow <= 0) Serial.println("SQNR=inf (no rounding at 24 bits)");
      else Serial.printf("SQNR=%5.1f dB  (full-scale rule: %.0f dB)\n",
                         10 * log10(sigPow / errPow), 6.02 * bits + 1.76);
    }
    sigPow = errPow = 0;
    count = 0;
    lastReport = millis();
  }
}
