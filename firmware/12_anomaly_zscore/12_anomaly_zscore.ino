// ===================================================================
// 12 ANOMALY Z-SCORE                   Module 3 · Part C · Session 3
// Concept: a rolling z-score asks "how unusual is this reading compared
//          with the last W readings?"  z = (x - mean) / sd
//
// Serial Plotter, baud 921600. One level reading every 50 ms.
// Lines: level, rolling mean, upper threshold (mean + k*sd), flag.
// Commands:
//   w N   window in readings (5..200)        k X   threshold, e.g. k 3 or k 2.5
//   m     plot mode / text mode (text mode prints one line per anomaly)
// Try: quiet room, then clap. Then talk continuously for 20 s - does talking
//      stay "anomalous", or does the window learn it? Is a flag a fault or an event?
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const int READING = 800;                 // 50 ms
const int WMAX = 200;

I2SClass i2s;
int32_t buf[256];
float hist[WMAX];
int win = 40, filled = 0, head = 0;
float k = 3.0f;
bool plotMode = true;
double dc = 0, sumSq = 0;
uint32_t count = 0, readingNo = 0, flags = 0;

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  if (s[0] == 'w') { long v = s.substring(1).toInt(); if (v >= 5 && v <= WMAX) { win = v; filled = 0; head = 0; } }
  else if (s[0] == 'k') { float v = s.substring(1).toFloat(); if (v > 0.5f) k = v; }
  else if (s[0] == 'm') plotMode = !plotMode;
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("12 Anomaly z-score. Commands: w N, k X, m");
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void processReading(float x) {
  readingNo++;
  float mean = 0, sd = 0, z = 0;
  bool flag = false;
  if (filled >= 5) {                        // compare with PREVIOUS readings only
    for (int i = 0; i < filled; i++) mean += hist[i];
    mean /= filled;
    for (int i = 0; i < filled; i++) sd += (hist[i] - mean) * (hist[i] - mean);
    sd = sqrtf(sd / filled);
    if (sd < 0.3f) sd = 0.3f;               // floor: a perfectly steady room would make z explode
    z = (x - mean) / sd;
    flag = fabsf(z) > k;
  }
  hist[head] = x;
  head = (head + 1) % win;
  if (filled < win) filled++;
  if (flag) flags++;
  if (plotMode) {
    Serial.printf("level:%.1f\tmean:%.1f\tthreshold:%.1f\tflag:%.1f\n",
                  x, filled > 5 ? mean : x, filled > 5 ? mean + k * sd : x, flag ? x : mean);
  } else if (flag) {
    Serial.printf("ANOMALY  t=%.2f s  level %.1f dBFS  mean %.1f  z=%+.1f  (total flags %lu)\n",
                  readingNo * 0.05f, x, mean, z, (unsigned long)flags);
  }
}

void loop() {
  handleCommand();
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  for (size_t i = 0; i < n; i++) {
    double s = (buf[i] >> 8) / 8388608.0;
    dc += 0.0005 * (s - dc);
    sumSq += (s - dc) * (s - dc);
    if (++count == READING) {
      processReading(10 * log10(sumSq / READING + 1e-20));
      sumSq = 0;
      count = 0;
    }
  }
}
