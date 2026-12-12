// ===================================================================
// 11 FILTERS                           Module 3 · Part C · Session 3
// Concepts: noise and smoothing. A moving average removes noise AND
//           blurs short real events; a median removes single spikes.
//
// Serial Plotter, baud 921600. One level reading every 50 ms (20 per second).
// Three lines: raw level, moving average, median - all over the same window.
// Commands:
//   w N   window size in readings (1..41, odd numbers work best)
// Try: talk steadily (noise reduction), then a single sharp clap.
//      With w 15, what does the moving average do to the clap? The median?
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const int READING = 800;                 // 800 samples = 50 ms per reading
const int WMAX = 41;

I2SClass i2s;
int32_t buf[256];
float hist[WMAX];
int win = 9, filled = 0, head = 0;
double dc = 0, sumSq = 0;
uint32_t count = 0;

float median(const float *a, int n) {
  float t[WMAX];
  for (int i = 0; i < n; i++) t[i] = a[i];
  for (int i = 1; i < n; i++) {             // insertion sort: small n
    float v = t[i];
    int j = i - 1;
    while (j >= 0 && t[j] > v) { t[j + 1] = t[j]; j--; }
    t[j + 1] = v;
  }
  return (n % 2) ? t[n / 2] : 0.5f * (t[n / 2 - 1] + t[n / 2]);
}

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  long v = s.substring(1).toInt();
  if (s[0] == 'w' && v >= 1 && v <= WMAX) { win = v; filled = 0; head = 0; }
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("11 Filters. Command: w N (window)");
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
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
      float level = 10 * log10(sumSq / READING + 1e-20);
      sumSq = 0;
      count = 0;
      hist[head] = level;
      head = (head + 1) % win;
      if (filled < win) filled++;
      float window[WMAX];
      float sum = 0;
      for (int k = 0; k < filled; k++) { window[k] = hist[k]; sum += hist[k]; }
      Serial.printf("raw:%.1f\tmoving_avg:%.1f\tmedian:%.1f\n", level, sum / filled, median(window, filled));
    }
  }
}
