// ===================================================================
// 06 COMPUTE-BOUND                     Module 3 · Part B · Session 2
// Concept: the real-time deadline. A block of 256 samples arrives every
//          16 ms. If processing one block takes longer than that, the
//          I2S DMA buffer overflows and samples are silently lost.
//
// Serial Monitor, baud 921600.
// Commands:
//   w N   pretend each block needs N ms of processing (e.g. an ML model)
//   b     toggle a "burst": every 10th block takes 3x longer (like a Wi-Fi send)
// Watch "received" vs "expected" and the lost percentage.
// Predict first: with w 20, what fraction is lost?   (1 - 16/20 = 20%)
// ===================================================================
#include <ESP_I2S.h>

const int PIN_SCK = 26, PIN_WS = 25, PIN_SD = 33;
const uint32_t FS = 16000;
const int N = 256;                       // 256 / 16000 = 16 ms per block

I2SClass i2s;
int32_t buf[N];
int workMs = 5;
bool burst = false;
uint32_t blockCount = 0, received = 0, windowStart = 0;
volatile float sink = 0;                 // keeps the busy loop from being optimised away

void busyWork(int ms) {                  // burns CPU time like a real computation would
  uint32_t t0 = micros();
  float x = 1.0f;
  while ((uint32_t)(micros() - t0) < (uint32_t)ms * 1000u) x = x * 1.000001f + 0.5f;
  sink = x;
}

void handleCommand() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;
  long v = s.substring(1).toInt();
  if (s[0] == 'w' && v >= 0 && v <= 200) workMs = v;
  else if (s[0] == 'b') burst = !burst;
  received = 0;
  windowStart = millis();
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(50);
  delay(300);
  Serial.println("06 Compute-bound. Commands: w N (ms of work per block), b (burst on/off)");
  i2s.setPins(PIN_SCK, PIN_WS, -1, PIN_SD);
  if (!i2s.begin(I2S_MODE_STD, FS, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
    while (true) { Serial.println("I2S init failed: check wiring"); delay(1000); }
  }
  windowStart = millis();
}

void loop() {
  handleCommand();
  size_t n = i2s.readBytes((char*)buf, sizeof(buf)) / sizeof(int32_t);
  received += n;
  blockCount++;
  int ms = workMs * ((burst && blockCount % 10 == 0) ? 3 : 1);
  busyWork(ms);

  uint32_t el = millis() - windowStart;
  if (el >= 2000) {
    double expected = FS * el / 1000.0;
    double lost = 100.0 * (1.0 - received / expected);
    if (lost < 0) lost = 0;
    Serial.printf("work %3d ms/block (budget 16 ms)%s | received %6lu | expected %6.0f | lost %5.1f%% | %s\n",
                  workMs, burst ? " +burst" : "", (unsigned long)received, expected, lost,
                  lost > 1.0 ? "FALLING BEHIND" : "keeping up");
    received = 0;
    windowStart = millis();
  }
}
