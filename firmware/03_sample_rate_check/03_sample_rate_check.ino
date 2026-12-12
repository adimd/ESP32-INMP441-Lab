// ===================================================================
// 03 SAMPLE-RATE CHECK                 Module 3 · Part A · Session 1
// Concept: the sampling rate you ask for is not always the rate you get.
//          Count samples per second and compare with the nominal rate.
//          This is debugging step 4 ("rate") from Session 3.
//
// Serial Monitor, baud 921600.
// Commands:
//   f N   restart the microphone at N samples per second
//         Try 8000, 16000, 44100, 48000 - and 4000 (below the INMP441's spec).
// Watch: measured rate, the bit clock (BCLK = fs x 64), and whether the
//        samples still look sensible (rms level) at out-of-spec rates.
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;

I2SClass i2s;
int32_t buf[256];
uint32_t fs = 16000;
uint64_t samples = 0;
double sumSq = 0;
uint32_t windowStart = 0;
bool ok = false;

bool startMic(uint32_t rate) {
  i2s.end();
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  bool r = i2s.begin(I2S_MODE_STD, rate, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT);
  samples = 0;
  sumSq = 0;
  windowStart = millis();
  return r;
}

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  long v = s.substring(1).toInt();
  if (s[0] == 'f' && v >= 1000 && v <= 96000) {
    fs = v;
    ok = startMic(fs);
    Serial.printf("\n--- restarted at %lu Hz (bit clock %.3f MHz): %s ---\n",
                  (unsigned long)fs, fs * 64 / 1e6, ok ? "ok" : "FAILED");
  }
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("03 Sample-rate check. Command: f N  (e.g. f 44100)");
  ok = startMic(fs);
  if (!ok) Serial.println("I2S init failed: check wiring");
}

void loop() {
  handleCommand();
  if (!ok) { delay(100); return; }
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  for (size_t i = 0; i < n; i++) {
    double s = (buf[i] >> 8) / 8388608.0;
    sumSq += s * s;
  }
  samples += n;
  uint32_t el = millis() - windowStart;
  if (el >= 2000) {
    double measured = samples * 1000.0 / el;
    double rmsDb = 10 * log10(sumSq / (samples ? samples : 1) + 1e-20);
    Serial.printf("nominal %6lu Hz | measured %9.1f Hz | error %+6.2f%% | rms %6.1f dBFS\n",
                  (unsigned long)fs, measured, 100.0 * (measured - fs) / fs, rmsDb);
    samples = 0;
    sumSq = 0;
    windowStart = millis();
  }
}
