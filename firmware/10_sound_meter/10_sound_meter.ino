// ===================================================================
// 10 SOUND METER                       Module 3 · Part C · Session 3
// Concepts: relative vs absolute values (dBFS vs dB SPL), calibration,
//           clipping, edge features (8 numbers a second instead of 16,000).
//
// Serial Plotter, baud 921600. Quiet room, then talk, clap, play music.
// Commands:
//   k N   calibration offset in dB (default 120, from the datasheet:
//         -26 dBFS at 94 dB SPL). Compare with a phone sound-meter app and
//         adjust until they agree - that is calibration.
//   m     switch plot mode / text mode
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const int WINDOW = 2000;                 // 2000 samples = 125 ms per reading
const int32_t CLIP = 8300000;            // within ~1% of 24-bit full scale (8388607)

I2SClass i2s;
int32_t buf[256];
float calib = 120.0f;
bool plotMode = true;
double dc = 0, sumSq = 0, peak = 0;
uint32_t count = 0, clipped = 0, totalClipped = 0;

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  if (s[0] == 'k') calib = s.substring(1).toFloat();
  else if (s[0] == 'm') plotMode = !plotMode;
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("10 Sound meter. Commands: k N (calibration dB), m (plot/text)");
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
}

void loop() {
  handleCommand();
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  for (size_t i = 0; i < n; i++) {
    int32_t raw = buf[i] >> 8;
    if (raw > CLIP || raw < -CLIP) clipped++;
    double s = raw / 8388608.0;
    dc += 0.0005 * (s - dc);
    double a = s - dc;
    sumSq += a * a;
    if (fabs(a) > peak) peak = fabs(a);
    if (++count == WINDOW) {
      float dbfs = 10 * log10(sumSq / WINDOW + 1e-20);
      float pk = 20 * log10(peak + 1e-10);
      totalClipped += clipped;
      if (plotMode) {
        Serial.printf("dBFS:%.1f\tdB_SPL_approx:%.1f\tpeak_dBFS:%.1f\n", dbfs, dbfs + calib, pk);
      } else {
        Serial.printf("level %6.1f dBFS = %5.1f dB SPL (cal %+.0f) | peak %6.1f dBFS | clipped samples %lu (total %lu)\n",
                      dbfs, dbfs + calib, calib, pk, (unsigned long)clipped, (unsigned long)totalClipped);
      }
      sumSq = 0; peak = 0; count = 0; clipped = 0;
    }
  }
}
